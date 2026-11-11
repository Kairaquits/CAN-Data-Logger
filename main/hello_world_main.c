/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

/*

Task 1: get CAN frames
Task 2: write to SD
Scheduler : decide when task gets cpu time


*/
#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"

QueueHandle_t can_queue = NULL;

typedef struct {
    uint64_t timestamp;
    uint32_t can_id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
} CanFrame;


void can_generator(void *arg){
    
    CanFrame frame = {
    .timestamp = 1000000,
    .can_id = 0x123,
    .dlc = 2,
    .data = {0xAA, 0xBB},
    .extended = false
    };

    while(1)
    {
        printf("Mock CAN frame\n");
        xQueueSend(can_queue, &frame,0); /*frame into queue: handle, item, wait for free space*/
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}


void app_main(void)
{

    xTaskCreate(can_generator, "can_generator", 4096,NULL,5,NULL);
    can_queue = xQueueCreate(10, sizeof(CanFrame));
    

}
