/**
 * ============================================================================
 * PROGRAM 01: RTOS Task Basic - Modified Version
 * ============================================================================
 * 
 * Deskripsi:
 *   Program FreeRTOS dengan 2 Task:
 *   1. Task LED  - Output: Timestamp(ms), LED State(0/1), Counter, Core
 *   2. Task DHT22- Output: Sensor data, Counter
 * 
 * Output Format untuk serial monitor:
 *   [LED]<timestamp_ms>,<state>,<counter>,<core>
 *   [DHT22]<temp>,<humidity>,<counter>
 * 
 * ============================================================================
 */

/* ========================== HEADER INCLUDES ============================== */
#include "stm32f1xx_hal.h"          /* STM32 HAL Library                    */
#include "FreeRTOS.h"               /* Kernel FreeRTOS                      */
#include "task.h"                   /* API Task Management                  */
#include "config.h"                 /* Konfigurasi pin dan parameter        */
#include <stdio.h>                  /* printf, sprintf                      */
#include <string.h>                 /* strlen, memset                       */

/* ======================== VARIABEL GLOBAL ================================ */

static UART_HandleTypeDef huart1;

/* Handle task FreeRTOS */
static TaskHandle_t xTaskLEDHandle = NULL;
static TaskHandle_t xTaskDHT22Handle = NULL;

/* Counter untuk tracking */
static volatile uint32_t ulLEDToggleCount = 0;
static volatile uint32_t ulDHT22ReadCount = 0;

/* LED State tracking (0 = OFF, 1 = ON) */
static volatile uint8_t ucLEDState = 0;

/* Flag scheduler */
static volatile uint8_t ucSchedulerStarted = 0;

/* DHT22 Data structure */
typedef struct {
    float temperature;
    float humidity;
    uint8_t valid;
} DHT22_Data_t;

static volatile DHT22_Data_t xDHT22Data = {0.0f, 0.0f, 0};

/* ==================== DEKLARASI FUNGSI PROTOTYPE ========================= */
static void SystemClock_Config(void);
static void GPIO_Init(void);
static void UART1_Init(void);

/* Task Functions */
static void vTaskLED(void *pvParameters);
static void vTaskDHT22(void *pvParameters);

/* Utility Functions */
static void vDHT22_Read(void);
static float fSimulateDHT22_Temperature(void);
static float fSimulateDHT22_Humidity(void);

/* ========================= RETARGET PRINTF =============================== */

int _write(int file, char *ptr, int len) {
    (void)file;
    HAL_UART_Transmit(&huart1, (uint8_t*)ptr, len, HAL_MAX_DELAY);
    return len;
}

/* ===================== INTERRUPT HANDLERS ================================ */

/**
 * SysTick Timer Handler
 * 
 * SysTick digunakan bersama oleh HAL (untuk HAL_Delay) dan FreeRTOS
 * (untuk tick scheduling). Handler ini memanggil kedua fungsi:
 * 1. HAL_IncTick()         - Increment counter HAL
 * 2. xPortSysTickHandler() - Tick handler FreeRTOS (hanya jika scheduler aktif)
 * 
 * PENTING: xPortSysTickHandler() TIDAK boleh dipanggil sebelum 
 * vTaskStartScheduler() karena akan menyebabkan crash.
 */
void SysTick_Handler(void) {
    HAL_IncTick();
    
    /* Hanya panggil FreeRTOS tick handler jika scheduler sudah berjalan */
    if (ucSchedulerStarted) {
        xPortSysTickHandler();
    }
}

/* =================== HOOK FUNCTIONS FreeRTOS ============================= */

void vApplicationMallocFailedHook(void) {
    printf("\r\n[ERROR] !! MALLOC GAGAL - Heap penuh !!\r\n");
    printf("[ERROR] Free Heap: %lu bytes\r\n", (unsigned long)xPortGetFreeHeapSize());
    
    taskDISABLE_INTERRUPTS();
    for (;;) {
        STATUS_LED_TOGGLE();
        for (volatile uint32_t i = 0; i < 200000; i++);
    }
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    printf("\r\n[ERROR] !! STACK OVERFLOW pada task: %s !!\r\n", pcTaskName);
    
    taskDISABLE_INTERRUPTS();
    for (;;) {
        STATUS_LED_TOGGLE();
        for (volatile uint32_t i = 0; i < 100000; i++);
    }
}

