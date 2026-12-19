#pragma once
// No networking or flash writes. Run each queued worker only when the test
// requests it, with deterministic interruption points inside the transfer.
#include <algorithm>
#include <cassert>
#include <string>

constexpr int ESP_OK=0, pdPASS=1;
struct esp_partition_t { uint32_t address,size; };
using esp_ota_handle_t=unsigned;
constexpr size_t OTA_WITH_SEQUENTIAL_WRITES=0xfffffffe;

namespace fakeOta {
enum class Fault { None, Task, Client, Connect, Headers, Read, Signature, Digest,
                   Begin, Write, End, Select };
struct Model {
  Fault fault=Fault::None;
  esp_partition_t slots[2]={{0x10000,ota::slotBytes},{0x1f0000,ota::slotBytes}};
  int active=0;
  uint32_t now=UINT32_MAX-500;
  bool on=true, reboot=false, selected=false;
  void (*worker)(void*)=nullptr;
  void (*afterChunk)()=nullptr;
  void (*beforeEnd)()=nullptr;
  bool working=false, client=false, writer=false, hashing=false, key=false;
  unsigned checks=0, begins=0, aborts=0, ends=0, selects=0;
  std::string url, body, signedPart, hashed, written;
  int response=200;
  bool cached=false, chunked=false, complete=true;
  size_t pos=0, length=0, fragment=761;

  void reply(const std::string& bytes) {
    body=bytes;
    length=body.size();
    pos=0;
  }
  void run() {
    assert(worker && !working);
    working=true;
    worker(nullptr);
    assert(!worker && !working && !client && !writer && !hashing && !key);
  }
};
inline Model m;
} // namespace fakeOta

using fakeOta::m;
using fakeOta::Fault;
inline uint32_t millis() { return m.now; }
namespace keychain { inline bool powered() { return m.on; } }
inline int xTaskCreate(void (*task)(void*),const char*,unsigned,void*,unsigned,void*) {
  assert(!m.worker);
  if (m.fault==Fault::Task) return 0;
  m.worker=task;
  return pdPASS;
}
inline void vTaskDelay(unsigned) {
  ++m.now;
  if (m.afterChunk) m.afterChunk();
}
inline void vTaskDelete(void*) {
  assert(m.working);
  m.working=false;
  m.worker=nullptr;
}
inline void esp_restart() { assert(m.selected); m.reboot=true; }

inline int esp_crt_bundle_attach(void*) { return ESP_OK; }
struct esp_http_client_config_t {
  const char *url,*user_agent;
  int timeout_ms,buffer_size;
  int (*crt_bundle_attach)(void*);
  bool disable_auto_redirect;
};
using esp_http_client_handle_t=fakeOta::Model*;
inline esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t* cfg) {
  assert(m.working && !m.client);
  assert(cfg->disable_auto_redirect && cfg->crt_bundle_attach==esp_crt_bundle_attach);
  assert(cfg->timeout_ms>0 && cfg->user_agent && *cfg->user_agent);
  m.url=cfg->url;
  if (m.fault==Fault::Client) return nullptr;
  m.client=true;
  return &m;
}
inline int esp_http_client_set_header(esp_http_client_handle_t,const char* k,const char* v) {
  assert(!strcmp(k,"Accept-Encoding") && !strcmp(v,"identity"));
  return ESP_OK;
}
inline int esp_http_client_open(esp_http_client_handle_t,int) {
  return m.fault==Fault::Connect ? -1 : ESP_OK;
}
inline int64_t esp_http_client_fetch_headers(esp_http_client_handle_t) {
  if (m.fault==Fault::Headers) return -1;
  return m.chunked ? 0 : int64_t(m.length);
}
inline int esp_http_client_get_status_code(esp_http_client_handle_t) { return m.response; }
inline bool esp_http_client_is_chunked_response(esp_http_client_handle_t) { return m.chunked; }
inline bool esp_http_client_is_complete_data_received(esp_http_client_handle_t) {
  // The parser may already be done while *all* bytes are still buffered.
  return m.complete && (m.cached || m.pos==m.body.size()) && (m.chunked || m.body.size()==m.length);
}
inline int esp_http_client_read(esp_http_client_handle_t,char* data,int size) {
  assert(m.client && size>0);
  if (m.fault==Fault::Read && m.pos) return -1;
  const size_t n=std::min({size_t(size),m.fragment,m.body.size()-m.pos});
  memcpy(data,m.body.data()+m.pos,n);
  m.pos+=n;
  return int(n);
}
inline void esp_http_client_cleanup(esp_http_client_handle_t) {
  assert(m.client);
  m.client=false;
}

