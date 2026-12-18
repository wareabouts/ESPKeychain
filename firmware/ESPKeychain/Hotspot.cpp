#include "Hotspot.h"
#include "Pixel.h"
#include "WifiQr.h"
#include <stdio.h>

#ifdef ARDUINO
#include <Arduino.h>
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
bool running;
char name[9], pass[17], address[16];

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

bool startRadio() {
  if (!network) {
    if (esp_netif_init() != ESP_OK) return false;
    const auto loop = esp_event_loop_create_default();
    if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE) return false;
    network = true;
  }
  // Use the fallible steps from esp_netif_create_default_wifi_ap so an
  // allocation failure can return to the launcher for a retry.
  esp_netif_config_t net = ESP_NETIF_DEFAULT_WIFI_AP();
  iface = esp_netif_new(&net);
  if (!iface || esp_netif_attach_wifi_ap(iface) != ESP_OK ||
      esp_wifi_set_default_wifi_ap_handlers() != ESP_OK) return false;

  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  init.nvs_enable = 0;
  if (esp_wifi_init(&init) != ESP_OK) return false;
  driver = true;
  if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
      esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK) return false;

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
#endif
}  // namespace

bool start() {
  if (running) return true;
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

bool stop() {
#ifdef ARDUINO
  if (running && esp_wifi_stop() != ESP_OK) return false;
#endif
  running = false;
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
const char* ssid() { return name; }
const char* password() { return pass; }
const char* ip() { return address; }

unsigned clients() {
#ifdef ARDUINO
  wifi_sta_list_t list = {};
  if (running && esp_wifi_ap_get_sta_list(&list) == ESP_OK) return list.num;
#endif
  return 0;
}

void draw(keychain::Screen& screen) {
  screen.panelOn = true;
  screen.clear();
  if (!running) return pixel::text(screen, 37, 60, "WI-FI OFF");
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
