#include "sistema_base.h"
#include "task_supervisora.c"
#include "task_telemetria.c"
#include "comunicacion.h"
#include <string.h>

#define Q_SUP_LONGITUD      4U
// Cada mensaje en MessageBuffer ocupa (longitud + sizeof(size_t)) bytes.
// 256 bytes permite almacenar al menos un paquete completo de 241 bytes + cabecera interna.
#define MB_TX_TAMANO_BYTES  256U
#define MB_RX_TAMANO_BYTES  256U

static Sup_params_t sup_params = {0};
static Tel_params_t tel_params = {0};

bool sistema_base_init(void)
{
    if (!comunicacion_inicializar()) {
        return false;
    }

    sup_params.q_entrada = xQueueCreate(Q_SUP_LONGITUD, sizeof(Sup_msg_t));
    sup_params.mb_tx = xMessageBufferCreate(MB_TX_TIMES_MSG_LEN*SUP_MSG_MAX_LEN);
    sup_params.mb_rx = xMessageBufferCreate(MB_RX_TIMES_MSG_LEN*SUP_MSG_MAX_LEN);

    if (sup_params.q_entrada == NULL || sup_params.mb_tel_tx == NULL || sup_params.mb_tel_rx == NULL) {
        return false;
    }

    tel_params.mb_tx = sup_params.mb_tx;
    tel_params.mb_rx = sup_params.mb_rx;

    BaseType_t ok_sup = xTaskCreate(
        vTaskSupervisora,
        "Supervisora",
        256,
        &sup_params,
        2,
        NULL
    );

    // Stack dimensionado para alojar char mensaje[241] + contexto de llamada
    BaseType_t ok_tel = xTaskCreate(
        vTaskTelemetria,
        "Telemetria",
        256,
        &tel_params,
        1,
        NULL
    );

    return (ok_sup == pdPASS) && (ok_tel == pdPASS);
}

void sistema_base_registrar_control(TaskHandle_t h_rapida, TaskHandle_t h_media)
{
    sup_params.h_task_rapida = h_rapida;
    sup_params.h_task_media  = h_media;
}

void supervisora_log(const char *str)
{
    if (str == NULL || sup_params.q_entrada == NULL) return;

    Sup_msg_t msg = {0};
    msg.tipo = MSG_LOG_STR;
    strncpy(msg.payload.texto, str, SUP_MSG_MAX_LEN - 1U);
    msg.payload.texto[SUP_MSG_MAX_LEN - 1U] = '\0';

    xQueueSend(sup_params.q_entrada, &msg, 0);
}

void supervisora_reportar_error(uint8_t codigo)
{
    if (sup_params.q_entrada == NULL) return;

    Sup_msg_t msg;
    msg.tipo = MSG_ERROR_CRITICO;
    msg.payload.codigo_error = codigo;

    xQueueSend(sup_params.q_entrada, &msg, 0);
}