#include "sistema_general.h"
#include "task_rapida.c"
#include "task_media.c"

static Rap_params_t rap_params = {0};
static Med_params_t med_params = {0};

bool sistema_general_init(void)
{
    if (!comunicacion_inicializar()) {
        return false;
    }

    rap_params.q_vel_ref = xQueueCreate(1, sizeof(Velocidad_ruedas));
    rap_params.q_pos = xQueueCreate(1, sizeof(Posicion));

    if (rap_params.q_vel_ref == NULL || rap_params.q_pos == NULL) {
        return false;
    }

    med_params.q_vel_ref = rap_params.q_vel_ref;
    med_params.q_pos = rap_params.q_pos;

    BaseType_t ok_sup = xTaskCreate(
        taskRapida,
        "Rapida",
        256,
        &rap_params,
        4,
        NULL
    );

    
    BaseType_t ok_tel = xTaskCreate(
        taskMedia,
        "Media",
        256,
        &med_params,
        3,
        NULL
    );

    return (ok_sup == pdPASS) && (ok_tel == pdPASS);
}
