
## Testing the C Prototype on Linux and Windows

A separate C prototype was developed to test CSV logging without requiring an ESP32 or SD card.

### 1. Install GCC

**Linux (Ubuntu/Debian):**

```bash
sudo apt update
sudo apt install build-essential
```

**Windows:**

Install GCC using [MSYS2](https://www.msys2.org/).

Open the MSYS2 UCRT64 terminal and run:

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc
```

Verify the installation on either operating system:

```bash
gcc --version
```

### 2. Navigate to the Prototype Directory

Open a terminal and navigate to the folder containing the C prototype.

```bash
cd path/to/prototype
```

The prototype contains:

```text
main.c
can_logger.c
can_logger.h
```

### 3. Compile

**Linux:**

```bash
gcc -std=c11 -Wall -Wextra main.c can_logger.c -o logger
```

**Windows (MSYS2 UCRT64):**

```bash
gcc -std=c11 -Wall -Wextra main.c can_logger.c -o logger.exe
```

### 4. Run

**Linux:**

```bash
./logger
```

**Windows (MSYS2 UCRT64):**

```bash
./logger.exe
```

The program generates test CAN frames and writes them into a CSV file.

### 5. Check the Output

If the program writes to `log.csv`:

**Linux:**

```bash
cat log.csv
```

**Windows (MSYS2 UCRT64):**

```bash
cat log.csv
```

Alternatively, on Windows PowerShell:

```powershell
Get-Content log.csv
```

Expected example:

```csv
timestamp_us,can_id,dlc,data
1000000,0x123,4,AA BB CC DD
1000500,0x456,2,11 22
1001000,0x18FF50E5,3,33 44 55
```

**Note:** The output filename depends on the filename specified in the prototype's `main.c`.

This test verifies CSV formatting and basic file operations on Linux and Windows. It does not test FreeRTOS, SPI, or SD card performance.
