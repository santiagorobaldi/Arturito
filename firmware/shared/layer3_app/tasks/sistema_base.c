#include "sistema_base.h"
#include "task_supervisora.c"
#include "task_telemetria.c"
#include <string.h>

#define Q_SUP_LONGITUD      4U
#define SB_TX_TAMANO_BYTES  128U
#define SB_RX_TAMANO_BYTES  48U

static Sup_params_t sup_params = {0};
static Tel_params_t tel_params = {0};

bool sistema_base_init(void)
{
    if (!comunicacion_inicializar()) {
        return false;
    }

    sup_params.q_entrada = xQueueCreate(Q_SUP_LONGITUD, sizeof(Sup_msg_t));
    sup_params.sb_tx = xStreamBufferCreate(SB_TX_TAMANO_BYTES, 1);
    sup_params.sb_rx = xStreamBufferCreate(SB_RX_TAMANO_BYTES, 1);

    if (sup_params.q_entrada == NULL || sup_params.sb_tx == NULL || sup_params.sb_rx == NULL) {
        return false;
    }

    tel_params.sb_tx = sup_params.sb_tx;
    tel_params.sb_rx = sup_params.sb_rx;

    BaseType_t ok_sup = xTaskCreate(
        vTaskSupervisora,
        "Supervisora",
        192,            // Words de stack (ajustar según uso real)
        &sup_params,
        2,              // Prioridad 2
        NULL
    );

    BaseType_t ok_tel = xTaskCreate(
        vTaskTelemetria,
        "Telemetria",
        160,
        &tel_params,
        1,              // Prioridad 1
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

    Sup_msg_t msg;
    msg.tipo = MSG_LOG_STR;
    strncpy(msg.payload.texto, str, SUP_MSG_MAX_LEN - 1);
    msg.payload.texto[SUP_MSG_MAX_LEN - 1] = '\0';

    // Timeout 0 para no bloquear nunca a tareas de alta prioridad (como taskRapida)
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