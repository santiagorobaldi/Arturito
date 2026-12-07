
#include "tarea_telemetria.h"
#include "comunicacion.h"

#include <stddef.h>

/* Publica un mensaje en el MessageBuffer sin bloquear. */
bool tarea_telemetria_publicar(
    MessageBufferHandle_t buffer_tx,
    const char *mensaje)
{
    if (buffer_tx == NULL || mensaje == NULL) {
        return false;
    }

    size_t longitud = 0U;

    while (longitud <= TELEMETRIA_MAX_CARACTERES &&
           mensaje[longitud] != '\0') {
        ++longitud;
    }

    if (longitud > TELEMETRIA_MAX_CARACTERES) {
        return false;
    }

    return xMessageBufferSend(
        buffer_tx,
        mensaje,
        longitud + 1U,
        0U
    ) == longitud + 1U;
}

/* Consume mensajes del MessageBuffer y los transmite. */
void tarea_telemetria(void *parametro)
{
    MessageBufferHandle_t buffer_tx = (MessageBufferHandle_t)parametro;
    char mensaje[TELEMETRIA_BUFFER_MENSAJE_BYTES];

    for (;;) {
        size_t longitud = xMessageBufferReceive(
            buffer_tx,
            mensaje,
            sizeof(mensaje),
            portMAX_DELAY
        );

        if (longitud > 0U && mensaje[longitud - 1U] == '\0') {
            comunicacion_enviar(mensaje);
        }
    }
}
