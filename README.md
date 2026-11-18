
# ESP32 CAN Data Logger

A CAN bus data logging project developed in **C using ESP-IDF and FreeRTOS**.

**Status:** Work in progress.

## Project Overview

The ESP32 implementation uses two FreeRTOS tasks:

1. **CAN Generator:** Generates mock CAN frames and sends them to a queue.
2. **CAN Logger:** Receives frames from the queue and writes them to an SD card.

### Data Flow

```text
Mock CAN Generator
        |
        v
  FreeRTOS Queue
        |
        v
  CAN Logger Task
        |
        v
   CSV File (SD Card)
```

## Current Features

- CAN frame structure containing timestamp, CAN ID, DLC, data bytes, and extended-frame flag.
- Mock CAN frame generation.
- FreeRTOS tasks and non-blocking queue submission.
- SPI initialization and FAT filesystem mounting at `/sdcard`.
- Basic CSV logging implementation.

### CAN Frame Structure

```c
typedef struct {
    uint64_t timestamp;
    uint32_t can_id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
} CanFrame;
```

## Testing the C Prototype (Linux & Windows)


### Requirements

### Linux / Windows (C Prototype)
- GCC compiler (C11 or later)
- Linux (Ubuntu/Debian) or Windows (MSYS2)
- Terminal or command-line interface

### ESP32 Implementation
- ESP32 development board or Wokwi simulator
- ESP-IDF (v6.1)
- FreeRTOS (included with ESP-IDF)
- VS Code with ESP-IDF extension
- Wokwi extension (for simulation)
- SD card and SPI-compatible SD card module (for physical testing)
