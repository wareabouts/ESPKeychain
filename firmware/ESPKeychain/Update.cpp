#include "Release.h"
#include <atomic>
#ifdef KEYCHAIN_OTA_TEST
#include "ota_fakes.h"
#else
#if __has_include("UpdateKey.h")
#include "UpdateKey.h"
#else
// An unprovisioned checkout remains usable over USB. No update is accepted.
static constexpr unsigned char releaseKey[]={0};
#endif
#include "Keychain.h"
#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#endif

namespace ota {
namespace {
enum class Result { Pending, Checked, Verified, Cancelled, Link, Power, Network, Missing,
                    Invalid, Size, Flash, Corrupt, Layout, Memory };

// One producer per field. The UI never reads manifest until the worker has
// released its resources and published completion. Only the UI selects boot.
struct Job {
  Release manifest;
  const esp_partition_t* target=nullptr;
  bool installing=false;
  uint32_t started=0;
  std::atomic<uint32_t> received{0};
  std::atomic<bool> verifying{false}, stop{false};
  std::atomic<Result> done{Result::Pending};
} job;
Status ui;
Result interrupted=Result::Cancelled;
uint32_t restartAt=0;

void fail(Result why) {
  ui.stage=Stage::Failed;
  switch (why) {
    case Result::Layout: ui.problem="WRONG FLASH LAYOUT"; ui.remedy="USB FULL SKETCH"; break;
    case Result::Power: ui.problem="POWER TOO LOW"; ui.remedy="CHARGE OR CHECK D0"; break;
    case Result::Link: ui.problem="WI-FI LOST"; ui.remedy="REJOIN WI-FI"; break;
    case Result::Memory: ui.problem="LOW MEMORY"; ui.remedy="RESTART AND RETRY"; break;
    case Result::Missing: ui.problem="RELEASE NOT FOUND"; ui.remedy="TRY AGAIN LATER"; break;
    case Result::Invalid: ui.problem="UNTRUSTED RELEASE"; ui.remedy="CHECK PUBLISHER"; break;
    case Result::Size: ui.problem="WRONG IMAGE SIZE"; ui.remedy="CHECK RELEASE"; break;
    case Result::Flash: ui.problem="FLASH ERROR"; ui.remedy="RETRY OR USE USB"; break;
    case Result::Corrupt: ui.problem="BAD DOWNLOAD"; ui.remedy="RETRY OR USE USB"; break;
    default: ui.problem="GITHUB UNREACHABLE"; ui.remedy="CHECK INTERNET"; break;
  }
}

bool authentic(const uint8_t* msg,size_t n,const uint8_t* sig,size_t length) {
  uint8_t digest[32];
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  const bool ok=mbedtls_sha256(msg,n,digest,0)==0 &&
      mbedtls_pk_parse_public_key(&pk,releaseKey,sizeof releaseKey)==0 &&
      mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,digest,sizeof digest,sig,length)==0;
  mbedtls_pk_free(&pk);
  return ok;
}

struct Request {
  esp_http_client_handle_t client=nullptr;
  size_t length=0;
  ~Request() { if (client) esp_http_client_cleanup(client); }

  Result open() {
    char url[128];
    if (job.installing)
      snprintf(url,sizeof url,"%s%s-%lu.bin",origin,profile,(unsigned long)job.manifest.version);
    else snprintf(url,sizeof url,"%s%s.txt",origin,profile);
    esp_http_client_config_t cfg={};
    cfg.url=url;
    cfg.timeout_ms=8000;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.disable_auto_redirect=true;
    cfg.buffer_size=2048;
    cfg.user_agent=releaseTag;
    client=esp_http_client_init(&cfg);
    if (!client) return Result::Memory;
    if (esp_http_client_set_header(client,"Accept-Encoding","identity")!=ESP_OK ||
        esp_http_client_open(client,0)!=ESP_OK) return Result::Network;
    const int64_t size=esp_http_client_fetch_headers(client);
    const int code=esp_http_client_get_status_code(client);
    if (code==404) return Result::Missing;
    if (code!=200 || size<0) return Result::Network;
    const bool chunked=esp_http_client_is_chunked_response(client);
    if (!size && !chunked) return Result::Size;
    if (size && (job.installing ? size!=job.manifest.bytes : size>int64_t(manifestLimit)))
      return Result::Size;
    length=size_t(size);
    return Result::Pending;
  }

  Result checkManifest() {
    char data[manifestLimit+1];
    size_t n=0;
    // Fetching the headers can also buffer some or all of the response.
    // Drain the buffer even when the HTTP parser already saw the last byte.
    for (;;) {
      if (job.stop.load()) return Result::Cancelled;
      const int count=esp_http_client_read(client,data+n,sizeof data-n);
      if (count<=0) {
        if (!count && esp_http_client_is_complete_data_received(client)) break;
        return Result::Network;
      }
      n+=count;
      if (n>manifestLimit) return Result::Invalid;
      if (length && n==length) break;
    }
    if (length && n!=length) return Result::Size;
    return parse(data,n,job.manifest,authentic) ? Result::Checked : Result::Invalid;
  }
};

struct Image {
  mbedtls_sha256_context sha;
  esp_ota_handle_t handle=0;
  bool writing=false;
  Image() { mbedtls_sha256_init(&sha); }
  ~Image() {
    if (writing) esp_ota_abort(handle);
    mbedtls_sha256_free(&sha);
  }