/**
 * Menyediakan memori statis untuk Idle Task
 * 
 * Ketika configSUPPORT_STATIC_ALLOCATION = 1, FreeRTOS memerlukan
 * callback ini untuk mendapatkan buffer memori bagi idle task.
 * Idle task berjalan ketika tidak ada task lain yang siap dieksekusi.
 */
void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   uint32_t *pulIdleTaskStackSize) {
    /* Buffer statis - dialokasikan sekali, tidak pernah dibebaskan */
    static StaticTask_t xIdleTaskTCB;
    static StackType_t uxIdleTaskStack[configMINIMAL_STACK_SIZE];

    *ppxIdleTaskTCBBuffer   = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = uxIdleTaskStack;
    *pulIdleTaskStackSize   = configMINIMAL_STACK_SIZE;
}

/**
 * Menyediakan memori statis untuk Timer Task
 * 
 * Timer task mengelola semua software timer FreeRTOS.
 * Dibutuhkan ketika configUSE_TIMERS = 1 dan 
 * configSUPPORT_STATIC_ALLOCATION = 1.
 */
void vApplicationGetTimerTaskMemory(StaticTask_t **ppxTimerTaskTCBBuffer,
                                    StackType_t **ppxTimerTaskStackBuffer,
                                    uint32_t *pulTimerTaskStackSize) {
    static StaticTask_t xTimerTaskTCB;
    static StackType_t uxTimerTaskStack[configTIMER_TASK_STACK_DEPTH];

    *ppxTimerTaskTCBBuffer   = &xTimerTaskTCB;
    *ppxTimerTaskStackBuffer = uxTimerTaskStack;
    *pulTimerTaskStackSize   = configTIMER_TASK_STACK_DEPTH;
}

/* ==================== KONFIGURASI SYSTEM CLOCK =========================== */

/**
 * Konfigurasi System Clock: HSE 8MHz → PLL x9 → 72 MHz
 * 
 * Diagram Clock Tree:
 *   HSE (8 MHz) ──→ PLL (x9) ──→ SYSCLK (72 MHz)
 *                                    ├──→ AHB  (72 MHz) → HCLK
 *                                    ├──→ APB1 (/2 = 36 MHz)
 *                                    └──→ APB2 (72 MHz)
 * 
 * APB1 max = 36 MHz (untuk USART2, I2C, SPI2, Timer2-7)
 * APB2 max = 72 MHz (untuk USART1, SPI1, GPIO, ADC, Timer1)
 */
static void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* Konfigurasi oscillator HSE dan PLL */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;           /* Nyalakan HSE 8MHz */
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;  /* Tidak dibagi      */
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;           /* Nyalakan PLL      */
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;    /* Sumber dari HSE   */
    RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;         /* Kalikan 9x = 72MHz*/

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        /* Jika gagal konfigurasi oscillator, loop error */
        for (;;);
    }

    /* Konfigurasi bus clock (AHB, APB1, APB2) */
    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK; /* SYSCLK dari PLL */
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;         /* AHB = 72 MHz    */
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;           /* APB1 = 36 MHz   */
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;           /* APB2 = 72 MHz   */

    /* Flash latency harus 2 wait states untuk 72 MHz */
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) {
        for (;;);
    }
}

/* ======================== INISIALISASI GPIO ============================== */

static void GPIO_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Enable GPIO clocks */
    STATUS_LED_CLK_EN();
    BTN_CLK_EN();
    DHT22_CLK_EN();

    /* Status LED - PB0 (active HIGH) */
    GPIO_InitStruct.Pin   = STATUS_LED_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(STATUS_LED_PORT, &GPIO_InitStruct);
    STATUS_LED_OFF();

    /* Tombol - PA0 (active LOW) */
    GPIO_InitStruct.Pin  = BTN_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BTN_PORT, &GPIO_InitStruct);

    /* DHT22 - PA1 (initial sebagai input) */
    GPIO_InitStruct.Pin   = DHT22_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull  = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT22_PORT, &GPIO_InitStruct);
}

