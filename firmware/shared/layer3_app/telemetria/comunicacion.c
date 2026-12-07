
#include "comunicacion.h"
#include "hal_telemetry.h"

#include <stddef.h>

bool comunicacion_inicializar(void)
{
    return hal_telemetry_init();
}

bool comunicacion_enviar(const char *mensaje)
{
    if (mensaje == NULL) {
        return false;
    }

    return hal_telemetry_send_line(mensaje);
}
