#include "Hotspot.h"
#include "Pixel.h"
#include "WifiQr.h"
#include <stdio.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <atomic>
#include <bootloader_random.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <esp_wifi_default.h>

// The XIAO variant's initVariant() already drives both LOW for the onboard antenna.
static_assert(WIFI_ENABLE == 3 && WIFI_ANT_CONFIG == 14, "Check the XIAO antenna pins");
#endif

namespace hotspot {
namespace {
bool running, station;
char name[9], pass[17], address[16];
char stationName[33];

void credentials() {
  constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  static_assert(sizeof alphabet == 33);
  uint8_t entropy[20];
#ifdef ARDUINO
  // The console releases the optional battery ADC first. Neither ADC nor
  // RF may be in use while the SAR entropy source is running.
  bootloader_random_enable();
  esp_fill_random(entropy, sizeof entropy);
  bootloader_random_disable();
#else
  // Deterministic native test fixtures. No host network or radio calls.
  static uint32_t seed = 1;
  for (auto& byte : entropy) {
    seed = seed * 1664525u + 1013904223u;
    byte = seed >> 24;
  }
#endif
  memcpy(name, "KEY-", 4);
  for (int i=0; i<4; ++i) name[4+i] = alphabet[entropy[i] & 31];
  for (int i=0; i<16; ++i) pass[i] = alphabet[entropy[4+i] & 31];
  wifiqr::erase(entropy, sizeof entropy);
}

#ifdef ARDUINO
esp_netif_t* iface;
bool driver, network;
esp_event_handler_instance_t subscription;
std::atomic<unsigned> disconnectReason{0};

// The default ESP event loop runs on another task. Pass just the reason
// back to the main loop, which owns all buffers and driver lifecycle calls.
void disconnected(void*, esp_event_base_t, int32_t, void* data) {
  auto* event = static_cast<wifi_event_sta_disconnected_t*>(data);
  disconnectReason.store(event && event->reason ? unsigned(event->reason) : unsigned(WIFI_REASON_UNSPECIFIED));
}

bool initRadio() {
  if (!network) {
    if (esp_netif_init() != ESP_OK) return false;
    const auto loop = esp_event_loop_create_default();
    if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE) return false;
    network = true;
  }
  // Use the fallible steps from esp_netif_create_default_wifi_* so an
  // allocation failure can return to the launcher for a retry.
  if (station) {
    esp_netif_config_t net = ESP_NETIF_DEFAULT_WIFI_STA();
    iface = esp_netif_new(&net);
    if (!iface || esp_netif_attach_wifi_station(iface) != ESP_OK ||
        esp_wifi_set_default_wifi_sta_handlers() != ESP_OK) return false;
  } else {
    esp_netif_config_t net = ESP_NETIF_DEFAULT_WIFI_AP();
    iface = esp_netif_new(&net);
    if (!iface || esp_netif_attach_wifi_ap(iface) != ESP_OK ||
        esp_wifi_set_default_wifi_ap_handlers() != ESP_OK) return false;
  }

  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  init.nvs_enable = 0;
  if (esp_wifi_init(&init) != ESP_OK) return false;
  driver = true;
  return esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
         esp_wifi_set_mode(station ? WIFI_MODE_STA : WIFI_MODE_AP) == ESP_OK;
}

bool startRadio() {
  if (!initRadio()) return false;
  // Set the private configuration before the first beacon.
  wifi_config_t config = {};
  memcpy(config.ap.ssid, name, sizeof name);
  config.ap.ssid_len = sizeof name - 1;
  memcpy(config.ap.password, pass, sizeof pass);
  config.ap.authmode = WIFI_AUTH_WPA2_PSK;
  config.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
  config.ap.channel = 1;
  config.ap.max_connection = 1;
  config.ap.beacon_interval = 100;
  config.ap.pmf_cfg.capable = true;
  const auto result = esp_wifi_set_config(WIFI_IF_AP, &config);
  wifiqr::erase(&config, sizeof config);
  if (result != ESP_OK || !keychain::powered() || esp_wifi_start() != ESP_OK) return false;
  running = true;

  // The default event loop starts the DHCP server asynchronously.
  for (int i=0; i<100 && keychain::powered(); ++i) {
    esp_netif_dhcp_status_t status;
    if (esp_netif_dhcps_get_status(iface, &status) != ESP_OK) return false;
    if (status == ESP_NETIF_DHCP_STARTED) {
      esp_netif_ip_info_t info = {};
      if (esp_netif_get_ip_info(iface, &info) != ESP_OK || !info.ip.addr) return false;
      snprintf(address, sizeof address, IPSTR, IP2STR(&info.ip));
      return true;
    }
    delay(10);
  }
  return false;
}

bool startStation(const char* password) {
  if (!initRadio()) return false;
  disconnectReason.store(0);
  if (esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                          disconnected, nullptr, &subscription) != ESP_OK) return false;
  wifi_config_t config = {};
  // The full 32-byte SSID field is valid without a trailing NUL.
  memcpy(config.sta.ssid, stationName, strlen(stationName));
  memcpy(config.sta.password, password, strlen(password));
  config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  config.sta.pmf_cfg.capable = true;
  config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  const auto result = esp_wifi_set_config(WIFI_IF_STA, &config);
  wifiqr::erase(&config, sizeof config);
  if (result != ESP_OK || !keychain::powered() || esp_wifi_start() != ESP_OK) return false;
  running = true;
  // Association, authentication and DHCP complete outside the frame loop.
  return keychain::powered() && esp_wifi_connect() == ESP_OK;
}
#endif
}  // namespace

