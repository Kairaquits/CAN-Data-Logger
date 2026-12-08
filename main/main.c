#include "can_logger.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


void can_generator(void *arg) // mock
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
        int status = can_logger_log(&logger, &frame);

        if (status == 1)
        {
            printf("Frame not queued\n");
        }
        else
        {
            printf("Frame queued successfully\n");
        }

        vTaskDelay(pdMS_TO_TICKS(1000)); /* remove after testing */
    }
}

void app_main(void)
{
    if (can_logger_init() == 1)
    {
        printf("Initialization failed.");
        return;
    }

    if (can_logger_start(&logger, "/sdcard/log.csv") != 0)
    {
        printf("Failed to start logging.\n");
        return;
    }

    xTaskCreate(can_generator, "can_generator", 4096, NULL, 5, NULL); // to start mock receiver
}