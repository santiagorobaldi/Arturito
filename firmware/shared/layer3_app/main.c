#include "main.h"
#include "comunicacion.h"
#include "FreeRTOS.h"
#include "task.h"
#include "message_buffer.h"

static MessageBufferHandle_t buffer_tx;

static void tarea_supervisora(void *parametro)
{
    const char mensaje[] = "ESTADO,PRUEBA";
    TickType_t ultimo_despertar = xTaskGetTickCount();
    (void)parametro;

    for (;;) {
        (void)xMessageBufferSend(buffer_tx, mensaje, sizeof(mensaje), 0);
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(250));
    }
}

static void tarea_telemetria(void *parametro)
{
    char mensaje[241];

    for (;;) {
        size_t longitud = xMessageBufferReceive(
            (MessageBufferHandle_t)parametro, mensaje, sizeof(mensaje), portMAX_DELAY
        );
        if (longitud > 0 && mensaje[longitud - 1] == '\0') {
            (void)comunicacion_enviar(mensaje);
        }
    }
}

void app_init(void)
{
    if (!comunicacion_inicializar()) return;

    buffer_tx = xMessageBufferCreate(1024);
    if (buffer_tx == NULL) return;

    if (xTaskCreate(tarea_supervisora, "supervisora", 256, NULL, 2, NULL) != pdPASS) return;
    if (xTaskCreate(tarea_telemetria, "telemetria", 256, buffer_tx, 1, NULL) != pdPASS) return;

    vTaskStartScheduler();
}

void app_update(void)
{
}
