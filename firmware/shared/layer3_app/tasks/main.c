#include "sistema_base.h"
#include "bloque_traccion.h"
#include "driver_encoder.h"
#include "hal_i2c.h"
#include "hal_telemetry.h"
#include "hal_time.h"
#include "task_pid_escalon.h"

void app_init(void)
{
    if (!traccion_init()) {
        hal_telemetry_write("Error init traccion/DRV8833");
        return;
    }
    if (!hal_i2c_init(HAL_I2C_BUS_A) || !hal_i2c_init(HAL_I2C_BUS_B)) {
        hal_telemetry_write("Error init buses I2C");
        return;
    }
    if (encoder_init(ENC_IZQ) != ENCODER_OK ||
        encoder_init(ENC_DER) != ENCODER_OK) {
        hal_telemetry_write("Error init encoders");
        return;
    }
    if (!hal_time_init()) {
        hal_telemetry_write("Error init reloj de alta resolucion");
        return;
    }

    TaskHandle_t h_rapida = NULL;
    if (xTaskCreate(taskPIDEscalon, "Rapida", 512, NULL, 3, &h_rapida) != pdPASS) {
        hal_telemetry_write("Error al crear tarea Rapida");
        return;
    }

    sistema_base_registrar_control(h_rapida, NULL, NULL);
    if (!sistema_base_init()) {
        sistema_base_registrar_control(NULL, NULL, NULL);
        vTaskDelete(h_rapida);
        hal_telemetry_write("Error init sistema base");
    }
}

void app_update(void)
{
#ifdef BOARD_ESP32
    vTaskDelay(pdMS_TO_TICKS(100));
#endif
}
