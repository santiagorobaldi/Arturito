#include "task.h"
#include "FreeRTOS.h"
#include 

typedef enum {
    MEF_IDLE,
    MEF_TESTING,
    MEF_READY,
    MEF_RUNNING,
    MEF_ERROR
} MefState_t;

typedef enum {
    ERR_NONE,
    ERR_TEST_FAIL,
    ERR_TEST_TIMEOUT,
    ERR_ENCODER,
    ERR_MOTOR
} MefError_t;

typedef struct {
    MefState_t estado;
    MefError_t error;
    
}

static void mef_periodico( Mef_t)

void taskSupervisora(void *pvParameters)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_SUPERVISORA_MS);


}