#include "task.h"
#include "FreeRTOS.h"
#include "driver_encoder.h"
#include "bloque_cinematica.h"
#include "bloque_traccion.h"
#include "tasks_compartido.h"


void taskRapida(void *pvParameters)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_RAPIDA_MS);

    uint32_t notif_bits = 0;
    bool modo_activo = false; 

    Velocidad_ruedas vel_ref = {0.0f, 0.0f};
    Velocidad_ruedas vel_act = {0.0f, 0.0f};
    Pose_t pose_actual = {0.0f, 0.0f, 0.0f};
    uint8_t contador_tel = 0;

    // Asegurar motores frenados al arrancar
    traccion_frenar();

    // 3. Bucle infinito del lazo de tiempo real
    for (;;)
    {
        // Espera exacta hasta el próximo tick (10 ms sin deriva)
        vTaskDelayUntil(&xLastWakeTime, xPeriodo);

        // A. Revisar si taskSupervisora mandó cambio de modo (no bloqueante: 0 ticks)
        if (xTaskNotifyWait(0x00, 0xFFFFFFFFUL, &notif_bits, 0) == pdTRUE) {
            if (notif_bits & CMD_MODO_STOP) {
                modo_activo = false;
                vel_ref = (Velocidad_ruedas){0.0f, 0.0f};
                traccion_frenar();
            }
            if (notif_bits & CMD_MODO_RUN) {
                traccion_control_reset(); // Limpia integradores antes de arrancar
                modo_activo = true;
            }
        }

        // B. Leer encoders y actualizar odometría (siempre activo, incluso frenado)
        // vel_act = encoder_leer_velocidades(DT_RAPIDA_S);
        // pose_actual = odometria_actualizar(vel_act, DT_RAPIDA_S);

        // Publicar última Pose en la cola de longitud 1 (pisa el dato viejo)
        xQueueOverwrite(cfg->q_pose, &pose_actual);

        // C. Ejecutar lazo de control o mantener freno
        if (modo_activo) {
            // Leer última velocidad de referencia sin vaciar la cola (xQueuePeek)
            // Si taskMedia aún no escribió nada, mantiene vel_ref en {0, 0}
            xQueuePeek(cfg->q_vel_ref, &vel_ref, 0);

            // Llamada a tu bloque de tracción
            traccion_control_update(vel_act, vel_ref, DT_RAPIDA_S);
        } else {
            traccion_frenar();
        }

        // D. Enviar paquete de telemetría cada 100 ms al MessageBuffer (sin bloquear)
        if (++contador_tel >= DIVISOR_TELEMETRIA) {
            contador_tel = 0;

            Trama_telemetria_t trama = {
                .header = 0xAA,
                .pose = pose_actual,
                .vel_actual = vel_act
            };

            // xTicksToWait = 0: si el buffer está lleno, descarta la trama para no frenar el control
            xMessageBufferSend(cfg->mb_tx_tel, &trama, sizeof(trama), 0);
        }
    }
}
