#include "FreeRTOS.h"
#include "task.h"

#include "sapi.h"

#include "main.h"
#include "telemetry_app.h"

#include <stdint.h>
#include <stdio.h>

#define LED_250          LED1
#define LED_500          LED2
#define LED_TASK_STACK   (configMINIMAL_STACK_SIZE * 2U)
#define REPORT_TASK_STACK (configMINIMAL_STACK_SIZE * 4U)
#define LED_TASK_PRIORITY    (tskIDLE_PRIORITY + 2U)
#define REPORT_TASK_PRIORITY (tskIDLE_PRIORITY + 1U)
#define REPORT_PERIOD_MS  1000U

static volatile uint32_t led_250_on_count;
static volatile uint32_t led_500_on_count;

static void task_prender250(void *pvParameters)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    (void)pvParameters;

    for (;;) {
        if (gpioRead(LED_250) == OFF) {
            ++led_250_on_count;
        }
        gpioToggle(LED_250);
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(250));
    }
}

static void task_prender500(void *pvParameters)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    (void)pvParameters;

    for (;;) {
        if (gpioRead(LED_500) == OFF) {
            ++led_500_on_count;
        }
        gpioToggle(LED_500);
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(500));
    }
}

static void task_reportar(void *pvParameters)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    (void)pvParameters;

    for (;;) {
        uint32_t led_250_count;
        uint32_t led_500_count;
        char report[96];

        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(REPORT_PERIOD_MS));

        /* Copia coherente de ambos contadores frente a las tareas de LEDs. */
        taskENTER_CRITICAL();
        led_250_count = led_250_on_count;
        led_500_count = led_500_on_count;
        taskEXIT_CRITICAL();

        (void)snprintf(report, sizeof(report),
                       "Encendidos acumulados: LED1=%lu, LED2=%lu",
                       (unsigned long)led_250_count,
                       (unsigned long)led_500_count);
        telemetry_app_send_line(report);
    }
}

void app_init(void)
{
    /* boardConfig() ya configura los LEDs de la EDU-CIAA como salidas. */
    gpioWrite(LED_250, OFF);
    gpioWrite(LED_500, OFF);
    led_250_on_count = 0U;
    led_500_on_count = 0U;

    /* La EDU-CIAA envia la telemetria por UART_GPIO a 115200 baudios. */
    const bool telemetry_ready = telemetry_app_init();

    if (xTaskCreate(task_prender250, "led_250", LED_TASK_STACK, NULL,
                    LED_TASK_PRIORITY, NULL) != pdPASS) {
        for (;;) { }
    }

    if (xTaskCreate(task_prender500, "led_500", LED_TASK_STACK, NULL,
                    LED_TASK_PRIORITY, NULL) != pdPASS) {
        for (;;) { }
    }

    if (telemetry_ready &&
        xTaskCreate(task_reportar, "led_reporte", REPORT_TASK_STACK, NULL,
                    REPORT_TASK_PRIORITY, NULL) != pdPASS) {
        for (;;) { }
    }

    vTaskStartScheduler();

    /* Si el scheduler retorna, no pudo arrancar (por ejemplo, sin heap). */
    for (;;) { }
}

void app_update(void)
{
    /* El scheduler toma el control desde app_init(). */
}