bool start() {
  if (running) return !station;
#ifdef ARDUINO
  if (!keychain::powered() || !stop()) return false;
#endif
  credentials();
#ifdef ARDUINO
  if (!startRadio()) {
    stop();
    return false;
  }
#else
  strcpy(address, "192.168.4.1");
  running = true;
#endif
  return true;
}

const char* join(const char* ssid, const char* key) {
  if (running) return "STOP WI-FI FIRST";
  if (!ssid || !*ssid || strlen(ssid)>32) return "NAME 1-32 CHARS";
  if (!key || strlen(key)<8 || strlen(key)>63) return "PASSWORD 8-63 CHARS";
  for (const char* p=key; *p; ++p)
    if (*p<' ' || *p>'~') return "CHECK PASSWORD";
#ifdef ARDUINO
  if (!keychain::powered() || !stop()) return "WI-FI ERROR / RETRY";
#endif
  station = true;
  strcpy(stationName, ssid);
#ifdef ARDUINO
  if (!startStation(key)) {
    stop();
    return "WI-FI ERROR / RETRY";
  }
#else
  running = true;
#endif
  return nullptr;
}

Link link() {
  if (!running || !station) return Link::Failed;
#ifdef ARDUINO
  switch (disconnectReason.load()) {
    case 0: break;
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD: return Link::NoNetwork;
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT: return Link::BadKey;
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD: return Link::Security;
    default: return Link::Failed;
  }
  wifi_ap_record_t ap;
  if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return Link::Searching;
  esp_netif_ip_info_t info = {};
  if (!esp_netif_is_netif_up(iface) || esp_netif_get_ip_info(iface, &info)!=ESP_OK ||
      !info.ip.addr) return Link::WaitingIP;
  snprintf(address, sizeof address, IPSTR, IP2STR(&info.ip));
#else
  strcpy(address, "192.0.2.8");
#endif
  return Link::Online;
}

bool stop() {
#ifdef ARDUINO
  if (subscription) {
    if (esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                              subscription) != ESP_OK) return false;
    subscription = nullptr;
  }
  if (running && esp_wifi_stop() != ESP_OK) return false;
#endif
  running = station = false;
  wifiqr::erase(stationName, sizeof stationName);
  wifiqr::erase(name, sizeof name);
  wifiqr::erase(pass, sizeof pass);
  wifiqr::erase(address, sizeof address);
#ifdef ARDUINO
  if (driver && esp_wifi_deinit() != ESP_OK) return false;
  driver = false;
  if (iface) {
    esp_netif_destroy_default_wifi(iface);
    iface = nullptr;
  }
#endif
  return true;
}

bool active() { return running; }
const char* ssid() { return station ? stationName : name; }
const char* password() { return pass; }
const char* ip() { return address; }

unsigned clients() {
#ifdef ARDUINO
  wifi_sta_list_t list = {};
  if (running && !station && esp_wifi_ap_get_sta_list(&list) == ESP_OK) return list.num;
#endif
  return 0;
}

void draw(keychain::Screen& screen) {
  screen.panelOn = true;
  screen.clear();
  if (!running || station) return pixel::text(screen, 37, 60, "AP OFF");
  char message[43];
  static_assert(sizeof "WIFI:T:WPA;S:;P:;;" + sizeof name-1 + sizeof pass-1 == sizeof message);
  snprintf(message, sizeof message, "WIFI:T:WPA;S:%s;P:%s;;", name, pass);
  wifiqr::Code qr;
  qr.encode(message);
  // Three pixels per module plus a white border four modules wide.
  pixel::fill(screen, 8, 2, 111, 111);
  for (int y=0; y<qr.size; ++y)
    for (int x=0; x<qr.size; ++x)
      if (qr.dark(x, y)) pixel::fill(screen, 20+3*x, 14+3*y, 3, 3, false);
  pixel::text(screen, 19, 118, "TAP FOR DETAILS");
  wifiqr::erase(&qr, sizeof qr);
  wifiqr::erase(message, sizeof message);
}
}  // namespace hotspot
