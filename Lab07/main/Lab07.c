/*
 * ใบงานท้ายบท: Blink External LED (GPIO 18) 250ms ON / 250ms OFF
 * อ้างอิง: 
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gptimer.h"
#include "driver/gpio.h" // เรียกใช้ไลบรารี GPIO
#include "esp_log.h"

static const char *TAG = "Lab07_End_External";

// *** กำหนดขา GPIO สำหรับ LED ภายนอกตรงนี้ ***
#define LED_PIN 13 

typedef struct {
    uint64_t event_count;
} example_queue_element_t;

// ฟังก์ชัน ISR: ทำงานเมื่อ Timer นับครบ 250ms
static bool IRAM_ATTR example_timer_on_alarm_cb(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata, void *user_data)
{
    BaseType_t high_task_awoken = pdFALSE;
    QueueHandle_t queue = (QueueHandle_t)user_data;
    
    // ส่งข้อมูลเข้า Queue เพื่อบอก Main Task ว่าครบเวลาแล้ว
    example_queue_element_t ele = {
        .event_count = edata->count_value
    };
    xQueueSendFromISR(queue, &ele, &high_task_awoken);
    
    return (high_task_awoken == pdTRUE);
}

void app_main(void)
{
    // 1. ตั้งค่าขา GPIO 18 ให้เป็น Output
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
    int led_state = 0; // ตัวแปรเก็บสถานะไฟ (0=ดับ, 1=ติด)

    // สร้าง Queue
    example_queue_element_t ele;
    QueueHandle_t queue = xQueueCreate(10, sizeof(example_queue_element_t));

    // 2. ตั้งค่า Timer (ความละเอียด 1MHz)
    gptimer_handle_t gptimer = NULL;
    gptimer_config_t timer_config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000, // 1MHz (1 tick = 1 us)
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&timer_config, &gptimer));

    gptimer_event_callbacks_t cbs = {
        .on_alarm = example_timer_on_alarm_cb,
    };
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(gptimer, &cbs, queue));
    ESP_ERROR_CHECK(gptimer_enable(gptimer));

    // 3. ตั้งค่า Alarm ให้เกิดทุกๆ 250ms
    ESP_LOGI(TAG, "Start blinking External LED every 250ms...");
    gptimer_alarm_config_t alarm_config = {
        .reload_count = 0,
        .alarm_count = 250000, // 250,000 ticks = 250 ms (0.25 วินาที) 
        .flags.auto_reload_on_alarm = true, // ให้วนลูปนับใหม่เรื่อยๆ
    };
    ESP_ERROR_CHECK(gptimer_set_alarm_action(gptimer, &alarm_config));
    ESP_ERROR_CHECK(gptimer_start(gptimer));

    // 4. ลูปหลัก: รอรับสัญญาณแล้วสั่งเปิด/ปิดไฟ
    while (1) {
        if (xQueueReceive(queue, &ele, pdMS_TO_TICKS(2000))) {
            // สลับสถานะไฟ (Toggle)
            led_state = !led_state;
            gpio_set_level(LED_PIN, led_state);
            
            // พิมพ์บอกสถานะ (Optional)
            // ESP_LOGI(TAG, "LED GPIO %d State: %s", LED_PIN, led_state ? "ON" : "OFF");
        }
    }
}