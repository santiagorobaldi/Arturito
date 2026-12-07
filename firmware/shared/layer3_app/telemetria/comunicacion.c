#include "comunicacion.h"
#include "hal_telemetry.h"

bool comunicacion_inicializar(void)
{
    return hal_telemetry_init();
}

bool comunicacion_enviar(const char *mensaje)
{
    return hal_telemetry_send_line(mensaje);
}

bool comunicacion_recibir(char *mensaje, size_t capacidad)
{
    return hal_telemetry_receive_line(mensaje, capacidad);
}
