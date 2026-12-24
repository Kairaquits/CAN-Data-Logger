#include "can_logger.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void can_generator(void *arg) // mock generator
{
    CanFrame frame = {
        .timestamp = 1000000,
        .can_id = 0x123,
        .dlc = 2,
        .data = {0xAA, 0xBB},
        .extended = false};

    for (int i = 0; i < 10; i++)
    {
        int status = can_logger_log(&logger, &frame);

        if (status == 1)
        {
            printf("Frame not queued.\n");
        }

        // Flush during active logging
        if (i == 4)
        {
            can_logger_flush(&logger);
        }

        vTaskDelay(pdMS_TO_TICKS(1000)); // delay for testing
    }

    // Stop logging and display CSV content
    can_logger_stop(&logger);
    read_file("/sdcard/log.csv");

    vTaskDelete(NULL); // terminate mock generator task
}

void app_main(void)
{
    if (can_logger_init() == 1)
    {
        printf("Initialization failed.\n");
        return;
    }

    if (can_logger_start(&logger, "/sdcard/log.csv") != 0)
    {
        printf("Failed to start logging.\n");
        return;
    }

    if (xTaskCreate(can_generator, "can_generator", 4096, NULL, 5, NULL) != pdPASS)
    {
        printf("Failed to create mock CAN generator task.\n");
        can_logger_stop(&logger);
    }
}