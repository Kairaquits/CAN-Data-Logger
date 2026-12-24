/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "can_logger.h"
#include <stdio.h>
#include <stdbool.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include <esp_log.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <stdatomic.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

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

// signals
#define LOGGER_STOP 'S'  // finish write & close
#define LOGGER_FLUSH 'F' // flush data, keep file open

QueueHandle_t can_queue = NULL;
TaskHandle_t logger_task_handle = NULL;

/* synchronization clock to prevent race conditions, only one task holds lock at a time (mutex)*/
SemaphoreHandle_t logger_lock = NULL; 
SemaphoreHandle_t operation_done_signal = NULL;

CanLogger logger = {
    .initialized = false,
    .logging_active = false,
    .file = NULL,
    .dropped_frames = 0};

int can_logger_log(CanLogger *logger, const CanFrame *frame);

void create_file(const char *path) // suggested in deliverables list, can be removed
{
    FILE *f = fopen(path, "a");

    if (f == NULL)
    {
        ESP_LOGE("FILE", "Failed to create file.");
        return;
    }

    if (fclose(f) != 0)
    {
        ESP_LOGE("FILE", "Failed to close file.");
        return;
    }

    printf("File %s is ready.\n", path);
}

void read_file(const char *path)
{
    FILE *f = fopen(path, "r");

    if (f == NULL)
    {
        ESP_LOGE("FILE", "File failed to open for reading.");
        return;
    }

    char fileContent[100];

    while (fgets(fileContent, sizeof(fileContent), f) != NULL)
    {
        printf("%s", fileContent);
    }

    if (ferror(f))
    {
        ESP_LOGE("FILE", "Failed while reading file.");
    }

    if (fclose(f) != 0)
    {
        ESP_LOGE("FILE", "Failed to close file after reading.");
    }
}

void append_file(const char *path, const char *data)
{
    FILE *f = fopen(path, "a");

    if (f == NULL)
    {
        ESP_LOGE("FILE", "File failed to open for reading.");
        return;
    }

    if (fprintf(f, "%s", data) < 0)
    {
        ESP_LOGE("FILE", "Failed to append to file.");
    }

    if (ferror(f))
    {
        ESP_LOGE("FILE", "File stream error while appending.");
    }

    if (fclose(f) != 0)
    {
        ESP_LOGE("FILE", "Failed to close file after appending.");
    }
}

void delete_file(const char *path)
{

    if (unlink(path) != 0)
    {
        ESP_LOGE("FILE", "Failed to delete file.");
        return;
    }

    printf("File deleted successfully!\n");
}

void rename_file(const char *old_path, const char *new_path)
{

    if (rename(old_path, new_path) != 0)
    {
        ESP_LOGE("FILE", "Failed to rename file.");
        return;
    }

    printf("File renamed to %s.\n", new_path);
}

void create_dir(const char *path)
{
    if (mkdir(path, 0777) != 0)
    {
        ESP_LOGE("DIR", "Failed to create directory.");
        return;
    }

    printf("Directory created successfully!\n");
}

void list_files(const char *path)
{
    DIR *dir = opendir(path);
    struct dirent *entry;

    if (dir == NULL)
    {
        ESP_LOGE("DIR", "Failed to open directory.");
        return;
    }

    while (true)
    {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL)
        {
            if (errno != 0)
            {
                ESP_LOGE("DIR", "Failed to read directory.");
            }
            break;
        }

        printf("%s\n", entry->d_name);
    }

    if (closedir(dir) != 0)
    {
        ESP_LOGE("DIR", "Failed to close directory.");
    }
}

static bool write_frame(FILE *file, const CanFrame *frame)
{
    if (file == NULL || frame == NULL ||
        fprintf(file, "%" PRIu64 ",0x%" PRIX32 ",%u,",
                frame->timestamp,
                frame->can_id,
                (unsigned int)frame->dlc) < 0)
    {
        return false;
    }

    for (int i = 0; i < frame->dlc; i++)
    {
        if (fprintf(file, "%02X", frame->data[i]) < 0)
        {
            return false;
        }

        if (i < frame->dlc - 1)
        {
            if (fprintf(file, " ") < 0)
            {
                return false;
            }
        }
    }

    if (fprintf(file, "\n") < 0)
    {
        return false;
    }

    return ferror(file) == 0;
}

