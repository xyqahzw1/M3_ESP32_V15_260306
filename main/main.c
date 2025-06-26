#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"

#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_main.h"
#include "gatts_table_creat_demo.h"
#include "mybluetooth.h"
#include "driver/i2c.h"
#include "ADS1115.h"
#include "mydelay.h"

#include "myi2c.h"

#define BL_GPIO 18
#define TOUGH1_GPIO GPIO_NUM_4
#define TOUGH2_GPIO GPIO_NUM_5
#define TOUGH3_GPIO GPIO_NUM_6
#define TOUGH4_GPIO GPIO_NUM_7
#define TOUGH_sw_GPIO 0         // 触摸传感器连接LDO使能引脚
#define TOUGH_sw1_GPIO 3       // 触摸传感器连接开关按键引脚
uint16_t heart_rate_handle_table[HRS_IDX_NB];
bool notify_flag = false;
int send_count = 0;

TaskHandle_t *pTask3 = NULL;

void init()
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BL_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf);

    gpio_config_t io_conf1 = {
        .pin_bit_mask = (1ULL << TOUGH1_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf1);

    gpio_config_t io_conf3 = {
        .pin_bit_mask = (1ULL << TOUGH2_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf3);

    gpio_config_t io_conf4 = {
        .pin_bit_mask = (1ULL << TOUGH3_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf4);

    gpio_config_t io_conf5 = {
        .pin_bit_mask = (1ULL << TOUGH4_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf5);

    gpio_config_t io_conf2 = {
        .pin_bit_mask = (1ULL << TOUGH_sw_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf2);

    gpio_config_t io_conf6 = {
        .pin_bit_mask = (1ULL << TOUGH_sw1_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&io_conf6);
}

static void get_val(void *arg)
{
    uint8_t buf[10] = {0}; // 包头+1个气压传感器数值+光学位移传感器数值+接触压力传感器数值+数据发送次数+包尾
    buf[0] = 0xFF;
    // buf[10] = 0xFE;
    buf[9] = 0xFE;

    uint16_t temp = 0;
    TickType_t xLastWakeTime;
    while (1)
    {
        xLastWakeTime = xTaskGetTickCount();
        if (notify_flag == true)
        {
            buf[5] = gpio_get_level(TOUGH4_GPIO);
            buf[6] = gpio_get_level(TOUGH1_GPIO);
            buf[7] = gpio_get_level(TOUGH2_GPIO);
            buf[8] = gpio_get_level(TOUGH3_GPIO);
            // buf[9] = gpio_get_level(TOUGH4_GPIO);
            temp = ADS1115_ReadVoltage(0);
            // ESP_LOGI("SENSOR", "Current temp: %ud", temp);
            // buf[1] = (temp >> 12) & 0x0f;
            // buf[2] = (temp >> 8) & 0x0f; // 两个字节用来描述光学传感器的位置；
            // buf[3] = (temp >> 4) & 0x0f;
            // buf[4] = temp & 0x0f;

            buf[1] = temp/1000 + '0';
            buf[2] = (temp/100) % 10 + '0'; // 两个字节用来描述光学传感器的位置；
            buf[3] = (temp/10) % 10 + '0';
            buf[4] = temp % 10 + '0';

            if (connected)
            {
                if (gpio_get_level(TOUGH_sw1_GPIO) == 0)
                {
                    gpio_set_level(TOUGH_sw_GPIO, 0);
                    // delay_ms(500);
                }
                else
                {
                    gpio_set_level(TOUGH_sw_GPIO, 1);
                }
                esp_ble_gatts_set_attr_value(heart_rate_handle_table[IDX_CHAR_VAL_A], 1, buf);
                esp_ble_gatts_send_indicate(heart_rate_profile_tab[0].gatts_if, heart_rate_profile_tab[0].conn_id,
                                            heart_rate_handle_table[IDX_CHAR_VAL_A], sizeof(buf), buf, false);
            }
            send_count++;
            // esp_log_buffer_hex("TAG", buf, sizeof(buf));
            // esp_log_buffer_hex("TAG", &temp, sizeof(temp));
            // ESP_LOG_BUFFER_CHAR("TAG", &temp, sizeof(temp));
            printf("%u\n", temp);
        }
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(50));
    }
}

void app_main(void)
{
    esp_err_t ret;
    init();
    gpio_set_level(BL_GPIO, 1);
    gpio_set_level(TOUGH_sw_GPIO, 1);
    i2c_master_init();
    ADS1115_SetGain(GAIN_TWO);
    ADS1115_SetCompQue(COMPQUE_NONE);
    ADS1115_SetCompLat(COMPLAT_NONLAT);
    DADS1115_SetCompPol(COMPPOL_LOW);/**/
    ADS1115_SetCompMode(COMPMODE_TRAD);
    ADS1115_SetRate(RATE_475);

    // gpio_set_level(BL_GPIO, 0);
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    // 初始化蓝牙
    ble_init();
    delay_ms(500);
    xTaskCreate(get_val, "get_val", 8192, NULL, 10, pTask3);
    // notify_flag = 1;
    while (1)
    {
        if (send_count > 80)
        {
            notify_flag = 0;
            send_count = 0;
        }
        // if (gpio_get_level(TOUGH_sw1_GPIO)==0)
        // {
        //      gpio_set_level(TOUGH_sw_GPIO, 0);
        // }

        vTaskDelay(pdMS_TO_TICKS(10));
    }

    vTaskDelay(10);
}