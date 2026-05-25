/**
 * ============================================================================
 * config.h - Konfigurasi Pin dan Parameter
 * STM32_01_Task_Create_Basic
 * 
 * Definisi pin, parameter task, dan konfigurasi hardware
 * untuk program dasar pembuatan task FreeRTOS
 * ============================================================================
 */

#ifndef CONFIG_H
#define CONFIG_H

/* ========================== Konfigurasi LED ============================== */
/* LED Untuk Indikator Status (PB0, active HIGH) */
#define STATUS_LED_PORT         GPIOB
#define STATUS_LED_PIN          GPIO_PIN_0
#define STATUS_LED_CLK_EN()     __HAL_RCC_GPIOB_CLK_ENABLE()

/* ========================== Konfigurasi Tombol =========================== */
/* Tombol pada PA0 (active LOW dengan pull-up) */
#define BTN_PORT                GPIOA
#define BTN_PIN                 GPIO_PIN_0
#define BTN_CLK_EN()            __HAL_RCC_GPIOA_CLK_ENABLE()

/* ========================== Konfigurasi UART ============================= */
/* USART1: PA9 (TX), PA10 (RX) */
#define UART_INSTANCE           USART1
#define UART_BAUDRATE           115200
#define UART_TX_PORT            GPIOA
#define UART_TX_PIN             GPIO_PIN_9
#define UART_RX_PORT            GPIOA
#define UART_RX_PIN             GPIO_PIN_10
#define UART_CLK_EN()           __HAL_RCC_USART1_CLK_ENABLE()
#define UART_GPIO_CLK_EN()      __HAL_RCC_GPIOA_CLK_ENABLE()

/* ======================== Konfigurasi Task FreeRTOS ====================== */
/* Task 1: LED Output - Timestamp, State, Counter, Core */
#define TASK_LED_NAME           "Task_LED"
#define TASK_LED_STACK_SIZE     256
#define TASK_LED_PRIORITY       2
#define TASK_LED_PERIOD_MS      1000

/* Task 2: DHT22 Sensor Read */
#define TASK_DHT22_NAME         "Task_DHT22"
#define TASK_DHT22_STACK_SIZE   512
#define TASK_DHT22_PRIORITY     1
#define TASK_DHT22_PERIOD_MS    2000

/* DHT22 Pin Configuration (PA1) */
#define DHT22_PORT              GPIOA
#define DHT22_PIN               GPIO_PIN_1
#define DHT22_CLK_EN()          __HAL_RCC_GPIOA_CLK_ENABLE()

/* ======================= Konfigurasi Sistem ============================== */
#define SYSTEM_CLOCK_MHZ        72
#define PRINT_BUFFER_SIZE       256
#define MAX_TASK_COUNT          10

/* ======================== Macro Utility ================================== */
#define LED_ON(port, pin)       HAL_GPIO_WritePin(port, pin, GPIO_PIN_SET)
#define LED_OFF(port, pin)      HAL_GPIO_WritePin(port, pin, GPIO_PIN_RESET)
#define LED_TOGGLE(port, pin)   HAL_GPIO_TogglePin(port, pin)

/* Untuk Status LED (active HIGH) */
#define STATUS_LED_ON()         HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_SET)
#define STATUS_LED_OFF()        HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET)
#define STATUS_LED_TOGGLE()     HAL_GPIO_TogglePin(STATUS_LED_PORT, STATUS_LED_PIN)

#endif /* CONFIG_H */
