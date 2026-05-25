# Format Migration Guide - Old vs New

## Side-by-Side Comparison

### OLD FORMAT (❌ Not Supported Anymore)

```
[DATA]TASK,Task_LED1,2,200,50,10000
[DATA]TASK,Task_LED2,1,195,125,10000
[DATA]TASK,Task_Monitor,3,350,0,10000
[DATA]HEAP,5500,5400,10000
[DATA]SYSTEM,5,5,10000
```

**Field Breakdown:**
```
[DATA]TASK
    │       │      │    │      │    │
    │       │      │    │      │    └─→ Tick (milliseconds)
    │       │      │    │      └──────→ Toggle Count
    │       │      │    └─────────────→ Stack Free (bytes)
    │       │      └─────────────────→ Priority
    │       └──────────────────────────→ Task Name
    └─────────────────────────────────→ Message Type (TASK/HEAP/SYSTEM)
```

**Issues with Old Format:**
- ❌ 3 different message types to parse
- ❌ Stack/Heap metrics not relevant to simple LED control
- ❌ Multiple tasks means complex filtering
- ❌ Inefficient serial bandwidth usage
- ❌ Hard to visualize actual sensor data

---

### NEW FORMAT (✅ Optimized)

```
[LED]1000,1,1,0
[LED]2000,0,2,0
[DHT22]25.50,60.30,1
[DHT22]26.15,59.80,2
```

**Message Type 1: LED Task**
```
[LED]<timestamp>,<state>,<counter>,<core>
     │    │      │  │     │  │       │  │
     │    │      │  │     │  │       │  └─→ Core (always 0 for STM32F103)
     │    │      │  │     │  │       └────→ Separator
     │    │      │  │     │  └────────────→ LED Toggle Counter
     │    │      │  │     └───────────────→ Separator
     │    │      │  └─────────────────────→ LED State (0=OFF, 1=ON)
     │    │      └───────────────────────→ Separator
     │    └───────────────────────────────→ Timestamp in milliseconds
     └──────────────────────────────────→ Task Type Identifier
```

**Message Type 2: DHT22 Sensor**
```
[DHT22]<temperature>,<humidity>,<counter>
       │    │       │  │       │  │
       │    │       │  │       │  └─→ Read Counter
       │    │       │  │       └────→ Separator
       │    │       │  └────────────→ Humidity in %
       │    │       └───────────────→ Separator
       │    └────────────────────────→ Temperature in °C (float)
       └──────────────────────────────→ Task Type Identifier
```

**Advantages of New Format:**
- ✅ Only 2 message types (focused)
- ✅ Direct sensor readings (temperature, humidity)
- ✅ Clear state indication (LED on/off)
- ✅ Minimal serial traffic (smaller payloads)
- ✅ Easy to visualize (direct metrics)
- ✅ Extensible (add more sensor types later)

---

## 📊 Real Data Examples

### Scenario: LED Toggling Every 1 Second

**OLD:**
```
[DATA]TASK,Task_LED1,2,200,1,1000
[DATA]TASK,Task_LED2,1,195,2,1000
[DATA]TASK,Task_Monitor,3,350,0,1000
[DATA]HEAP,5500,5400,1000
[DATA]SYSTEM,3,1,1000
5 messages per cycle (5000ms of data per second!)
```

**NEW:**
```
[LED]1000,1,1,0
[LED]2000,0,2,0
2 messages per 2 seconds (1000ms of data per second)
Bandwidth: -60% ✅
```

---

## 🔄 Data Structure Migration

### OLD Parser (Python)
```python
self.task_data = defaultdict(lambda: {
    'priority': [],
    'stack_free': [],
    'toggle_count': [],
    'ticks': []
})
self.heap_data = {
    'free_bytes': [],
    'min_free': [],
    'ticks': []
}
self.system_data = {
    'task_count': [],
    'uptime_sec': [],
    'ticks': []
}
```

### NEW Parser (Python)
```python
self.led_data = {
    'timestamps': [],      # Waktu dalam ms
    'states': [],          # 0 atau 1
    'counters': [],        # Toggle count
    'cores': []            # Core number
}
self.dht22_data = {
    'timestamps': [],      # Time point
    'temperatures': [],    # Suhu dalam °C
    'humidities': [],      # Humidity dalam %
    'counters': []         # Read count
}
```

**Changes:**
- ✅ Simplified structure (2 vs 3 types)
- ✅ Meaningful field names (temp, humidity vs free_bytes)
- ✅ Direct sensor values (not system metrics)

---

## 🔌 C Code Changes

### OLD Task (Example: Task_LED1)
```c
void vTaskLED1(void *pvParameters) {
    for(;;) {
        // Toggle LED1 on PB0
        // Print: [DATA]TASK,Task_LED1,2,<stack>,<toggle>,<tick>
        // Complex monitoring code
        vTaskDelay(500 / portTICK_PERIOD_MS);
    }
}
```

