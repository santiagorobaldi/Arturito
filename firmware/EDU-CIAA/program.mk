# El modo se elige con APP_MODE; por defecto queda activa la prueba del reloj.
PROGRAM_PATH =
PROGRAM_NAME = rover

# Elegir con `make APP_MODE=clock_test`, `make APP_MODE=tof_test` o `make APP_MODE=rover`.
APP_MODE ?= clock_test

ifeq ($(APP_MODE),clock_test)
# La configuracion del rover selecciona el adaptador y las fuentes del test.
else ifeq ($(APP_MODE),tof_test)
# La configuracion del rover selecciona el adaptador y las fuentes del ToF.
else ifeq ($(APP_MODE),telemetry_test)
# La configuracion del rover selecciona el ensayo de telemetria por UART.
else ifeq ($(APP_MODE),imu_test)
# La configuracion del rover selecciona el ensayo de angulo por telemetria.
else ifeq ($(APP_MODE),rover)
# La configuracion del rover selecciona las fuentes de la aplicacion.
else ifeq ($(APP_MODE),encoder_test)
# La configuracion del rover selecciona las fuentes del test de encoders.
else ifeq ($(APP_MODE),motor_square_test)
else ifeq ($(APP_MODE),motor_pwm_test)
else ifeq ($(APP_MODE),motor_encoder_test)
# La configuracion del rover selecciona motores y encoders.
else ifeq ($(APP_MODE),freertos_test)
# La configuracion del rover selecciona el test minimo de FreeRTOS.
else ifeq ($(APP_MODE),freertos_telemetria_test)
# La configuracion del rover selecciona la prueba TX de telemetria con FreeRTOS.
else
$(error APP_MODE debe ser clock_test, tof_test, telemetry_test, imu_test, encoder_test, motor_square_test, motor_pwm_test, motor_encoder_test, freertos_test, freertos_telemetria_test o rover)
endif
