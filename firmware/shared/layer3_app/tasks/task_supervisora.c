#include "FreeRTOS.h"
#include "task.h"
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include "FreeRTOS.h"
#include "task.h"
#include "stream_buffer.h"
#include "sistema_base.h"

#ifndef PERIODO_SUPERVISORA_MS
#define PERIODO_SUPERVISORA_MS   10
#endif

//Esto debería estar definido en algún lado, máximo lenght de una lína a recibir por UART
#define LINEA_RX_MAX  32U

typedef enum {
    MEF_IDLE,
    MEF_TESTING,
    MEF_READY,
    MEF_RUNNING,
    MEF_ERROR,
    MEF_PROTOTIPO
} MefState_t;

typedef enum {
    ERR_NONE,
    ERR_TEST_FAIL,
    ERR_TEST_TIMEOUT,
    ERR_ENCODER,
    ERR_MOTOR
} MefError_t;

typedef struct 
{
    float x;
    float y;
}Waypoint_t;


typedef struct {
    MefState_t estado;
    MefError_t error;
    TickType_t inicioTest;
    bool handshake;
    Waypoint_t waypoint;    //Waypoint y pondiente ahora podrían obviarse, que cuando este en ready y se haga set_waypoint, vaya directo y no lo guarde
    bool wpPendiente;
    //Estos son para el parser y OpCmd. A futuro cambiarlo
    //Recepción UART
    char linea[LINEA_RX_MAX];
    size_t idx;
    bool descartando;
}Mef_t;


/* Tipos para los comandos, cambiar a futuro */
typedef enum { OP_TEST, OP_SET_WAYPOINT, OP_STOP, OP_RESET } OpCmd_t;

typedef struct {
    OpCmd_t    cmd;
    Waypoint_t wp;                     /* solo para OP_SET_WAYPOINT */
} OpMsg_t;
/* Tipos para los comandos, cambiar a futuro */

/* Prototipos internos */

static void decir(const Sup_params_t *p,
                  const char *fmt, ...);

static void enviar_linea(const Sup_params_t *p,
                         const char *txt);

static void mef_comando(Mef_t *m,
                       const Sup_params_t *p,
                       const OpMsg_t *op);

static void mef_entrar(Mef_t *m,
                       const Sup_params_t *p,
                       MefState_t next);

