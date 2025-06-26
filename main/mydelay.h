#ifndef __MY_DELAY
#define __MY_DELAY
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void delay_us(uint32_t us);
void delay_ms(uint32_t ms);
#endif