/* ======================== INISIALISASI UART ============================== */

static void UART1_Init(void) {
    UART_CLK_EN();
    UART_GPIO_CLK_EN();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    GPIO_InitStruct.Pin   = UART_TX_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(UART_TX_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = UART_RX_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(UART_RX_PORT, &GPIO_InitStruct);

    huart1.Instance          = UART_INSTANCE;
    huart1.Init.BaudRate     = UART_BAUDRATE;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart1) != HAL_OK) {
        for (;;);
    }
}

/* ========================= UTILITY FUNCTIONS ============================= */

/**
 * Simulasi pembacaan DHT22
 * Dalam implementasi real, function ini akan melakukan:
 * 1. START signal ke DHT22
 * 2. Wait for response
 * 3. Read 40 bits data
 * 4. Verify checksum
 */
static void vDHT22_Read(void) {
    /* Simulasi pembacaan sensor */
    xDHT22Data.temperature = fSimulateDHT22_Temperature();
    xDHT22Data.humidity    = fSimulateDHT22_Humidity();
    xDHT22Data.valid       = 1;
}

/**
 * Simulasi temperatur DHT22
 * Range: 20-30 C dengan variasi random
 */
static float fSimulateDHT22_Temperature(void) {
    static float temp = 25.0f;
    /* Variasi temperatur dengan random walk */
    float random_val = ((xTaskGetTickCount() % 100) - 50) / 100.0f;
    temp += random_val;
    if (temp < 20.0f) temp = 20.0f;
    if (temp > 30.0f) temp = 30.0f;
    return temp;
}

/**
 * Simulasi humidity DHT22
 * Range: 40-80 % dengan variasi random
 */
static float fSimulateDHT22_Humidity(void) {
    static float humidity = 60.0f;
    /* Variasi humidity dengan random walk */
    float random_val = ((xTaskGetTickCount() % 100) - 50) / 100.0f;
    humidity += random_val;
    if (humidity < 40.0f) humidity = 40.0f;
    if (humidity > 80.0f) humidity = 80.0f;
    return humidity;
}

/* ========================== TASK FUNCTIONS =============================== */

/**
 * Task LED: Toggle LED Status (PB0)
 * Output: [LED]<timestamp_ms>,<state>,<counter>,<core>
 * 
 * - timestamp_ms: Waktu dalam ms sejak start
 * - state: 0 (LED OFF) atau 1 (LED ON)
 * - counter: Cycle ke-berapa
 * - core: Selalu 0 (STM32F103 single-core)
 */
