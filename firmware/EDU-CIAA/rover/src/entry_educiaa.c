#include "sapi.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

int main(void)
{
    boardConfig();
    uartConfig(UART_USB, 115200);
    app_init();
    vTaskStartScheduler();
    for (;;)
    {
    }
}