  Result stream(esp_http_client_handle_t client,size_t length) {
    if (mbedtls_sha256_starts(&sha,0)) return Result::Memory;
    uint8_t chunk[2048];
    uint32_t n=0;
    const uint32_t expected=job.manifest.bytes;
    // Fetching the headers can also buffer some or all of the response.
    // Drain the buffer even when the HTTP parser already saw the last byte.
    for (;;) {
      if (job.stop.load()) return Result::Cancelled;
      const int count=esp_http_client_read(client,reinterpret_cast<char*>(chunk),sizeof chunk);
      if (count<=0) {
        if (!count && esp_http_client_is_complete_data_received(client)) break;
        return Result::Network;
      }
      if (job.stop.load()) return Result::Cancelled;
      if (uint32_t(count)>expected-n || (!n && chunk[0]!=0xe9)) return Result::Corrupt;
      if (!writing) {
        if (esp_ota_begin(job.target,OTA_WITH_SEQUENTIAL_WRITES,&handle)!=ESP_OK)
          return Result::Flash;
        writing=true;
      }
      if (mbedtls_sha256_update(&sha,chunk,count) || esp_ota_write(handle,chunk,count)!=ESP_OK)
        return Result::Flash;
      n+=count;
      job.received.store(n);
      vTaskDelay(1);
      if (length && n==length) break;
    }
    if (!writing || n!=expected) return Result::Size;
    job.verifying.store(true);
    uint8_t digest[32];
    if (mbedtls_sha256_finish(&sha,digest) || memcmp(digest,job.manifest.digest,sizeof digest))
      return Result::Corrupt;
    if (job.stop.load()) return Result::Cancelled;
    writing=false; // esp_ota_end consumes the handle on success and failure.
    return esp_ota_end(handle)==ESP_OK ? Result::Verified : Result::Corrupt;
  }
};

Result transfer() {
  Request request;
  const Result opened=request.open();
  if (opened!=Result::Pending) return opened;
  if (job.stop.load()) return Result::Cancelled;
  if (!job.installing) return request.checkManifest();
  Image image;
  return image.stream(request.client,request.length);
}

void worker(void*) {
  job.done.store(transfer());
  vTaskDelete(nullptr);
}

void start(bool installing) {
  job.installing=installing;
  job.stop.store(false);
  job.received.store(0);
  job.verifying.store(false);
  job.done.store(Result::Pending);
  job.started=millis();
  ui.stage=installing ? Stage::Loading : Stage::Checking;
  // TLS runs off the Arduino loop stack. Keep tilt, D8 and D1 responsive.
  if (xTaskCreate(worker,"update",12288,nullptr,1,nullptr)!=pdPASS) fail(Result::Memory);
}

void interrupt(Result why) {
  if (!ui.busy() || ui.stage==Stage::Restarting || ui.stage==Stage::Cancelling) return;
  interrupted=why;
  ui.stage=Stage::Cancelling;
  job.stop.store(true);
}
} // namespace

Status status() { return ui; }
void cancel() { interrupt(Result::Cancelled); }

void check(bool online) {
  if (ui.busy()) return;
  ui={};
  if (!online) return fail(Result::Link);
  const auto* current=esp_ota_get_running_partition();
  job.target=esp_ota_get_next_update_partition(nullptr);
  if (!supported || !current || !job.target ||
      !paired(current->address,current->size,job.target->address,job.target->size))
    return fail(Result::Layout);
  start(false);
}

void install(bool online,bool powerOK) {
  if (ui.stage!=Stage::Available || ui.version<=build || ui.version!=job.manifest.version) return;
  if (!online) return fail(Result::Link);
  if (!powerOK) return fail(Result::Power);
  start(true);
}

void poll(bool online,bool powerOK) {
  if (!ui.busy()) return;
  const uint32_t now=millis();
  if (ui.stage==Stage::Restarting) {
    if (now-restartAt>=850) esp_restart();
    return;
  }
  if (!online) interrupt(Result::Link);
  else if (job.installing && !powerOK) interrupt(Result::Power);
  else if (now-job.started>(job.installing ? 180000u : 25000u)) interrupt(Result::Network);
  ui.received=job.received.load();
  if (ui.stage==Stage::Loading && job.verifying.load()) ui.stage=Stage::Verifying;

  const auto result=job.done.load();
  if (result==Result::Pending) return;
  if (ui.stage==Stage::Cancelling) {
    if (interrupted==Result::Cancelled) ui={};
    else fail(interrupted);
    return;
  }
  if (result==Result::Checked) {
    ui.version=job.manifest.version;
    ui.bytes=job.manifest.bytes;
    ui.notes=job.manifest.notes;
    ui.stage=ui.version>build ? Stage::Available : Stage::Current;
  } else if (result==Result::Verified) {
    if (!keychain::powered()) return fail(Result::Power);
    if (esp_ota_set_boot_partition(job.target)!=ESP_OK) return fail(Result::Flash);
    ui.stage=Stage::Restarting;
    restartAt=millis();
  } else fail(result);
}

} // namespace ota
