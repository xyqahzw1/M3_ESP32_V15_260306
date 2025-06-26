#include "mydelay.h"
// #include "freertos/FreeRTOS.h"
// #include "portmacro.h"


#include "freertos/task.h"

void delay_us(uint32_t us){
    esp_rom_delay_us(us);
}

void delay_ms(uint32_t ms) {
    vTaskDelay(ms / portTICK_PERIOD_MS); 
}