static void mef_error(Mef_t *m,
                      const Sup_params_t *p,
                      MefError_t err);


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
            } else if (!m->descartando) {   //Si es muy largo el mensaje se debería descartar. 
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
//Revisar si usar eSetVaueWithOverwrite 
static void enviar_cmd (TaskHandle_t h, uint32_t cmd)
{
    if (h!= NULL){
        (void) xTaskNotify(h, cmd, eSetValueWithoutOverwrite); 
    }
}

/* Envia "# texto\n" por sb_tx. Solo si la linea entra COMPLETA: con un
 * stream buffer un envio parcial dejaria una linea cortada pegada a la
 * siguiente. Supervisora es la unica escritora, no hay carrera entre
 * consultar el espacio y escribir. */
static void enviar_linea(const Sup_params_t *p, const char *txt)
{
    if (p->sb_tx == NULL) return;

    char linea[SUP_MSG_MAX_LEN + 4]; /* "# " + texto + '\n' + '\0' */
    int n = snprintf(linea,sizeof(linea), "# %s\n", txt);
    if (n <= 0) return;
    size_t len = ((size_t)n < sizeof(linea)) ? (size_t)n : sizeof(linea) - 1u;
    linea[len - 1U] = '\n';
    
    if (xStreamBufferSpacesAvailable(p->sb_tx) >= len){
        (void)xStreamBufferSend(p->sb_tx, linea, len , 0);
    }
}

static void decir( const Sup_params_t *p, const char *fmt, ...)
{
    char txt[SUP_MSG_MAX_LEN];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(txt, sizeof(txt), fmt, ap);
    va_end(ap);
    enviar_linea(p,txt);
    
}

static void mef_entrar (Mef_t *m, const Sup_params_t *p, MefState_t next);

static void mef_error (Mef_t *m, const Sup_params_t *p , MefError_t err)
{
    m->error = err;
    mef_entrar(m, p,MEF_ERROR);
}

static void mef_entrar(Mef_t *m, Sup_params_t *p , MefState_t next)
{
    
    const TaskHandle_t hR =  p->h_task_rapida;
    const TaskHandle_t hM =  p->h_task_media;
    m->estado = next;

    switch (next){
        case MEF_IDLE:
            m->wpPendiente = false;
            m->error = ERR_NONE;
            //m->ultimoBeacon = xTaskGetTickCount(); //Sirve para que no inunde telemetry con el mensaje "Esperando cmd"
            /*STOP a ambas tareas*/
            enviar_cmd(hM,CMD_MODO_STOP);
            enviar_cmd(hR,CMD_MODO_STOP);
            //Informar en terminal
            decir(p, "IDLE. Esperando cmd");
            break;
        case MEF_TESTING:
            decir (p,"TESTING");
            break;
        case MEF_READY:
            enviar_cmd(hM, CMD_MODO_STOP);
            enviar_cmd(hR, CMD_MODO_STOP);
            //Informar en terminal
            decir(p, "READY. (SET_WAYPOINT,x,y)");
            break;
        case MEF_RUNNING:
            //Chequear waypoint y validar
            m->wpPendiente = false;
            enviar_cmd(hR, CMD_MODO_RUN);
            enviar_cmd(hM, CMD_MODO_RUN);
            //Informar por terminal
            decir(p, "RUNNING wp=%.1f,%.1f", (double)m->waypoint.x, (double)m->waypoint.y);
            
           break;
        case MEF_ERROR:
            enviar_cmd(hM, CMD_MODO_STOP);
            enviar_cmd(hR, CMD_MODO_STOP);
            //Informar por terminal
            decir(p, "ERROR code=%d. Enviar RESET", (int)m->error);
            break;
        case MEF_PROTOTIPO:
            decir(p, "Estado: PROTOTIPO");
            xTaskCreate(); //Crear Tarea a testear;
            enviar_cmd();
    }
}

static void guardar_waypoint(Mef_t *m, const Waypoint_t *wp)
{
    m->waypoint = *wp;
    m->wpPendiente = true;
}

static void mef_mensaje(Mef_t *m, const Sup_params_t *p, const Sup_msg_t *msg)
{
    switch (msg->tipo){
        case MSG_LOG_STR: {
            char txt[SUP_MSG_MAX_LEN];

            snprintf(txt, sizeof(txt), "%s", msg->payload.texto); //Asumiendo que es cadena que termina con nulo
            //memcpy(txt, msg->payload.texto, size_t(txt));  //Verificar cual es mejor
            //txt[sizeof(txt)-1U] = '\0';
            enviar_linea(p, txt);
            break;
        }

        case MSG_ERROR_CRITICO:{
            if (m->estado != MEF_ERROR && msg->payload.codigo_error != ERR_NONE){
                mef_error(m,p,(MefError_t)msg->payload.codigo_error);
            }
            break;
        }
        //Falta agregar MSG_TEST_RESULT; y MSG_WAYPOINT_REACHED
    }
}

static void procesar_cola(Mef_t *m, const Sup_params_t *p)
{
    Sup_msg_t msg;
    if (p->q_entrada == NULL) return;
    while (xQueueReceive(p->q_entrada, &msg, 0) == pdPASS){
        mef_mensaje(m,p,&msg);
    }
}

static void mef_comando (Mef_t *m, const Sup_params_t *p, const OpMsg_t *op)
{
    switch (m->estado){
        case MEF_IDLE:
            if (op->cmd == OP_TEST){
                mef_entrar(m,p,MEF_TESTING);
            }else if (op->cmd == OP_SET_WAYPOINT){
                //Pasar por Testing y guardar waypoint, implementar a futuro
                decir(p, "Comando sin efecto en IDLE");
            }else{
                //Comando sin efecto
                decir(p, "Comando sin efecto en IDLE");
            }
            break;
        case MEF_TESTING:
            if (op->cmd == OP_STOP){
                //Poder parar TEST
                decir(p, "Ocupado: TESTING");
            }else {
                //Comando sin efecto
                decir(p, "Ocupado: TESTING");
            }
            break;
        case MEF_READY:
            if (op->cmd == OP_SET_WAYPOINT){
                guardar_waypoint(m, &op->wp);
                mef_entrar(m,p,MEF_RUNNING);
            } else if (op->cmd == OP_TEST){
                mef_entrar (m,p,MEF_TESTING);
            } else if (op->cmd == OP_T_ENCODER){
                mef_entrar(m, p, MEF_RUNNING);
            }else {
                //Ya esta en READY, esperando un comando valido
                decir(p, "Ya en READY");
            }
            break;
        case MEF_RUNNING:
            if (op->cmd == OP_STOP){
                mef_entrar(m,p,MEF_READY);
            }else {
                //RUNNING, enviar STOP
            }
            break;
        case MEF_ERROR:
            if (op->cmd == OP_RESET){
                mef_entrar(m,p,MEF_IDLE);
            }else{
                //Error, resetear
            }
            break;
    }
}

//Chequeos periódicos (handshake, tests, etc), se puede obviar ahora
static void mef_periodico( Mef_t *m)
{
    const TickType_t ahora = xTaskGetTickCount();


}



void taskSupervisora(void *pvParameters)
{
    const Sup_params_t *p = (const Sup_params_t *)pvParameters;
    if (p == NULL){
        vTaskDelete(NULL);
    }
    s_cfg = p;

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_SUPERVISORA_MS);


    //Inicializar MEF
    Mef_t mef;
    memset(&mef, 0, sizeof(mef));
    mef_entrar(&mef, p, MEF_PROTOTIPO);

    for (;;)
    {
        vTaskDelayUntil(&xLastWakeTime, xPeriodo);
        
        procesar_cola(&mef, p); //Mensajes de q_entrada 
        procesar_rx(&mef, p); //Procesar comandos 
        //mef_periodico(&mef, p);  //Chequea test incompletos y handshake, se puede obviar

    }
}