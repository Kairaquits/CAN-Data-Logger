/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

/*

Task 1: get CAN frames
Task 2: write to SD
Scheduler : decide when task gets cpu time

CURRENT:
- stop logic /close csv
- file operations & multiple log files

*/

#include <stdio.h>
#include <stdbool.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include <esp_log.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "driver/spi_common.h" // for configuring SPI
#include "driver/sdspi_host.h" // driver interface for communcation w/sd card
#include "esp_vfs_fat.h"       // for functions that moun FAT filesystems
#include "sdmmc_cmd.h"         // sd-card info and commands

// definitions
#define PIN_NUM_MOSI 23
#define PIN_NUM_MISO 19
#define PIN_NUM_CLK 18
#define PIN_NUM_CS 5
#define PIN_NUM_CD 27

#define MOUNT_POINT "/sdcard"

QueueHandle_t can_queue = NULL;
TaskHandle_t logger_task_handle = NULL;
BaseType_t sendStatus;

typedef struct
{
    bool initialized;
    bool logging_active;
    FILE *file;
    uint32_t dropped_frames;
    
} CanLogger;

CanLogger logger = {
    .initialized = false,
    .logging_active = false,
    .file = NULL,
    .dropped_frames = 0
};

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

void read_file(const char *path)
{
    FILE *f = fopen(path, "r");

    if (f == NULL)
    {
        ESP_LOGE("FILE", "File failed to open for reading");
        return;
    }

    char fileContent[100];

    while (fgets(fileContent, sizeof(fileContent), f) != NULL)
    {
        printf("%s", fileContent);
    }

    fclose(f);
}

void append_file(const char *path, const char *data)
{
    FILE *f = fopen(path, "a");

    if (f == NULL)
    {
        ESP_LOGE("FILE", "File failed to open for reading");
        return;
    }

    fprintf(f, "%s", data);

    fclose(f);
}

void delete_file(const char *path)
{

    if (unlink(path) != 0)
    {
        ESP_LOGE("FILE", "Failed to delete file");
        return;
    }

    printf("File deleted successfully!\n");
}

void rename_file(const char *old_path, const char *new_path)
{

    if (rename(old_path, new_path) != 0)
    {
        ESP_LOGE("FILE", "Failed to rename file");
        return;
    }

    printf("File renamed to %s\n", new_path);
}

void create_dir(const char *path)
{
    if (mkdir(path, 0777) != 0)
    {
        ESP_LOGE("DIR", "Failed to create directory");
        return;
    }

    printf("Directory created successfully\n");
}

void list_files(const char *path)
{
    DIR *dir = opendir(path);
    struct dirent *entry;

    if (dir == NULL)
    {
        ESP_LOGE("DIR", "Failed to open directory");
        return;
    }

    while ((entry = readdir(dir)) != NULL)
    {
        printf("%s\n", entry->d_name);
    }
    closedir(dir);
}

void can_logger(void *arg)
{
    CanFrame received_frame;

    while (1)
    {

        if (xQueueReceive(can_queue, &received_frame, pdMS_TO_TICKS(10)) == pdPASS)
        {

            fprintf(logger.file, "%" PRIu64 ",0x%" PRIX32 ",%u,",
                    received_frame.timestamp,
                    received_frame.can_id,
                    (unsigned int)received_frame.dlc);

            for (int i = 0; i < received_frame.dlc; i++)
            {

                fprintf(logger.file, "%02X", received_frame.data[i]);

                if (i < received_frame.dlc - 1)
                {
                    fprintf(logger.file, " ");
                }
            }
            fprintf(logger.file, "\n");
            fflush(logger.file);
            printf("CAN frame logged on SD successfully\n");

        }

        if(ulTaskNotifyTake(pdTRUE,0)>0)
        {

            


        }

    }
}


int can_logger_start(CanLogger *logger, const char *filename)
{
    if (!logger->initialized)
    {
        ESP_LOGE("LOGGER", "Logger not initialized");
        return 1;
    }

    if (logger->file != NULL)
    {
        ESP_LOGE("LOGGER", "Logging session already active");
        return 1;
    }

    logger->file = fopen(filename, "w");

    if (logger->file == NULL)
    {
        ESP_LOGE("LOGGER", "Failed to open log file");
        return 1;
    }

    fprintf(logger->file, "timestamp_us,can_id,dlc,data\n");
    logger->logging_active = true;

    return 0;
}


int can_logger_log(CanLogger *logger, const CanFrame *frame)
{
    if (!logger->initialized || !logger->logging_active || logger->file == NULL || frame->dlc > 8)
    {
        printf("Can't log with improper initialization or structure.");
        return 1;
    }

    if (xQueueSend(can_queue, frame, 0) != pdPASS)
    {
        logger->dropped_frames++;
        return 1;
    }

    return 0;


}

void can_logger_stop(CanLogger *logger)
{
    if (logger->logging_active)
    {
        logger-> logging_active = false;
        xTaskNotifyGive(logger_task_handle);
        
    }
}




void app_main(void)
{
    esp_err_t ret;

    // configurations
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();

    spi_bus_config_t bus_cfg = {
        .miso_io_num = PIN_NUM_MISO,
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1, // quad spi out of use.
        .quadhd_io_num = -1};

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 3,
        .allocation_unit_size = 16 * 1024};

    // initialization
    ret = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK)
    {
        ESP_LOGE("SD_CARD", "Failed to initalize SPI bus");
        return;
    }

    sdmmc_card_t *card;

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_NUM_CS;
    slot_config.host_id = host.slot;

    // mount
    ESP_LOGI("SD_CARD", "Mounting filesystem");
    ret = esp_vfs_fat_sdspi_mount(MOUNT_POINT, &host, &slot_config, &mount_config, &card);

    if (ret != ESP_OK)
    {
        if (ret == ESP_FAIL)
        {
            ESP_LOGE("SD_CARD", "Failed to mount filesystem");
        }
        else
        {
            ESP_LOGE("SD_CARD", "Failed to initialize the card");
        }
        return;
    }

    ESP_LOGI("SD_CARD", "Filesystem mounted");


    /*
    create_dir(MOUNT_POINT "/logs");
    append_file(MOUNT_POINT "/logs/test.csv", "Hello\n");
    append_file(MOUNT_POINT "/logs/test.csv", "Testing SD card\n");
    read_file(MOUNT_POINT "/logs/test.csv");
    list_files(MOUNT_POINT "/logs");
    rename_file(MOUNT_POINT "/logs/test.csv", MOUNT_POINT "/logs/new.csv");
    list_files(MOUNT_POINT "/logs");
    delete_file(MOUNT_POINT "/logs/new.csv");
    list_files(MOUNT_POINT "/logs");
    */

    // CAN tasks
    can_queue = xQueueCreate(10, sizeof(CanFrame));
    if (can_queue == NULL)
    {
        ESP_LOGE("LOGGER", "Failed to create queue");
        return;
    }
    
    logger.initialized = true;
    // xTaskCreate(can_generator, "can_generator", 4096, NULL, 5, NULL);
    // xTaskCreate(can_logger, "can_logger", 4096, NULL, 6, NULL);
}
