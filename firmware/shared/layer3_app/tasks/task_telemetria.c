#include "task_telemetria.h"
#include "sistema_base.h"
#include "comunicacion.h"
#include <string.h>

void vTaskTelemetria(void *pvParameters)
{
    Tel_params_t *cfg = (Tel_params_t *)pvParameters;
    char mensaje[TEL_MSG_MAX_LEN];

    for (;;)
    {
        while (comunicacion_recibir(mensaje, sizeof(mensaje))) {
            (void)xMessageBufferSend(cfg->mb_rx, mensaje, strlen(mensaje) + 1U, 0);
        }

        size_t longitud = xMessageBufferReceive(
            cfg->mb_tx, mensaje, sizeof(mensaje), 1
        );
        if (longitud > 0 && mensaje[longitud - 1U] == '\0') {
            (void)comunicacion_enviar(mensaje);
        }
    }
}