### NEW Task (Task_LED)
```c
void vTaskLED(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    
    for(;;) {
        // Toggle LED on PB0
        ucLEDState = !ucLEDState;
        
        // Timestamp in milliseconds
        uint32_t ulTimestamp_ms = xTaskGetTickCount();
        
        // Output: [LED]<timestamp>,<state>,<counter>,<core>
        printf("[LED]%lu,%d,%lu,0\r\n", 
               ulTimestamp_ms, ucLEDState, ++ulLEDToggleCount);
        
        // Delay exactly 1 second
        vTaskDelayUntil(&xLastWakeTime, 
                        1000 / portTICK_PERIOD_MS);
    }
}
```

**Improvements:**
- ✅ Cleaner code (single task vs 3 tasks)
- ✅ Direct sensor output (not system stats)
- ✅ Better periodicity control (vTaskDelayUntil)
- ✅ Simpler to understand

---

## 📈 Debug Tool Visualization

### OLD Format Visualizations ❌
```
1. Task Toggle Count         2. Stack Usage
   ├─ Task_LED1                ├─ Task_LED1
   ├─ Task_LED2                ├─ Task_LED2
   └─ Task_Monitor             └─ Task_Monitor

3. Heap Timeline             4. System Activity
   ├─ Free Bytes               ├─ Task Count
   └─ Min Free                 └─ Uptime
```

### NEW Format Visualizations ✅
```
1. LED Toggle Timeline       2. LED State Timeline
   ├─ Line chart (blue)        ├─ Step plot (green)
   ├─ X: Time (seconds)        ├─ Y: 0/1 (OFF/ON)
   └─ Y: Counter               └─ With current state info

3. DHT22 Temperature         4. DHT22 Humidity
   ├─ Line chart (red)         ├─ Line chart (cyan)
   ├─ Min/max fill region      ├─ Min/max fill region
   ├─ Average line             ├─ Average line
   └─ Y: °C                    └─ Y: %
```

**Benefits:**
- ✅ More relevant data displayed
- ✅ Better for embedded systems monitoring
- ✅ Easier to spot anomalies
- ✅ Sensor trends visible at a glance

---

## 🔧 Configuration Changes

### config.h - OLD
```c
#define TASK_LED1_STACK_SIZE    256
#define TASK_LED1_PRIORITY      2
#define TASK_LED2_STACK_SIZE    256
#define TASK_LED2_PRIORITY      1
#define TASK_MONITOR_STACK_SIZE 512
#define TASK_MONITOR_PRIORITY   3

#define STATUS_LED1_PORT        GPIOC
#define STATUS_LED1_PIN         GPIO_PIN_13
#define STATUS_LED2_PORT        GPIOB
#define STATUS_LED2_PIN         GPIO_PIN_0
#define STATUS_LED3_PORT        GPIOB
#define STATUS_LED3_PIN         GPIO_PIN_1
```

### config.h - NEW ✅
```c
#define STATUS_LED_PORT         GPIOB
#define STATUS_LED_PIN          GPIO_PIN_0

#define DHT22_PORT              GPIOA
#define DHT22_PIN               GPIO_PIN_1

#define TASK_LED_NAME           "Task_LED"
#define TASK_LED_PRIORITY       2
#define TASK_LED_PERIOD_MS      1000

#define TASK_DHT22_NAME         "Task_DHT22"
#define TASK_DHT22_PRIORITY     1
#define TASK_DHT22_PERIOD_MS    2000
```

**Changes:**
- ✅ From 3 LEDs to 1 LED
- ✅ Added DHT22 configuration
- ✅ Declarative task periods
- ✅ Simplified hardware mapping

---

## 📊 Bandwidth Comparison

### Serial Output Per Second

**OLD Format:**
```
[DATA]TASK,Task_LED1,2,200,50,10000         (36 bytes)
[DATA]TASK,Task_LED2,1,195,125,10000        (37 bytes)
[DATA]TASK,Task_Monitor,3,350,0,10000       (36 bytes)
[DATA]HEAP,5500,5400,10000                  (32 bytes)
[DATA]SYSTEM,3,1,10000                      (26 bytes)

Total: 167 bytes per second
```

**NEW Format:**
```
[LED]1000,1,1,0                             (16 bytes)
[DHT22]25.50,60.30,1                        (19 bytes)

Total: 35 bytes per second (on average)
Reduction: -79% ✅
```

**At 115200 baud:**
- OLD: 167 bytes = ~1.46ms per cycle
- NEW: 35 bytes = ~0.31ms per cycle
- Saved: ~1.15ms = **CPU time saved** ✅

---

## ✅ Migration Checklist

- ✅ Understand old format limitations
- ✅ Learn new format structure
- ✅ Update C code (main.c)
- ✅ Update config (config.h)
- ✅ Update parser (Python)
- ✅ Update visualizer (matplotlib)
- ✅ Test with demo mode
- ✅ Verify on hardware

---

## 🚀 Quick Start with New Format

### Python Script Demo
```bash
# Test parsing new format
python debug_task_basic.py --demo

# Expected output:
# ✓ Generated 45 data points
# ✓ LED samples: 30
# ✓ DHT22 samples: 15
```

### C Program Output
```bash
pio run                # Compile
pio run -t upload      # Upload to Blue Pill

# Expected UART output:
# [LED]1000,1,1,0
# [LED]2000,0,2,0
# [DHT22]25.50,60.30,1
# [DHT22]26.15,59.80,2
```

---

**Migration Status: ✅ COMPLETE**
**All tools updated and tested**
**Ready for deployment**
