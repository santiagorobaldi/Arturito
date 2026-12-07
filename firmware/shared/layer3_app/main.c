#include "main.h"
#include "comunicacion.h"
#include "protocolo.h"

#ifdef BOARD_ESP32
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/message_buffer.h"
#define PILA_TAREA 4096U  /* ESP-IDF: bytes */
#else
#include "FreeRTOS.h"
#include "task.h"
#include "message_buffer.h"
#define PILA_TAREA 256U   /* EDU-CIAA: palabras de 32 bits */
#endif

#include <string.h>

static MessageBufferHandle_t buffer_tx;
static MessageBufferHandle_t buffer_rx;

static void tarea_supervisora(void *parametro)
{
    const char estado[] = "ESTADO,PRUEBA";
    const char respuesta[] = "test";
    char comando[241];
    TickType_t ultimo_despertar = xTaskGetTickCount();
    (void)parametro;

    for (;;) {
        size_t longitud = xMessageBufferReceive(buffer_rx, comando, sizeof(comando), 0);
        if (longitud > 0 && protocolo_es_test(comando)) {
            (void)xMessageBufferSend(buffer_tx, respuesta, sizeof(respuesta), 0);
        }
        (void)xMessageBufferSend(buffer_tx, estado, sizeof(estado), 0);
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(250));
    }
}

static void tarea_telemetria(void *parametro)
{
    char mensaje[241];
    (void)parametro;

    for (;;) {
        while (comunicacion_recibir(mensaje, sizeof(mensaje))) {
            (void)xMessageBufferSend(buffer_rx, mensaje, strlen(mensaje) + 1U, 0);
        }
        size_t longitud = xMessageBufferReceive(
            buffer_tx, mensaje, sizeof(mensaje), 1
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
    buffer_rx = xMessageBufferCreate(512);
    if (buffer_tx == NULL || buffer_rx == NULL) return;

    if (xTaskCreate(tarea_supervisora, "supervisora", PILA_TAREA, NULL, 2, NULL) != pdPASS) return;
    if (xTaskCreate(tarea_telemetria, "telemetria", PILA_TAREA, NULL, 1, NULL) != pdPASS) return;
}

void app_update(void)
{
#ifdef BOARD_ESP32
    vTaskDelay(pdMS_TO_TICKS(100));
#endif
}
