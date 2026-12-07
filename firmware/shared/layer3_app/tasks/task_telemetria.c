#include "task_telemetria.h"
#include "sistema_base.h"
#include "comunicacion.h"
#include <string.h>

#define TEL_BUF_TX_LEN  40U
#define TEL_BUF_RX_LEN  32U

void vTaskTelemetria(void *pvParameters)
{
    Tel_params_t *cfg = (Tel_params_t *)pvParameters;

    char buf_tx[TEL_BUF_TX_LEN];
    char buf_rx[TEL_BUF_RX_LEN];

    for (;;)
    {
        // 1. TX: Esperar hasta 10 ms por texto desde taskSupervisora
        // Se reserva 1 byte al final para asegurar el '\0' que exige comunicacion_enviar()
        size_t n_tx = xStreamBufferReceive(
            cfg->sb_tx,
            buf_tx,
            sizeof(buf_tx) - 1,
            pdMS_TO_TICKS(10)
        );

        if (n_tx > 0) {
            buf_tx[n_tx] = '\0';
            comunicacion_enviar(buf_tx);
        }

        // 2. RX: Consultar si llegó algún comando desde el enlace externo
        // Se pasa un arreglo completo (no un char suelto) por seguridad en caso de que
        // comunicacion_recibir() devuelva una línea entera terminada en '\0'
        memset(buf_rx, 0, sizeof(buf_rx));
        if (comunicacion_recibir(buf_rx)) {
            size_t n_rx = strlen(buf_rx);
            if (n_rx > 0) {
                xStreamBufferSend(cfg->sb_rx, buf_rx, n_rx, 0);
            }
        }
    }
}