void can_logger(void *arg)
{
    CanFrame received_frame;

    while (1)
    {

        if (xQueueReceive(can_queue, &received_frame, pdMS_TO_TICKS(10)) == pdPASS)
        {
            if (!write_frame(logger.file, &received_frame))
            {
                ESP_LOGE("LOGGER", "Failed to write CAN frame: %s.", strerror(errno));
            }
        }

        uint32_t command;

        if (xTaskNotifyWait(0, UINT32_MAX, &command, 0) == pdTRUE)
        {
            UBaseType_t pending_frames = uxQueueMessagesWaiting(can_queue);
            for (UBaseType_t i = 0; i < pending_frames; i++)
            {
                if (xQueueReceive(can_queue, &received_frame, 0) == pdPASS)
                {
                    if (!write_frame(logger.file, &received_frame))
                    {
                        ESP_LOGE("LOGGER", "Failed to write queued CAN frame to SD card.");
                    }
                }
            }

            if (logger.file != NULL)
            {
                if (fflush(logger.file) != 0)
                {
                    ESP_LOGE("LOGGER", "Failed to flush log file.");
                }

                if (fsync(fileno(logger.file)) != 0)
                {
                    ESP_LOGE("LOGGER", "Failed to synchronize log file.");
                }

                if (ferror(logger.file))
                {
                    ESP_LOGE("LOGGER", "Log file stream error during flush.");
                }

                if (command == LOGGER_STOP)
                {
                    if (fclose(logger.file) != 0)
                    {
                        ESP_LOGE("LOGGER", "Failed to close log file.");
                    }

                    xSemaphoreTake(logger_lock, portMAX_DELAY);
                    logger.file = NULL;
                    xSemaphoreGive(logger_lock);
                }
            }
            else
            {
                ESP_LOGE("LOGGER", "Received file operation command without an open log file.");
            }

            if (xSemaphoreGive(operation_done_signal) != pdTRUE)
            {
                ESP_LOGE("LOGGER", "Failed to signal file operation completion.");
            }
        }
    }
}

int can_logger_start(CanLogger *logger, const char *filename)
{
    if (!logger->initialized)
    {
        ESP_LOGE("LOGGER", "Logger not initialized.");
        return 1;
    }

    if (logger->file != NULL)
    {
        ESP_LOGE("LOGGER", "Logging session already active.");
        return 1;
    }

    logger->file = fopen(filename, "w");

    if (logger->file == NULL)
    {
        ESP_LOGE("LOGGER", "Failed to open log file.");
        return 1;
    }

    if (setvbuf(logger->file, NULL, _IOFBF, 8192) != 0)
    { /* accumulate frames into buffer for batch-writing, 8KB buffer size*/
        ESP_LOGE("BUFFER", "Buffer configuration unsuccessful.");
        if (fclose(logger->file) != 0)
        {
            ESP_LOGE("LOGGER", "Failed to close log file after buffer setup failure.");
        }
        logger->file = NULL;
        return 1;
    }

    int header_result = fprintf(logger->file, "timestamp_us,can_id,dlc,data\n");
    if (header_result < 0 || ferror(logger->file))
    {
        ESP_LOGE("LOGGER", "Failed to write CSV header.");
        if (fclose(logger->file) != 0)
        {
            ESP_LOGE("LOGGER", "Failed to close log file after header write failure.");
        }
        logger->file = NULL;
        return 1;
    }

    xSemaphoreTake(logger_lock, portMAX_DELAY);
    logger->logging_active = true;
    xSemaphoreGive(logger_lock);

    return 0;
}

int can_logger_log(CanLogger *logger, const CanFrame *frame)
{
    if (!logger->initialized || frame == NULL || frame->dlc > 8)
    {
        return 1;
    }

    if (xSemaphoreTake(logger_lock, 0) == pdFALSE)
    {
        logger->dropped_frames++;
        return 1;
    }

    if (logger->logging_active == false)
    {
        xSemaphoreGive(logger_lock);
        return 1;
    }

    if (xQueueSend(can_queue, frame, 0) != pdPASS)
    {
        logger->dropped_frames++;
        xSemaphoreGive(logger_lock); /* can't be queued */
        return 1;
    }

    xSemaphoreGive(logger_lock); /* successfully queued */
    return 0;
}

