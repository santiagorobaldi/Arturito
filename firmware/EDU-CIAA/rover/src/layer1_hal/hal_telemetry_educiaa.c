#include "hal_telemetry.h"
#include "educiaa_board_config.h"
#include "sapi.h"
#include <string.h>

bool hal_telemetry_init(void)
{
    uartConfig(BOARD_TELEMETRY_UART, BOARD_TELEMETRY_UART_BAUD);
    return true;
}

void hal_telemetry_update(void)
{
    /* El envio por UART no necesita tareas periodicas. */
}

bool hal_telemetry_send_line(const char *line)
{
    if (line == NULL)
    {
        return false;
    }
    uartWriteString(BOARD_TELEMETRY_UART, line);
    uartWriteString(BOARD_TELEMETRY_UART, "\n");
    return true;
}

bool hal_telemetry_receive_line(char *line, size_t capacity)
{
    static char recibidos[241];
    static size_t longitud;
    static bool descartando;
    uint8_t byte;

    while (uartReadByte(BOARD_TELEMETRY_UART, &byte))
    {
        if (byte == '\n')
        {
            if (!descartando && longitud > 0 && longitud < capacity)
            {
                recibidos[longitud] = '\0';
                memcpy(line, recibidos, longitud + 1U);
                longitud = 0;
                return true;
            }
            longitud = 0;
            descartando = false;
        }
        else if (byte != '\r' && !descartando)
        {
            if (longitud < sizeof(recibidos) - 1U)
            {
                recibidos[longitud++] = (char)byte;
            }
            else
            {
                descartando = true;
            }
        }
    }
    return false;
}

void hal_telemetry_write(const char *line)
{
    uartWriteString(UART_USB, line);
    uartWriteString(UART_USB, "\r\n");
}