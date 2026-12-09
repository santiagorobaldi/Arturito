#ifndef SISTEMA_BASE_H
#define SISTEMA_BASE_H

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "message_buffer.h"
#include <stdint.h>
#include <stdbool.h>

// Comandos enviados por taskSupervisora hacia tareas de control/test vía xTaskNotify
#define CMD_MODO_STOP   (1UL << 0)
#define CMD_MODO_RUN    (1UL << 1)
#define CMD_SHUTDOWN    (1UL << 2)

#define SUP_MSG_MAX_LEN 128

#define MB_RX_TIMES_MSG_LEN 4
#define MB_TX_TIMES_MSG_LEN 4

#define TEL_MSG_MAX_LEN 241U

typedef enum {
    ERR_NONE,
    ERR_TEST_FAIL,
    ERR_TEST_TIMEOUT,
    ERR_ENCODER,
    ERR_MOTOR
} MefError_t;

typedef enum {
    MSG_LOG_STR = 0,
    MSG_ERROR_CRITICO
} sup_msg_tipo_t;

typedef struct {
    sup_msg_tipo_t tipo;
    union {
        char texto[SUP_MSG_MAX_LEN];
        uint8_t codigo_error;
    } payload;
} Sup_msg_t;


typedef struct {
    QueueHandle_t q_entrada;
    MessageBufferHandle_t mb_tx;  
    MessageBufferHandle_t mb_rx;
    volatile TaskHandle_t h_task_rapida;
    volatile TaskHandle_t h_task_media;
    volatile TaskHandle_t h_task_generico;
} Sup_params_t;

typedef struct {
    MessageBufferHandle_t mb_tx;
    MessageBufferHandle_t mb_rx;
} Tel_params_t;

// Inicializa colas/buffers base e instancia taskSupervisora y taskTelemetria
bool sistema_base_init(void);

// Registra los handles de las tareas activas en el escenario actual (producción o test)
void sistema_base_registrar_control(TaskHandle_t h_rapida, TaskHandle_t h_media, TaskHandle_t h_generico);

// API pública para que cualquier tarea envíe estado o reportes de fallo
bool supervisora_log(const char *str);
void supervisora_reportar_error(uint8_t codigo);

#endif
