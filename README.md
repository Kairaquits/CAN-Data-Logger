
# ESP32 CAN Data Logger

## Quick Links

- [Overview](#overview)
- [Features](#features)
- [Hardware and Software Configuration](#hardware-and-software-configuration)
- [Driver Architecture](#driver-architecture)
- [Build and Run](#build-and-run)
- [Testing](#testing)
- [API Reference](#api-reference)
- [CSV Output Format](#csv-output-format)
- [Testing Status](#testing-status)

## Overview

A CAN data logger for the LPR Motorsports Formula Student team, developing in C (ESP-IDF). The non-blocking driver records CAN frames into CSV files on a FAT32-formatted SD card. FreeRTOS is used for task scheduling, queuing, and synchronization, along with a separate background task handling buffered file writing. 

Note: Current driver uses a mock CAN generator to demonstrate functionality. 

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
    A[CAN Receiver / Mock Generator] --> B["can_logger_log()"]
    B --> C[FreeRTOS Queue]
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

## Build and Run

### Windows

Open the ESP-IDF terminal in VS Code and build the project:

```bash
idf.py -D RUN_TESTS=OFF build
```

### Linux

Activate the ESP-IDF environment:

```bash
source ~/esp/esp-idf/export.sh
```

Build the project:

```bash
idf.py -D RUN_TESTS=OFF build
```

### Wokwi Simulation

After building the project, open the VS Code command palette
`Ctrl+Shift+P` > `Wokwi: Start Simulator`

The serial monitor (terminal) displays the logging output and CSV file contents.

## Testing

The test application (`tests/test_logger.c`) verifies filesystem
operations, CAN frame logging, error handling and queue overflow.

### Windows

Open the ESP-IDF terminal in VS Code and build the test application:

```bash
idf.py -D RUN_TESTS=ON build
```

### Linux

Activate the ESP-IDF environment:

```bash
source ~/esp/esp-idf/export.sh
```

Build the test application:

```bash
idf.py -D RUN_TESTS=ON build
```

### Running Tests

Start the Wokwi simulator after building the test application.
Test results and error messages are displayed in the serial monitor.

## API Reference

### CAN Logging Functions

| Function | Description | Return Value |
|---|---|---|
| `can_logger_init()` | Initializes the SD card, filesystem and FreeRTOS resources. | 0 on success, 1 on failure |
| `can_logger_start(logger, filename)` | Starts a logging session and creates or overwrites the specified CSV file. | 0 on success, 1 on failure |
| `can_logger_log(logger, frame)` | Attempts to enqueue a CAN frame without blocking. | 0 on success, 1 on failure |
| `can_logger_flush(logger)` | Processes pending frames and flushes buffered data without stopping logging. | void |
| `can_logger_stop(logger)` | Stops logging, processes remaining frames and closes the file. | void |
| `get_dropped_frames(logger)` | Returns the cumulative dropped-frame count. | uint32_t |
| `can_logger_ready(logger)` | Checks whether the driver has been initialized. | bool |

### Filesystem Functions

| Function | Description |
|---|---|
| `create_file(path)` | Creates a file if it does not already exist. |
| `read_file(path)` | Reads and prints the contents of a file. |
| `append_file(path, data)` | Appends data to a file or creates it if it does not exist. |
| `delete_file(path)` | Deletes the specified file. |
| `rename_file(old_path, new_path)` | Renames or moves a file. |
| `create_dir(path)` | Creates a directory. |
| `list_files(path)` | Lists the contents of a directory. |

- File and directory paths must include the SD card mount
point (`/sdcard`). 
- Do not modify, delete or rename a CSV file while CAN frames are being logged to it. Stop logging first.

## CSV Output Format

CAN frames are stored in CSV files using the following format:

```csv
timestamp_us,can_id,dlc,data
1000000,0x123,2,AA BB
1000000,0x18FF50E5,3,AA BB 00
```

CAN IDs and payload bytes are represented in hexadecimal format.
Payload bytes are separated by spaces.

## Testing Status

| Test | Environment | Status |
|---|---|---|
| SD card initialization and mounting | Wokwi | Passed |
| Filesystem operations | Wokwi | Passed |
| CAN frame logging | Wokwi | Passed |
| Start, stop and flush operations | Wokwi | Passed |
| Error handling | Wokwi | Passed |
| Queue overflow and dropped-frame tracking | Wokwi | Passed |
| Throughput (≥ 2000 frames/s) | Physical hardware | Pending |
| CAN frame submission latency | Physical hardware | Pending |
| Continuous logging (1 hour, zero dropped frames) | Physical hardware | Pending |

