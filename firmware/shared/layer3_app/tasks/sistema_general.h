#ifndef SISTEMA_BASE_H
#define SISTEMA_BASE_H

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "message_buffer.h"
#include <stdint.h>
#include <stdbool.h>
#include "bloque_cinematica.h"

// Comandos enviados por taskSupervisora hacia tareas de control/test vía xTaskNotify
#define CMD_MODO_STOP   (1UL << 0)
#define CMD_MODO_RUN    (1UL << 1)
#define CMD_SHUTDOWN    (1UL << 2)

typedef struct {
    QueueHandle_t q_vel_ref;
    QueueHandle_t q_pose;
} Rap_params_t;

typedef struct {
    QueueHandle_t q_vel_ref;
    QueueHandle_t q_pose;
} Med_params_t;


// Inicializa colas/buffers base e instancia taskSupervisora y taskTelemetria
bool sistema_general_init(void);

#endif