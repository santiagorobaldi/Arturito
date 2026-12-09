#include "sistema_base.h"
#include "task_supervisora.c"
#include "task_telemetria.c"
#include "comunicacion.h"
#include <string.h>

#define Q_SUP_LONGITUD      4U

static Sup_params_t sup_params = {0};
static Tel_params_t tel_params = {0};

static void liberar_canales(void)
{
    if (sup_params.q_entrada != NULL) vQueueDelete(sup_params.q_entrada);
    if (sup_params.mb_tx != NULL) vMessageBufferDelete(sup_params.mb_tx);
    if (sup_params.mb_rx != NULL) vMessageBufferDelete(sup_params.mb_rx);

    sup_params.q_entrada = NULL;
    sup_params.mb_tx = NULL;
    sup_params.mb_rx = NULL;
    tel_params = (Tel_params_t){0};
}

bool sistema_base_init(void)
{
    if (!comunicacion_inicializar()) {
        return false;
    }

    sup_params.q_entrada = xQueueCreate(Q_SUP_LONGITUD, sizeof(Sup_msg_t));
    sup_params.mb_tx = xMessageBufferCreate(MB_TX_TIMES_MSG_LEN*SUP_MSG_MAX_LEN);
    sup_params.mb_rx = xMessageBufferCreate(MB_RX_TIMES_MSG_LEN*SUP_MSG_MAX_LEN);

    if (sup_params.q_entrada == NULL || sup_params.mb_tx == NULL || sup_params.mb_rx == NULL) {
        liberar_canales();
        return false;
    }

    tel_params.mb_tx = sup_params.mb_tx;
    tel_params.mb_rx = sup_params.mb_rx;

    TaskHandle_t h_sup = NULL;
    BaseType_t ok_sup = xTaskCreate(
        taskSupervisora,
        "Supervisora",
        256,
        &sup_params,
        2,
        &h_sup
    );
    if (ok_sup != pdPASS) {
        liberar_canales();
        return false;
    }

    BaseType_t ok_tel = xTaskCreate(
        vTaskTelemetria,
        "Telemetria",
        256,
        &tel_params,
        1,
        NULL
    );

    if (ok_tel != pdPASS) {
        vTaskDelete(h_sup);
        liberar_canales();
        return false;
    }
    return true;
}

void sistema_base_registrar_control(TaskHandle_t h_rapida, TaskHandle_t h_media, TaskHandle_t h_generico)
{
    sup_params.h_task_rapida = h_rapida;
    sup_params.h_task_media  = h_media;
    sup_params.h_task_generico = h_generico;
}

bool supervisora_log(const char *str)
{
    if (str == NULL || sup_params.q_entrada == NULL) return false;

    Sup_msg_t msg = {0};
    msg.tipo = MSG_LOG_STR;
    strncpy(msg.payload.texto, str, SUP_MSG_MAX_LEN - 1U);
    msg.payload.texto[SUP_MSG_MAX_LEN - 1U] = '\0';

    return ((xQueueSend(sup_params.q_entrada, &msg, 0)) == pdTRUE);
}

void supervisora_reportar_error(uint8_t codigo)
{
    if (sup_params.q_entrada == NULL) return;

    Sup_msg_t msg;
    msg.tipo = MSG_ERROR_CRITICO;
    msg.payload.codigo_error = codigo;

    xQueueSend(sup_params.q_entrada, &msg, 0);
}
