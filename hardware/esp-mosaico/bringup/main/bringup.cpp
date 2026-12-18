#include "board_pins.h"
#include "rectangular_launcher.h"
#include "rectangular_navigation.h"
#include <bsp/esp_mosaico.h>
#include <esp_event.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <mosaico_nand_storage.h>
#include <nvs_flash.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <atomic>
#include <cmath>

namespace {
constexpr char Tag[] = "mosaico-bringup";
constexpr auto Palette = dragon::UiPalettes[3];
constexpr int Radar = 1, Audio = 2, Clock = 133, Storage = 4, Power = 5;
constexpr dragon::WatchApp Apps[] = {
    {"Wi-Fi receive", "Count access points with a passive scan", Radar, 1, 0},
    {"Speaker", "Play a short, low-volume test tone", Audio, int(p4ui::Action::Library), 1},
    {"Square clock", "Check the display and second-by-second updates", Clock, 133, 2},
    {"Device storage", "Check NAND without formatting", Storage, 32, 3},
    {"Battery", "Read the onboard fuel gauge", Power, 40, 3},
};
dragon::RectangularLauncher launcher;
dragon::WatchHomeSwipe backSwipe;
esp_lcd_panel_handle_t panel;
esp_lcd_touch_handle_t touch;
SemaphoreHandle_t transferDone;
bool commandOpen = true, openCommand = false;
int activePage = 0, pendingPage = 0;
std::atomic<int> result{0};
std::atomic<bool> finished{false};
bool running = false;
lv_obj_t* statusLine;
lv_timer_t* clockTimer;

bool transferComplete(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(transferDone, &wake);
    return wake == pdTRUE;
}
void flush(lv_disp_drv_t* driver, const lv_area_t* area, lv_color_t* pixels) {
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2+1, area->y2+1, pixels));
    if (xSemaphoreTake(transferDone, pdMS_TO_TICKS(1000)) != pdTRUE) {
        ESP_LOGE(Tag, "LCD transfer timed out");
        abort();
    }
    lv_disp_flush_ready(driver);
}
void roundArea(lv_disp_drv_t*, lv_area_t* area) {
    area->x1 &= ~1; area->y1 &= ~1;
    area->x2 |= 1; area->y2 |= 1;
}
void readTouch(lv_indev_drv_t*, lv_indev_data_t* data) {
    static uint16_t lastX = 0, lastY = 0;
    esp_lcd_touch_point_data_t point{};
    uint8_t count = 0;
    const bool down = esp_lcd_touch_read_data(touch) == ESP_OK &&
        esp_lcd_touch_get_data(touch, &point, &count, 1) == ESP_OK &&
        count && point.x < SCREEN_WIDTH && point.y < SCREEN_HEIGHT;
    if (down) { lastX = point.x; lastY = point.y; }
    if (backSwipe.update(down, lastX, lastY, SCREEN_WIDTH, SCREEN_HEIGHT, !commandOpen)) openCommand = true;
    data->point = {static_cast<lv_coord_t>(lastX), static_cast<lv_coord_t>(lastY)};
    data->state = down && !backSwipe.consumed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}
