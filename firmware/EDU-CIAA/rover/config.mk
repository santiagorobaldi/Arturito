DEFINES += BOARD_EDUCIAA
USE_FREERTOS=y
FREERTOS_HEAP_TYPE=4

INCLUDES += -Irover/config
INCLUDES += -I../shared/layer1_hal
INCLUDES += -I../shared/layer2_drivers
INCLUDES += -I../shared/libs/as5600/source
INCLUDES += -I../shared/layer3_app
INCLUDES += -I../shared/layer3_app/telemetria
INCLUDES += -I../shared/layer3_app/tasks
INCLUDES += -I../shared/layer3_app/cinematica
INCLUDES += -I../shared/layer3_app/estimacion_posicion

SRC += ../shared/layer3_app/tasks/main.c
SRC += ../shared/layer3_app/tasks/sistema_base.c
SRC += ../shared/layer3_app/cinematica/bloque_cinematica.c
SRC += ../shared/layer3_app/estimacion_posicion/pose.c
SRC += ../shared/layer2_drivers/driver_encoder.c
SRC += ../shared/layer2_drivers/driver_drv8833.c
SRC += ../shared/libs/as5600/source/driver_as5600.c
SRC += ../shared/layer3_app/telemetria/comunicacion.c
SRC += ../shared/layer3_app/telemetria/protocolo.c
SRC += rover/src/layer1_hal/hal_telemetry_educiaa.c
SRC += rover/src/layer1_hal/hal_i2c_educiaa.c
SRC += rover/src/layer1_hal/hal_time_educiaa.c
SRC += rover/src/layer1_hal/hal_pwm_educiaa.c
