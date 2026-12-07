<<<<<<< HEAD
#include "task.h"
#include "FreeRTOS.h"
#include <string.h>
#include "sistema_base.h"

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
    TickType_t inicioTest;
    
}Mef_t;




/* Tipos para los comandos, cambiar a futuro */
typedef enum { OP_TEST, OP_SET_WAYPOINT, OP_STOP, OP_RESET } OpCmd_t;

typedef struct {
    OpCmd_t    cmd;
    Waypoint_t wp;                     /* solo para OP_SET_WAYPOINT */
} OpMsg_t;
/* Tipos para los comandos, cambiar a futuro */


//Comandos de operador, parseo y reensamblado de lineas
//------------------------------------------------------------------

static bool parsear_linea(const char *linea, OpMsg_t *op)
{
    memset(op, 0, sizeof(*op));

    if (strcmp(linea, "TEST")  == 0) { op->cmd = OP_TEST;  return true; }
    if (strcmp(linea, "STOP")  == 0) { op->cmd = OP_STOP;  return true; }
    if (strcmp(linea, "RESET") == 0) { op->cmd = OP_RESET; return true; }

    /* SET_WAYPOINT,x,y   (cm, marco global) */
    if (strncmp(linea, "SET_WAYPOINT,", 13) == 0) {
        char *fin;
        op->wp.x = strtof(linea + 13, &fin);
        if (*fin != ',') return false;
        op->wp.y = strtof(fin + 1, &fin);
        if (*fin != '\0') return false;
        if (!isfinite(op->wp.x) || !isfinite(op->wp.y)) return false;
        op->cmd = OP_SET_WAYPOINT;
        return true;
    }
    return false;
}

static void linea_completa(Mef_t *m, const Sup_params_t *p)
{
    OpMsg_t op;
    m->linea[m->idx] = '\0';

    if (parsear_linea(m->linea, &op)) {
        m->handshake = true;        /* cualquier comando valido prueba el enlace */
        mef_comando(m, p, &op);
    } else {
        decir(p, "ERR FORMATO");
    }
}

static void procesar_rx(Mef_t *m, const Sup_params_t *p)
{
    uint8_t chunk[16];
    size_t n;

    if (p->sb_rx == NULL) return;

    while ((n = xStreamBufferReceive(p->sb_rx, chunk, sizeof(chunk), 0)) > 0U) {
        for (size_t i = 0; i < n; ++i) {
            const char c = (char)chunk[i];
            if (c == '\r') continue;
            if (c == '\n') {
                if (!m->descartando && m->idx > 0U) {
                    linea_completa(m, p);
                }
                m->idx = 0;
                m->descartando = false;
            } else if (!m->descartando) {
                if (m->idx < LINEA_RX_MAX - 1U) {
                    m->linea[m->idx++] = c;
                } else {
                    m->descartando = true;
                }
            }
        }
    }
}

//------------------------------------------------------------------


/* Sobreescribe el valor anterior. 
Si envía CMD_MODO_RUN y luego CMD_MODO_STOP, la tarea destino lee CMD_MODO_STOP */
static void enviar_cmd (TaskHandle_t h, uint32_t cmd)
{
    if (h!= NULL){
        (void) xTaskNotify(h, cmd, eSetValueWithoutOverwrite); 
    }
}

static void mef_entrar (Mef_t *m, , MefState_t next);

static void mef_error (Mef_t *m , MefError_t err)
{
    m->error = err;
    mef_entrar(m, ,MEF_ERROR);
}

static void mef_entrar(Mef_t *m, Sup_params_t *p , MefState_t next)
{
    
    const TaskHandle_t hR =  p->h_task_rapida;
    const TaskHandle_t hM =  p->h_task_media;
    m->estado = next;

    switch (next){
        case MEF_IDLE:
            m->error = ERR_NONE;
            /*STOP a ambas tareas*/
            enviar_cmd(hM,CMD_MODO_STOP);
            enviar_cmd(hR,CMD_MODO_STOP);
            //Informar en terminal
            break;
        case MEF_TESTING:
            
            break;
        case MEF_READY:
            enviar_cmd(hM, CMD_MODO_STOP);
            enviar_cmd(hR, CMD_MODO_STOP);
            //Informar en terminal
            break;
        case MEF_RUNNING:
            //Chequear waypoint y validar
            enviar_cmd(hR, CMD_MODO_RUN);
            enviar_cmd(hM, CMD_MODO_RUN);
            //Informar por terminal
            break;
        case MEF_ERROR:
            enviar_cmd(hM, CMD_MODO_STOP);
            enviar_cmd(hR, CMD_MODO_STOP);
            //Informar por terminal
            break;
    }
}

static void mef_comando (Mef_t *m, const Sup_params_t *p, const OpMsg_t *op)
{
    switch (m->estado){
        
    }
}

static void mef_periodico( Mef_t *m, )
{
    const TickType_t ahora = xTaskGetTickCount();


}



void taskSupervisora(void *pvParameters)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_SUPERVISORA_MS);

    Mef_t mef;
    memset(&mef, 0, sizeof(mef));
    mef_entrar(&mef, , MEF_IDLE);

    for (;;)
    {
        vTaskDelayUntil(&xLastWakeTime, xPeriodo);
        
        procesar_rx(&mef, p); //Procesar comandos
        mef_periodico(&mef, p);// Actualizar

    }
=======

void taskSupersivosrasar(pvParaemetesda)
{
    geticktica
>>>>>>> b85958b7150e2aac0e5e22b051e648e96c74b656
}