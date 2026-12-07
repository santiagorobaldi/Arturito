#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "message_buffer.h"
#include "sapi.h"

#define CAPACIDAD_BUFFER_TX 1024U
#define PILA_TAREA 256U

static uint8_t memoria_buffer_tx[CAPACIDAD_BUFFER_TX + 1U];
static StaticMessageBuffer_t control_buffer_tx;
static MessageBufferHandle_t buffer_tx;

static StaticTask_t control_supervisora;
static StaticTask_t control_telemetria;
static StackType_t pila_supervisora[PILA_TAREA];
static StackType_t pila_telemetria[PILA_TAREA];

/* Simula a la supervisora: publica un mensaje cada 250 ms. */
static void tarea_supervisora(void *parametro)
{
    const char mensaje[] = "ESTADO,PRUEBA";
    TickType_t ultimo_despertar = xTaskGetTickCount();
    (void)parametro;

    for (;;) {
        (void)xMessageBufferSend(buffer_tx, mensaje, sizeof(mensaje), 0U);
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(250));
    }
}

/* Por ahora solo comprueba que llegan mensajes completos. */
static void tarea_telemetria(void *parametro)
{
    MessageBufferHandle_t buffer = (MessageBufferHandle_t)parametro;
    char mensaje[241];

    for (;;) {
        size_t longitud = xMessageBufferReceive(
            buffer, mensaje, sizeof(mensaje), portMAX_DELAY
        );

        if (longitud > 0U && mensaje[longitud - 1U] == '\0') {
            gpioToggle(LED1);
        }
    }
}

void app_init(void)
{
    gpioWrite(LED1, OFF);

    buffer_tx = xMessageBufferCreateStatic(
        CAPACIDAD_BUFFER_TX, memoria_buffer_tx, &control_buffer_tx
    );
    configASSERT(buffer_tx != NULL);

    TaskHandle_t supervisora = xTaskCreateStatic(
        tarea_supervisora, "supervisora", PILA_TAREA, NULL, 2,
        pila_supervisora, &control_supervisora
    );
    configASSERT(supervisora != NULL);

    TaskHandle_t telemetria = xTaskCreateStatic(
        tarea_telemetria, "telemetria", PILA_TAREA, buffer_tx, 1,
        pila_telemetria, &control_telemetria
    );
    configASSERT(telemetria != NULL);

    vTaskStartScheduler();

    /* El scheduler no deberia retornar. */
    configASSERT(0);
    for (;;) {}
}

void app_update(void)
{
    /* app_init() inicia FreeRTOS y no retorna. */
    configASSERT(0);
}

void vApplicationStackOverflowHook(TaskHandle_t tarea, char *nombre)
{
    (void)tarea;
    (void)nombre;
    configASSERT(0);
}
