# RTOS Task Output Format Documentation

## Program Overview
Program FreeRTOS dengan 2 Tasks yang berjalan concurrent pada STM32F103:
- **Task 1 (LED)**: Output LED dengan timestamp, state, counter, dan core info
- **Task 2 (DHT22)**: Simulasi pembacaan sensor DHT22

---

## Output Format Serial Monitor

### Startup Messages
```
================================================
  STM32F103 FreeRTOS - RTOS Task Basic         
  Task 1: LED Output                           
  Task 2: DHT22 Sensor                         
================================================

[INFO] System Clock  : 72 MHz
[INFO] FreeRTOS Heap : 10240 bytes
[INFO] Free Heap     : 9216 bytes

Membuat task FreeRTOS...

[OK] Task 'Task_LED' berhasil dibuat (Prio: 2)
[OK] Task 'Task_DHT22' berhasil dibuat (Prio: 1)

[INFO] Free Heap setelah pembuatan task: 8192 bytes

Memulai FreeRTOS Scheduler...
================================================
```

### Task LED Output
**Format**: `[LED]<timestamp_ms>,<state>,<counter>,<core>`

**Penjelasan:**
- `timestamp_ms`: Waktu dalam milidetik sejak program start
- `state`: 0 (LED OFF) atau 1 (LED ON)
- `counter`: Jumlah toggle cycle
- `core`: Selalu 0 (STM32F103 adalah single-core)

**Contoh Output:**
```
[LED]1000,1,1,0
[LED]2000,0,2,0
[LED]3000,1,3,0
[LED]4000,0,4,0
```

### Task DHT22 Output
**Format**: `[DHT22]<temperature>,<humidity>,<counter>`

**Penjelasan:**
- `temperature`: Nilai temperatur dalam °C (simulasi range 20-30°C)
- `humidity`: Nilai humidity dalam % (simulasi range 40-80%)
- `counter`: Jumlah pembacaan sensor

**Contoh Output:**
```
[DHT22]25.42,60.38,1
[DHT22]25.91,59.87,2
[DHT22]25.23,61.12,3
[DHT22]26.05,60.45,4
```

### Combined Output Sequence
```
[Task_LED] Task LED dimulai
[Task_DHT22] Task DHT22 dimulai
[LED]1000,1,1,0        <- Task LED: 1000ms, state=1, counter=1, core=0
[DHT22]25.42,60.38,1   <- Task DHT22: temp=25.42°C, humidity=60.38%, counter=1
[LED]2000,0,2,0        <- Task LED setiap 1000ms
[DHT22]25.91,59.87,2   <- Task DHT22 setiap 2000ms
[LED]3000,1,3,0
[DHT22]25.23,61.12,3
[LED]4000,0,4,0
```

---

## Task Configuration

### Task LED
```c
#define TASK_LED_NAME           "Task_LED"
#define TASK_LED_STACK_SIZE     256
#define TASK_LED_PRIORITY       2           // Priority lebih tinggi
#define TASK_LED_PERIOD_MS      1000        // Toggle setiap 1 detik
```

**Hardware:**
- LED Status: PB0 (active HIGH)
- Period: 1000ms
- Output setiap toggle

### Task DHT22
```c
#define TASK_DHT22_NAME         "Task_DHT22"
#define TASK_DHT22_STACK_SIZE   512         // Lebih besar untuk floating point
#define TASK_DHT22_PRIORITY     1           // Priority lebih rendah
#define TASK_DHT22_PERIOD_MS    2000        // Baca setiap 2 detik
```

**Hardware:**
- DHT22 Pin: PA1
- Period: 2000ms
- Output setiap pembacaan

---

## Task Scheduling

Due to prioritas yang berbeda:
- **Task LED** (Prio 2): Berjalan lebih sering
- **Task DHT22** (Prio 1): Berjalan ketika Task LED blocked
- FreeRTOS Scheduler: Mengelola context switching antar task

### Timeline Example (5 detik pertama):
```
Time  Event
0ms   Scheduler mulai, Task LED ready
0ms   Task LED toggle (state=1, counter=1)
1000ms Task LED toggle (state=0, counter=2)
2000ms Task LED toggle (state=1, counter=3)
       Task DHT22 baca sensor (counter=1)
3000ms Task LED toggle (state=0, counter=4)
4000ms Task LED toggle (state=1, counter=5)
5000ms Task LED toggle (state=0, counter=6)
       Task DHT22 baca sensor (counter=2)
```

---

## Memory Usage

### Heap Allocation
```
Total Heap Size:        10240 bytes
After Task Creation:    ~2000 bytes used
Available:              ~8000 bytes
```

### Stack Allocation
- Task LED: 256 words (1024 bytes)
- Task DHT22: 512 words (2048 bytes)
- Idle Task: configMINIMAL_STACK_SIZE
- Total: ~4KB

---

## Kompilasi Result

```
Platform: STM32F103C8T6 (Blue Pill)
Compiled: SUCCESS

Memory Report:
  RAM:   [======    ]  60.2% (used 12320 bytes from 20480 bytes)
  Flash: [===       ]  27.4% (used 17976 bytes from 65536 bytes)

Build Time: 6.47 seconds
```

---

## Hardware Connections

| Component | Pin | Mode | Purpose |
|-----------|-----|------|---------|
| LED (Status) | PB0 | Output (active HIGH) | LED indicator |
| DHT22 | PA1 | Input/Output | Temperature/Humidity sensor |
| Button | PA0 | Input (Pull-up) | User input (reserved) |
| USART1 TX | PA9 | AF Push-Pull | Serial output |
| USART1 RX | PA10 | AF Input | Serial input |

---

## Serial Monitor Settings

```
Baudrate:   115200 bps
Data Bits:  8
Stop Bits:  1
Parity:     None
Flow Control: None
```

## Requirements Check

✅ **Task 1 - LED Output:**
- ✓ Timestamp (ms)
- ✓ LED State (0, 1)
- ✓ Counter (cycle ke-)
- ✓ Core (0 - single core STM32)

✅ **Task 2 - DHT22 Sensor:**
- ✓ Sensor data (temperature, humidity)
- ✓ Counter (read count)

✅ **Output Display:**
- ✓ Serial Monitor (UART1 @ 115200 baud)
- ✓ Clean format for data parsing

---

## Usage Notes

1. **Data Parsing**: Setiap output dimulai dengan tag:
   - `[LED]` untuk Task LED
   - `[DHT22]` untuk Task DHT22

2. **CSV Format**: Output dapat langsung di-parse sebagai CSV dengan delimiter koma

3. **DHT22 Simulasi**: Saat ini menggunakan simulasi. Untuk implementasi real:
   - Implementasikan protokol DHT22 (1-Wire like)
   - Tambahkan timing sensitive bit reading
   - Verifikasi checksum

4. **Core Information**: Nilai core selalu 0 karena STM32F103 adalah single-core MCU

---

Generated: April 27, 2026
Target: STM32F103C8T6 (Blue Pill)
RTOS: FreeRTOS 10.x
