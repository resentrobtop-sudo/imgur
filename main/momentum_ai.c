/*
 * Momentum AI - ESP32-S3 starter application
 *
 * This is a buildable ESP-IDF scaffold, NOT a trained language model.
 * A real generative assistant also requires compatible model weights and
 * an inference runtime. Those cannot be reconstructed from a compiled .fap.
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"

static const char *TAG = "MomentumAI";

#define INPUT_MAX 256
#define HISTORY_MAX 4

typedef struct {
    char user[INPUT_MAX];
    char assistant[INPUT_MAX];
} chat_turn_t;

static chat_turn_t history[HISTORY_MAX];
static unsigned history_count = 0;

/*
 * Model integration boundary.
 * Replace this function with an inference call to a small, quantized,
 * ESP32-S3-compatible model. It deliberately does not pretend that a
 * phrase table is a neural network.
 */
static esp_err_t model_generate(
    const char *prompt,
    char *output,
    size_t output_size
) {
    (void)prompt;
    if (!output || output_size == 0) return ESP_ERR_INVALID_ARG;

    snprintf(output, output_size,
             "Локальная языковая модель пока не подключена. "
             "Нужны совместимый inference runtime и файл весов модели.");
    return ESP_ERR_NOT_SUPPORTED;
}

static void print_device_info(void) {
    size_t internal_free =
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    size_t psram_free =
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

    ESP_LOGI(TAG, "ESP32-S3 offline assistant");
    ESP_LOGI(TAG, "Free internal RAM: %u bytes",
             (unsigned)internal_free);
    ESP_LOGI(TAG, "Free PSRAM: %u bytes",
             (unsigned)psram_free);
}

static void add_history(const char *user, const char *assistant) {
    if (history_count == HISTORY_MAX) {
        memmove(&history[0], &history[1],
                sizeof(chat_turn_t) * (HISTORY_MAX - 1));
        history_count--;
    }

    snprintf(history[history_count].user, INPUT_MAX, "%s", user);
    snprintf(history[history_count].assistant, INPUT_MAX, "%s", assistant);
    history_count++;
}

static void build_prompt(const char *question, char *prompt, size_t cap) {
    size_t used = 0;
    used += snprintf(prompt + used, cap - used,
        "Ты Momentum AI — простой русскоязычный помощник. "
        "Отвечай своими словами, кратко и понятно. "
        "Учитывай историю разговора. Не выдумывай факты.\n");

    for (unsigned i = 0; i < history_count && used < cap; i++) {
        used += snprintf(prompt + used, cap - used,
            "Пользователь: %s\nMomentum: %s\n",
            history[i].user, history[i].assistant);
    }

    if (used < cap) {
        snprintf(prompt + used, cap - used, "Пользователь: %s\nMomentum:", question);
    }
}

void app_main(void) {
    static char input[INPUT_MAX];
    static char prompt[1536];
    static char answer[INPUT_MAX];

    print_device_info();
    ESP_LOGI(TAG, "Ready. Enter text through the serial console.");

    while (1) {
        printf("\nТы: ");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) != NULL) {
            input[strcspn(input, "\r\n")] = '\0';
            if (input[0] == '\0') continue;

            build_prompt(input, prompt, sizeof(prompt));
            esp_err_t err = model_generate(prompt, answer, sizeof(answer));

            printf("Momentum: %s\n", answer);
            add_history(input, answer);

            if (err != ESP_OK) {
                ESP_LOGW(TAG,
                    "No neural model is linked yet (err=%s). "
                    "This scaffold builds, but does not generate AI answers.",
                    esp_err_to_name(err));
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