// Sentinels exercise the verification decisions, with no cryptography here.
constexpr uint8_t releaseKey[]={0};
constexpr int MBEDTLS_MD_SHA256=1;
struct mbedtls_pk_context {};
struct mbedtls_sha256_context {};
inline void mbedtls_pk_init(mbedtls_pk_context*) { assert(!m.key); m.key=true; }
inline void mbedtls_pk_free(mbedtls_pk_context*) { assert(m.key); m.key=false; }
inline int mbedtls_pk_parse_public_key(mbedtls_pk_context*,const uint8_t* key,size_t n) {
  assert(key==releaseKey && n==sizeof releaseKey);
  return 0;
}
inline int mbedtls_sha256(const uint8_t* bytes,size_t n,uint8_t* digest,int mode) {
  assert(mode==0);
  m.signedPart.assign(reinterpret_cast<const char*>(bytes),n);
  memset(digest,0x55,32);
  return 0;
}
inline int mbedtls_pk_verify(mbedtls_pk_context*,int algorithm,const uint8_t* digest,size_t size,
                             const uint8_t* signature,size_t n) {
  ++m.checks;
  assert(m.key && algorithm==MBEDTLS_MD_SHA256 && size==32 && digest[0]==0x55);
  assert(n==70 && signature[0]==0xbb && signature[n-1]==0xbb);
  return m.fault==Fault::Signature ? -1 : 0;
}
inline void mbedtls_sha256_init(mbedtls_sha256_context*) { assert(!m.hashing); m.hashing=true; }
inline void mbedtls_sha256_free(mbedtls_sha256_context*) { assert(m.hashing); m.hashing=false; }
inline int mbedtls_sha256_starts(mbedtls_sha256_context*,int mode) {
  assert(!mode);
  m.hashed.clear();
  return 0;
}
inline int mbedtls_sha256_update(mbedtls_sha256_context*,const uint8_t* bytes,size_t n) {
  m.hashed.append(reinterpret_cast<const char*>(bytes),n);
  return 0;
}
inline int mbedtls_sha256_finish(mbedtls_sha256_context*,uint8_t* digest) {
  assert(m.hashed==m.written);
  memset(digest,m.fault==Fault::Digest ? 0xff : 0xaa,32);
  return 0;
}

inline const esp_partition_t* esp_ota_get_running_partition() { return &m.slots[m.active]; }
inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) {
  return &m.slots[1-m.active];
}
inline int esp_ota_begin(const esp_partition_t* slot,size_t size,esp_ota_handle_t* handle) {
  assert(!m.writer && slot==&m.slots[1-m.active] && size==OTA_WITH_SEQUENTIAL_WRITES);
  ++m.begins;
  if (m.fault==Fault::Begin) return -1;
  *handle=7;
  m.writer=true;
  m.written.clear();
  return ESP_OK;
}
inline int esp_ota_write(esp_ota_handle_t handle,const void* data,size_t size) {
  assert(m.working && handle==7 && m.writer && size && size<=2048);
  if (m.fault==Fault::Write) return -1;
  m.written.append(static_cast<const char*>(data),size);
  return ESP_OK;
}
inline void esp_ota_abort(esp_ota_handle_t handle) {
  assert(m.writer && handle==7);
  m.writer=false;
  ++m.aborts;
}
inline int esp_ota_end(esp_ota_handle_t handle) {
  assert(m.writer && handle==7 && m.written==m.body);
  if (m.beforeEnd) m.beforeEnd();
  m.writer=false;
  ++m.ends;
  return m.fault==Fault::End ? -1 : ESP_OK;
}
inline int esp_ota_set_boot_partition(const esp_partition_t* slot) {
  assert(slot==&m.slots[1-m.active] && !m.working && !m.writer && !m.client && m.ends==1);
  ++m.selects;
  if (m.fault==Fault::Select) return -1;
  m.selected=true;
  return ESP_OK;
}
