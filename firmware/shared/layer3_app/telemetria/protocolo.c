#include "protocolo.h"
#include <string.h>

bool protocolo_es_test(const char *mensaje)
{
    return strcmp(mensaje, "TEST") == 0;
}
