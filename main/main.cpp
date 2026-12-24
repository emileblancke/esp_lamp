// Bring-up test: solid colours, a row sweep and a moving gradient, on repeat.
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "lamp";

constexpr int kSize = 64;

// The ceiling keeps the current well below what the panel draws at full white.
constexpr int kBrightnessMin = 8;
constexpr int kBrightnessMax = 96;
constexpr int kBrightnessStep = 8;
constexpr int kBrightnessStart = 32;

constexpr int kFrameMs = 20;

static int s_brightness = kBrightnessStart;
static uint8_t s_frame[kSize * kSize * 3];

static void init_buttons() {
    gpio_config_t config{};
    config.pin_bit_mask = (1ULL << board::kButtonUp) | (1ULL << board::kButtonDown);
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = GPIO_PULLUP_ENABLE;
    ESP_ERROR_CHECK(gpio_config(&config));
}

static void poll_buttons(Hub75Driver &display) {
    static bool up_was_down = false;
    static bool down_was_down = false;

    const bool up = gpio_get_level(board::kButtonUp) == 0;
    const bool down = gpio_get_level(board::kButtonDown) == 0;

    int change = 0;
    if (up && !up_was_down) change += kBrightnessStep;
    if (down && !down_was_down) change -= kBrightnessStep;
    up_was_down = up;
    down_was_down = down;

    if (change != 0) {
        s_brightness = std::clamp(s_brightness + change, kBrightnessMin, kBrightnessMax);
        display.set_brightness(s_brightness);
        ESP_LOGI(TAG, "Brightness %d", s_brightness);
    }
}

static void wait(Hub75Driver &display, int ms) {
    for (int elapsed = 0; elapsed < ms; elapsed += kFrameMs) {
        poll_buttons(display);
        vTaskDelay(pdMS_TO_TICKS(kFrameMs));
    }
}

static void show_solid(Hub75Driver &display, const char *name, uint8_t r, uint8_t g, uint8_t b) {
    ESP_LOGI(TAG, "Solid %s", name);
    display.fill(0, 0, kSize, kSize, r, g, b);
    display.fill(0, 0, 4, 4, 255, 255, 255);  // Marks the top-left corner
    display.flip_buffer();
    wait(display, 2000);
}

static void show_row_sweep(Hub75Driver &display) {
    ESP_LOGI(TAG, "Row sweep");
    for (int y = 0; y < kSize; y++) {
        display.clear();
        display.fill(0, y, kSize, 1, 255, 255, 255);
        display.flip_buffer();
        wait(display, 80);
    }
}

static uint8_t wave(float phase) { return static_cast<uint8_t>(127.5f + 127.5f * sinf(phase)); }

static void show_gradient(Hub75Driver &display, int duration_ms) {
    ESP_LOGI(TAG, "Gradient");
    const int64_t start = esp_timer_get_time();
    int frames = 0;
    float t = 0;
    while (t * 1000 < duration_ms) {
        t = (esp_timer_get_time() - start) / 1e6f;
        uint8_t *p = s_frame;
        for (int y = 0; y < kSize; y++) {
            for (int x = 0; x < kSize; x++) {
                const float phase = x * 0.05f + y * 0.03f + t * 0.8f;
                *p++ = wave(phase);
                *p++ = wave(phase + 2.094f);
                *p++ = wave(phase + 4.189f);
            }
        }
        display.draw_pixels(0, 0, kSize, kSize, s_frame, Hub75PixelFormat::RGB888);
        display.flip_buffer();
        frames++;
        wait(display, kFrameMs);
    }
    ESP_LOGI(TAG, "Gradient ran at %.1f fps", frames / t);
}

extern "C" void app_main() {
    init_buttons();

    Hub75Config config{};
    config.panel_width = kSize;
    config.panel_height = kSize;
    config.pins = board::hub75_pins();
    config.double_buffer = true;
    config.brightness = kBrightnessStart;

    static Hub75Driver display(config);
    if (!display.begin()) {
        ESP_LOGE(TAG, "Display did not start");
        return;
    }
    ESP_LOGI(TAG, "Display running, %dx%d", display.get_width(), display.get_height());

    while (true) {
        show_solid(display, "red", 255, 0, 0);
        show_solid(display, "green", 0, 255, 0);
        show_solid(display, "blue", 0, 0, 255);
        show_row_sweep(display);
        show_gradient(display, 20000);
    }
}
