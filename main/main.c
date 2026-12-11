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

    for (int i = 0; i < 10; i++)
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

        // FLUSH TEST
        if (i == 4)
        {
            can_logger_flush(&logger);
            printf("Flushed after 5 frames\n");
            read_file("/sdcard/log.csv");
        }

        vTaskDelay(pdMS_TO_TICKS(1000)); /* remove after testing */
    }

    // testing stop & csv content
    can_logger_stop(&logger);
    read_file("/sdcard/log.csv");

    /*
    if (can_logger_start(&logger, "/sdcard/log2.csv") == 0)
    {
        can_logger_log(&logger, &frame);
        can_logger_stop(&logger);
        read_file("/sdcard/log2.csv");
    }
    */

    // Test logging after stopping
    printf("Inactive logging status: %d\n", can_logger_log(&logger, &frame));

    // Test invalid file path
    printf("Invalid path status: %d\n", can_logger_start(&logger, "/sdcard/nonexistent/log.csv"));

    // Test restart
    if (can_logger_start(&logger, "/sdcard/log2.csv") == 0)
    {
        // Std CAN ID
        can_logger_log(&logger, &frame);

        // Extnd CAN ID
        frame.can_id = 0x18FF50E5;
        frame.extended = true;
        can_logger_log(&logger, &frame);

        // DLC values
        for (int i = 0; i <= 8; i++)
        {
            frame.dlc = i;
            can_logger_log(&logger, &frame);
        }

        // Invalid DLC
        frame.dlc = 9;
        printf("Invalid DLC status: %d\n", can_logger_log(&logger, &frame));
        can_logger_flush(&logger);
        read_file("/sdcard/log2.csv");
        can_logger_stop(&logger);

        /* Test queue overflow
        frame.dlc = 8;

        for (int i = 0; i < 2000; i++) // set to 2000 for testing, will increase for physical
        {
            can_logger_log(&logger, &frame);
        }

        can_logger_stop(&logger);

        printf("Dropped frames: %lu\n", (unsigned long)get_dropped_frames(&logger));
        */
    }

    vTaskDelete(NULL); // terminate mock generator task
}

void app_main(void)
{
    if (can_logger_init() == 1)
    {
        printf("Initialization failed.");
        return;
    }

    // testing file operations

    /*
    create_dir("/sdcard/test");
    create_file("/sdcard/test/example.txt");
    append_file("/sdcard/test/example.txt", "Hello World\n");
    read_file("/sdcard/test/example.txt");

    list_files("/sdcard/test");

    rename_file("/sdcard/test/example.txt", "/sdcard/test/new.txt");
    list_files("/sdcard/test");

    delete_file("/sdcard/test/new.txt");
    list_files("/sdcard/test");
    */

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