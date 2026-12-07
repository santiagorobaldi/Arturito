DEFINES += BOARD_EDUCIAA
USE_FREERTOS=y
FREERTOS_HEAP_TYPE=4

INCLUDES += -Irover/config
INCLUDES += -I../shared/layer1_hal
INCLUDES += -I../shared/layer3_app
INCLUDES += -I../shared/layer3_app/telemetria

SRC += ../shared/layer3_app/main.c
SRC += ../shared/layer3_app/telemetria/comunicacion.c
SRC += ../shared/layer3_app/telemetria/protocolo.c
SRC += rover/src/layer1_hal/hal_telemetry_educiaa.c
