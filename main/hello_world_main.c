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

QueueHandle_t can_queue = NULL;
BaseType_t sendStatus;

typedef struct
{
    uint64_t timestamp;
    uint32_t can_id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
} CanFrame;

void can_generator(void *arg)
{

    CanFrame frame = {
        .timestamp = 1000000,
        .can_id = 0x123,
        .dlc = 2,
        .data = {0xAA, 0xBB},
        .extended = false};

    while (1)
    {
        printf("Mock CAN frame\n");
        sendStatus = xQueueSend(can_queue, &frame, 0); /*frame into queue: handle, item, wait for free space*/
        if (sendStatus == errQUEUE_FULL)
        {
            printf("Queue was full\n");
            return;
        }
        else
        {
            printf("Frame queued successfully\n");
        }

        vTaskDelay(pdMS_TO_TICKS(1000)); /* remove after testing */
    }
}

void can_logger(void *arg)
{
    CanFrame received_frame;

    while (1)
    {
        xQueueReceive(can_queue, &received_frame, portMAX_DELAY);
        printf("Received CAN ID: 0x%X\n", (unsigned int)received_frame.can_id);
    }
}

void app_main(void)
{
    can_queue = xQueueCreate(10, sizeof(CanFrame));
    xTaskCreate(can_generator, "can_generator", 4096, NULL, 5, NULL);
    xTaskCreate(can_logger, "can_logger", 4096, NULL, 6, NULL);
}
