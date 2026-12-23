
# ESP32 CAN Data Logger

## Overview

A non-blocking vehicle CAN data logging driver developed for the LPR Motorsports Formula Student team. The driver is implemented in C (ESP-IDF), and records CAN frames into CSV files on a FAT32-formatted SD card. FreeRTOS is used for task scheduling, queuing, and synchronization, along with a separate background task handling buffered file writing. 

## Features

- SD card initialization and FAT filesystem mounting.
- Directory creation and file listing.
- File creation, reading, appending, deletion and renaming.
- Support for standard (11-bit) and extended (29-bit) CAN IDs.
- CSV logging with timestamps, CAN IDs, DLC and payload data.
- Non-blocking CAN frame submission.
- Buffered SD card writes.
- Start, stop and flush operations.
- Mutex-based synchronization and atomic dropped-frame counting.

## Requirements & configuration

The example application uses a mock CAN frame generator and
can be tested using the Wokwi simulator without physical hardware.

### Software
- ESP-IDF v6.1
- Visual Studio Code with the ESP-IDF extension
- Optional: Wokwi simulator with ESP32 development board and microSD card module
  
### Hardware
- ESP32 development board
- SPI-compatible microSD card module
- FAT32-formatted microSD card

## Hardware Configuration

| SD Card Module | ESP32 |
|----------------|-------|
| MOSI (DI)      | GPIO 23 |
| MISO (DO)      | GPIO 19 |
| SCK (CLK)      | GPIO 18 |
| CS             | GPIO 5  |
| GND            | GND     |
| VCC            | 3.3V*   |

- The GPIO pin assignments can be modified in the definitions
at the beginning of `can_logger.c`.

- The SD card is mounted at `/sdcard`.

## Driver Architecture

CAN frame reception and SD card writing are separated using FreeRTOS tasks and queuing. 

### Data Flow

```mermaid
flowchart TD
    A[CAN Receiver / Mock Generator] --> B[can_logger_log]
    B --> C[FreeRTOS Queue - 600 frames]
    C --> D[Background Logging Task]
    D --> E[Buffered CSV Writing]
    E --> F[SD Card]
```

### Data Structures

#### CAN Frame Structure

The `CanFrame` structure represents an individual CAN frame.

```c
typedef struct
{
    uint64_t timestamp;
    uint32_t can_id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
} CanFrame;
```

The timestamp is expressed in microseconds, and the `extended`
flag distinguishes standard (11-bit) and extended (29-bit) CAN IDs.

#### CAN Logger Structure

The `CanLogger` structure maintains the logging state. 
A single global `logger` instance is defined in `can_logger.c`

```c
typedef struct
{
    bool initialized;
    bool logging_active;
    FILE *file;
    _Atomic uint32_t dropped_frames;
} CanLogger;
```

### Queue and Background Task
- Incoming CAN frames are added to a FreeRTOS queue using `can_logger_log()` (current queue capacity: 600 frames).
- A separate background task retrieves frames from the queue and performs buffered CSV file writes.
- If the queue is full or the mutex is unavailable, the frame is dropped and the dropped-frame counter is incremented.

### Task Synchronization
- A mutex lock prevents tasks from accessing and modifying the logging state simultaneously, preventing race conditions.
- An atomic variable is used to count dropped frames without aquiring mutex. 
- To communicate stop/flush commands: task notifications and binary semaphore signals are sent to and from the background task, respectively.



