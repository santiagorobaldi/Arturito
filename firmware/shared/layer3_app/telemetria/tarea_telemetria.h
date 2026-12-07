#ifndef TAREA_TELEMETRIA_H
#define TAREA_TELEMETRIA_H

#include "FreeRTOS.h"
#include "message_buffer.h"

#include <stdbool.h>

#define TELEMETRIA_BUFFER_TX_BYTES       1024U
#define TELEMETRIA_MAX_CARACTERES        240U
#define TELEMETRIA_BUFFER_MENSAJE_BYTES  (TELEMETRIA_MAX_CARACTERES + 1U)

void tarea_telemetria(void *parametro);
bool tarea_telemetria_publicar(
    MessageBufferHandle_t buffer_tx,
    const char *mensaje
);

#endif
