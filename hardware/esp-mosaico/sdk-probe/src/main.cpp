#include <Arduino.h>
#include <Network.h>
#include <WiFi.h>
#include <FS.h>
#ifdef DRAGON_PROBE_NIMBLE
#include <NimBLEDevice.h>
#else
#include <nimble/nimble_port.h>
#include <host/ble_gap.h>
#endif
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_efuse.h>
#include <esp_efuse_table.h>
#include <soc/soc_caps.h>

#ifndef CONFIG_IDF_TARGET_ESP32S31
#error This compatibility probe is only for ESP32-S31.
#endif
static_assert(SOC_WIFI_SUPPORTED && SOC_BLE_SUPPORTED, "Native radios are required");
static_assert(SOC_USB_OTG_SUPPORTED, "USB OTG is required for the existing USB features");

// Compile public interfaces used by the full firmware without transmitting anything.
[[maybe_unused]] static void compileRadioInterfaces() {
    wifi_csi_config_t csi{};
    esp_wifi_set_csi_config(&csi);
    esp_wifi_set_csi_rx_cb([](void*, wifi_csi_info_t*) {}, nullptr);
    esp_wifi_set_promiscuous_rx_cb([](void*, wifi_promiscuous_pkt_type_t) {});
    esp_now_register_recv_cb([](const esp_now_recv_info_t*, const uint8_t*, int) {});
    esp_now_peer_info_t peer{};
    peer.ifidx = WIFI_IF_STA;
    esp_now_add_peer(&peer);
#ifdef DRAGON_PROBE_NIMBLE
    NimBLEDevice::init("Dragon Detector SDK probe");
    NimBLEDevice::getScan()->setActiveScan(false);
    auto* client = NimBLEDevice::createClient();
    (void)client;
    auto* server = NimBLEDevice::createServer();
    (void)server;
    NimBLEDevice::deinit(true);
#else
    nimble_port_init();
    ble_gap_disc_cancel();
#endif
    USBHIDKeyboard keyboard;
    keyboard.begin();
    USB.begin();
}

// Retain the API references through linking without executing radio operations.
static void (*volatile radioApiLinkCheck)() = compileRadioInterfaces;

void setup() {
    Serial.begin(115200);
    uint16_t revision = 0;
    const auto result = esp_efuse_read_field_blob(ESP_EFUSE_USER_DATA, &revision, 16);
    Serial.println("Dragon Detector ESP-Mosaico SDK probe; not production firmware");
#ifdef DRAGON_PROBE_NIMBLE
    Serial.println("SDK_PROBE bluetooth=external-nimble-wrapper");
#else
    Serial.println("SDK_PROBE bluetooth=native-idf-interfaces-only");
#endif
    Serial.printf("SDK_PROBE radio_api_linked=%d\n", radioApiLinkCheck != nullptr);
    Serial.printf("SDK_PROBE chip=%s flash=%u psram=%u revision_read=%d revision=%04x\n",
                  ESP.getChipModel(), ESP.getFlashChipSize(), ESP.getPsramSize(), int(result), revision);
    // No GPIO, power, NAND, radio or module writes in the preparation probe.
}
void loop() { delay(1000); }