static void vTaskLED(void *pvParameters) {
    (void)pvParameters;

    printf("[Task_LED] Task LED dimulai\r\n");
    
    /* Set initial state: LED ON for first cycle */
    STATUS_LED_ON();
    ucLEDState = 1;

    for (;;) {
        /* Get current timestamp in milliseconds */
        uint32_t ulTimestampMs = (xTaskGetTickCount() * 1000) / configTICK_RATE_HZ;
        
        /* State description */
        const char* pStateDesc = (ucLEDState == 1) ? "ON" : "OFF";

        /* Output dengan label keterangan */
        printf("[LED] Timestamp: %lu ms | State: %d (%s) | Counter: %lu | Core: 0\r\n",
               (unsigned long)ulTimestampMs,
               (int)ucLEDState,
               pStateDesc,
               (unsigned long)ulLEDToggleCount);

        ulLEDToggleCount++;

        /* Delay 0.5 detik */
        vTaskDelay(pdMS_TO_TICKS(500));

        /* Toggle LED setelah delay */
        STATUS_LED_TOGGLE();
        ucLEDState = (ucLEDState == 0) ? 1 : 0;

        /* Delay 0.5 detik lagi untuk total 1 detik */
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/**
 * Task DHT22: Membaca sensor DHT22
 * Output: [DHT22]<temperature>,<humidity>,<counter>
 */
static void vTaskDHT22(void *pvParameters) {
    (void)pvParameters;

    printf("[Task_DHT22] Task DHT22 dimulai\r\n");

    for (;;) {
        /* Baca sensor DHT22 */
        vDHT22_Read();
        ulDHT22ReadCount++;

        /* Output dengan label keterangan */
        printf("[DHT22] Temperature: %.2f°C | Humidity: %.2f%% | Counter: %lu\r\n",
               (double)xDHT22Data.temperature,
               (double)xDHT22Data.humidity,
               (unsigned long)ulDHT22ReadCount);

        /* Delay 2 detik */
        vTaskDelay(pdMS_TO_TICKS(TASK_DHT22_PERIOD_MS));
    }
}

/* ============================ MAIN FUNCTION ============================== */

int main(void) {
    /* Inisialisasi Hardware */
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    UART1_Init();

    /* Banner Startup */
    printf("\r\n\r\n");
    printf("================================================\r\n");
    printf("  STM32F103 FreeRTOS - RTOS Task Basic         \r\n");
    printf("  Task 1: LED Output                           \r\n");
    printf("  Task 2: DHT22 Sensor                         \r\n");
    printf("================================================\r\n\r\n");

    printf("[INFO] System Clock  : %lu MHz\r\n", 
           (unsigned long)(HAL_RCC_GetSysClockFreq() / 1000000));
    printf("[INFO] FreeRTOS Heap : %u bytes\r\n", 
           (unsigned int)configTOTAL_HEAP_SIZE);
    printf("[INFO] Free Heap     : %lu bytes\r\n\r\n", 
           (unsigned long)xPortGetFreeHeapSize());

    /* Pembuatan Task FreeRTOS */
    printf("Membuat task FreeRTOS...\r\n\r\n");

    BaseType_t xResult;

    /* Buat Task LED */
    xResult = xTaskCreate(
        vTaskLED,
        TASK_LED_NAME,
        TASK_LED_STACK_SIZE,
        NULL,
        TASK_LED_PRIORITY,
        &xTaskLEDHandle
    );

    if (xResult == pdPASS) {
        printf("[OK] Task '%s' berhasil dibuat (Prio: %d)\r\n",
               TASK_LED_NAME, TASK_LED_PRIORITY);
    } else {
        printf("[GAGAL] Task '%s' gagal dibuat!\r\n", TASK_LED_NAME);
    }

    /* Buat Task DHT22 */
    xResult = xTaskCreate(
        vTaskDHT22,
        TASK_DHT22_NAME,
        TASK_DHT22_STACK_SIZE,
        NULL,
        TASK_DHT22_PRIORITY,
        &xTaskDHT22Handle
    );

    if (xResult == pdPASS) {
        printf("[OK] Task '%s' berhasil dibuat (Prio: %d)\r\n",
               TASK_DHT22_NAME, TASK_DHT22_PRIORITY);
    } else {
        printf("[GAGAL] Task '%s' gagal dibuat!\r\n", TASK_DHT22_NAME);
    }

    printf("\r\n[INFO] Free Heap setelah pembuatan task: %lu bytes\r\n", 
           (unsigned long)xPortGetFreeHeapSize());
    printf("\nMemulai FreeRTOS Scheduler...\r\n");
    printf("================================================\r\n\r\n");

    /* Set flag dan mulai scheduler */
    ucSchedulerStarted = 1;
    vTaskStartScheduler();

    /* Kode ini hanya dieksekusi jika scheduler gagal */
    printf("\r\n[FATAL] Scheduler gagal dimulai!\r\n");

    for (;;) {
        STATUS_LED_TOGGLE();
        HAL_Delay(50);
    }
}

/* ====================== HAL CALLBACK OVERRIDES =========================== */

/**
 * HAL MSP Init - Dipanggil oleh HAL_Init()
 * Melakukan inisialisasi level rendah yang diperlukan HAL
 */
void HAL_MspInit(void) {
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();

    /* Disable JTAG, enable SWD (membebaskan PB3, PB4, PA15) */
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
}