void displayBegin() {
    transferDone = xSemaphoreCreateBinary();
    if (!transferDone) abort();
    const bsp_display_config_t config = BSP_DISPLAY_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(bsp_display_new(&config, &panel));
    esp_lcd_panel_io_callbacks_t callbacks{};
    callbacks.on_color_trans_done = transferComplete;
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(bsp_display_get_panel_io(), &callbacks, nullptr));
    ESP_ERROR_CHECK(bsp_touch_new(BSP_DISPLAY_ROTATE_0, &touch));
    // The BSP allocates its SPI DMA descriptors for an eight-row transfer.
    constexpr size_t Pixels = SCREEN_WIDTH * 8;
    static lv_disp_draw_buf_t buffer;
    auto* pixels = static_cast<lv_color_t*>(heap_caps_malloc(Pixels * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    if (!pixels) abort();
    lv_init();
    lv_disp_draw_buf_init(&buffer, pixels, nullptr, Pixels);
    static lv_disp_drv_t driver;
    lv_disp_drv_init(&driver);
    driver.hor_res = SCREEN_WIDTH;
    driver.ver_res = SCREEN_HEIGHT;
    driver.flush_cb = flush;
    driver.rounder_cb = roundArea;
    driver.draw_buf = &buffer;
    lv_disp_drv_register(&driver);
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = readTouch;
    auto* pointer = lv_indev_drv_register(&input);
    if (pointer) lv_timer_set_period(pointer->driver->read_timer, 12);
    ESP_ERROR_CHECK(bsp_display_on());
    ESP_ERROR_CHECK(bsp_display_brightness_set(45));
}

int receiveCount() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_OK) err = esp_netif_init();
    if (err == ESP_ERR_INVALID_STATE) err = ESP_OK;
    if (err == ESP_OK) {
        err = esp_event_loop_create_default();
        if (err == ESP_ERR_INVALID_STATE) err = ESP_OK;
    }
    if (err != ESP_OK) return -err;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    config.nvs_enable = false;
    err = esp_wifi_init(&config);
    if (err != ESP_OK) return -err;
    err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err == ESP_OK) err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_start();
    wifi_scan_config_t scan{};
    scan.scan_type = WIFI_SCAN_TYPE_PASSIVE;
    scan.scan_time.passive = 220;
    if (err == ESP_OK) err = esp_wifi_scan_start(&scan, true);
    uint16_t count = 0;
    if (err == ESP_OK) err = esp_wifi_scan_get_ap_num(&count);
    esp_wifi_clear_ap_list();
    esp_wifi_stop();
    esp_wifi_deinit();
    return err == ESP_OK ? count : -err;
}
int tone() {
    auto speaker = bsp_audio_codec_speaker_init();
    if (!speaker) return -ESP_ERR_NOT_FOUND;
    esp_codec_dev_sample_info_t config{};
    config.sample_rate = 16000;
    config.bits_per_sample = 16;
    config.channel = 2;
    if (esp_codec_dev_open(speaker, &config) != ESP_CODEC_DEV_OK) return -ESP_ERR_INVALID_STATE;
    int status = esp_codec_dev_set_out_vol(speaker, 25);
    int16_t samples[320];
    for (unsigned i = 0; i < 160; ++i) {
        samples[2*i] = samples[2*i+1] = static_cast<int16_t>(1200 * std::sin(i * 6.2831853f * 0.0625f));
    }
    for (unsigned i = 0; i < 15 && status == ESP_CODEC_DEV_OK; ++i) status = esp_codec_dev_write(speaker, samples, sizeof(samples));
    esp_codec_dev_close(speaker);
    return status == ESP_CODEC_DEV_OK ? 0 : -ESP_ERR_INVALID_RESPONSE;
}
void testPeripheral(void* parameter) {
    const int page = static_cast<int>(reinterpret_cast<intptr_t>(parameter));
    int output = 0;
    if (page == Radar) output = receiveCount();
    if (page == Audio) output = tone();
    if (page == Storage) {
        auto err = mosaico_nand_storage_mount(nullptr);
        if (err == ESP_OK) err = mosaico_nand_storage_unmount();
        output = -err;
    }
    if (page == Power) {
        auto err = bsp_battery_init();
        bsp_battery_status_t gauge{};
        if (err == ESP_OK) err = bsp_battery_read(&gauge);
        output = err == ESP_OK ? gauge.state_of_charge : -err;
    }
    result.store(output);
    finished.store(true);
    vTaskDelete(nullptr);
}
lv_obj_t* label(const char* value, const lv_font_t* font, lv_align_t alignment, int y, uint32_t color) {
    auto* object = lv_label_create(lv_scr_act());
    lv_label_set_text(object, value);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_align(object, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(object, SCREEN_WIDTH - 48);
    lv_obj_align(object, alignment, 0, y);
    return object;
}
void clearScreen() {
    if (clockTimer) { lv_timer_del(clockTimer); clockTimer = nullptr; }
    launcher.awake(false);
    lv_obj_clean(lv_scr_act());
    launcher.forget();
    statusLine = nullptr;
}
void showCommand() {
    clearScreen();
    commandOpen = true;
    launcher.create(lv_scr_act(), Palette, Apps, sizeof(Apps)/sizeof(*Apps), [](int page) { pendingPage = page; });
    launcher.awake(true);
}
void showPage(int page) {
    clearScreen();
    commandOpen = false;
    activePage = page;
    if (page == Clock) {
        label("Square clock preview", &lv_font_montserrat_20, LV_ALIGN_TOP_MID, 36, Palette.accent);
        statusLine = label("00:00", &lv_font_montserrat_48, LV_ALIGN_CENTER, 0, Palette.ink);
        clockTimer = lv_timer_create([](lv_timer_t*) {
            const unsigned elapsed = esp_timer_get_time() / 1000000;
            lv_label_set_text_fmt(statusLine, "%02u:%02u", elapsed / 60, elapsed % 60);
        }, 1000, nullptr);
    } else {
        for (const auto& app : Apps) if (app.action == page)
            label(app.name, &lv_font_montserrat_26, LV_ALIGN_TOP_MID, 40, Palette.accent);
        statusLine = label("Checking the board…", &lv_font_montserrat_20, LV_ALIGN_CENTER, 0, Palette.ink);
        finished.store(false);
        running = xTaskCreate(testPeripheral, "board-test", 6144, reinterpret_cast<void*>(static_cast<intptr_t>(page)), 2, nullptr) == pdPASS;
        if (!running) lv_label_set_text(statusLine, "Test task unavailable");
    }
    label("Swipe up to return", &lv_font_montserrat_16, LV_ALIGN_BOTTOM_MID, -28, Palette.muted);
}
void showResult() {
    const int value = result.load();
    ESP_LOGI(Tag, "page=%d result=%d", activePage, value);
    if (value < 0) lv_label_set_text_fmt(statusLine, "Check failed: %s", esp_err_to_name(-value));
    else if (activePage == Radar) lv_label_set_text_fmt(statusLine, "%d access points heard", value);
    else if (activePage == Power) lv_label_set_text_fmt(statusLine, "Battery %d%%", value);
    else if (activePage == Audio) lv_label_set_text(statusLine, "Tone sent to the speaker");
    else lv_label_set_text(statusLine, "Device storage mounted successfully");
}
}

extern "C" void app_main() {
    bsp_board_variant_t variant;
    ESP_ERROR_CHECK(bsp_board_variant_get(&variant));
    ESP_ERROR_CHECK(bsp_power_init());
    ESP_ERROR_CHECK(bsp_power_set_vcc_3v3(true));
    ESP_ERROR_CHECK(bsp_i2c_init());
    displayBegin();
    auto* screen = lv_scr_act();
    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(Palette.bg), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    ESP_LOGI(Tag, "READY revision=%s display=480x480", variant == BSP_BOARD_VARIANT_V1_0 ? "1.0" : "1.1/1.2");
    showCommand();
    for (;;) {
        lv_timer_handler();
        if (running && finished.load()) { running = false; showResult(); }
        if (openCommand && !running && !backSwipe.down) { openCommand = false; showCommand(); }
        if (pendingPage) { const int next = pendingPage; pendingPage = 0; showPage(next); }
        vTaskDelay(pdMS_TO_TICKS(8));
    }
}