uint32_t get_dropped_frames(CanLogger *logger)
{
    return logger->dropped_frames;
}

bool can_logger_ready(CanLogger *logger)
{
    return logger->initialized;
}

void can_logger_stop(CanLogger *logger)
{
    if (!logger->initialized)
    {
        return;
    }

    xSemaphoreTake(logger_lock, portMAX_DELAY);

    if (!logger->logging_active)
    {
        xSemaphoreGive(logger_lock);
        return;
    }

    logger->logging_active = false;

    xSemaphoreGive(logger_lock);
    xTaskNotify(logger_task_handle, LOGGER_STOP, eSetValueWithOverwrite);
    xSemaphoreTake(operation_done_signal, portMAX_DELAY);
}

void can_logger_flush(CanLogger *logger)
{
    if (!logger->initialized)
    {
        return;
    }

    xSemaphoreTake(logger_lock, portMAX_DELAY);

    if (!logger->logging_active)
    {
        xSemaphoreGive(logger_lock);
        return;
    }

    xSemaphoreGive(logger_lock);
    xTaskNotify(logger_task_handle, LOGGER_FLUSH, eSetValueWithOverwrite);
    xSemaphoreTake(operation_done_signal, portMAX_DELAY);
}

int can_logger_init(void)
{
    esp_err_t ret;
    bool bus_initialized = false;
    bool filesystem_mounted = false;
    sdmmc_card_t *card = NULL;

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
        ESP_LOGE("SD_CARD", "Failed to initialize SPI bus.");
        goto cleanup;
    }
    bus_initialized = true;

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
            ESP_LOGE("SD_CARD", "Failed to mount filesystem.");
        }
        else
        {
            ESP_LOGE("SD_CARD", "Failed to initialize the card.");
        }
        goto cleanup;
    }
    filesystem_mounted = true;

    ESP_LOGI("SD_CARD", "Filesystem mounted");

    // CAN tasks
    can_queue = xQueueCreate(600, sizeof(CanFrame));
    if (can_queue == NULL)
    {
        ESP_LOGE("LOGGER", "Failed to create queue.");
        goto cleanup;
    }

    logger_lock = xSemaphoreCreateMutex();
    if (logger_lock == NULL)
    {
        ESP_LOGE("MUTEX", "Failed to create lock.");
        goto cleanup;
    }

    operation_done_signal = xSemaphoreCreateBinary();

    if (operation_done_signal == NULL)
    {
        ESP_LOGE("LOGGER", "Failed to create stop signal.");
        goto cleanup;
    }

    logger_task_handle = NULL;
    if (xTaskCreate(can_logger, "can_logger", 4096, NULL, 6, &logger_task_handle) != pdPASS)
    {
        ESP_LOGE("LOGGER", "Failed to create task.");
        logger_task_handle = NULL;
        goto cleanup;
    }

    logger.initialized = true;

    return 0;
    // xTaskCreate(can_generator, "can_generator", 4096, NULL, 5, NULL);

cleanup:
    if (logger_task_handle != NULL)
    {
        vTaskDelete(logger_task_handle);
        logger_task_handle = NULL;
    }
    if (operation_done_signal != NULL)
    {
        vSemaphoreDelete(operation_done_signal);
        operation_done_signal = NULL;
    }
    if (logger_lock != NULL)
    {
        vSemaphoreDelete(logger_lock);
        logger_lock = NULL;
    }
    if (can_queue != NULL)
    {
        vQueueDelete(can_queue);
        can_queue = NULL;
    }
    if (filesystem_mounted)
    {
        ret = esp_vfs_fat_sdcard_unmount(MOUNT_POINT, card);
        if (ret != ESP_OK)
        {
            ESP_LOGE("SD_CARD", "Failed to unmount filesystem during cleanup.");
        }
    }
    if (bus_initialized)
    {
        ret = spi_bus_free(host.slot);
        if (ret != ESP_OK)
        {
            ESP_LOGE("SD_CARD", "Failed to free SPI bus during cleanup.");
        }
    }
    return 1;
}
