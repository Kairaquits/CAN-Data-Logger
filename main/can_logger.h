#ifndef CAN_LOGGER_H
#define CAN_LOGGER_H

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>


// struct

typedef struct
{
    bool initialized;
    bool logging_active;
    FILE *file;
    _Atomic uint32_t dropped_frames; /* count dropped frame without mutex*/

} CanLogger;

typedef struct
{
    uint64_t timestamp;
    uint32_t can_id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
} CanFrame;


//logging functions

int can_logger_init(void);

int can_logger_start(CanLogger *logger, const char *filename);

int can_logger_log(CanLogger *logger, const CanFrame *frame);

void can_logger_stop(CanLogger *logger);

void can_logger_flush(CanLogger *logger);

uint32_t get_dropped_frames(CanLogger *logger);

bool can_logger_is_ready(CanLogger *logger);


// filesystem functions

void create_file(const char *path);

void read_file(const char *path);

void append_file(const char *path, const char *data);

void delete_file(const char *path);

void rename_file(const char *old_path, const char *new_path);

void create_dir(const char *path);

void list_files(const char *path);

extern CanLogger logger;

#endif

