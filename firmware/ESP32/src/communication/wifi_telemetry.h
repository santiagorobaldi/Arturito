#ifndef WIFI_TELEMETRY_H
#define WIFI_TELEMETRY_H

#include <stddef.h>

bool wifi_telemetry_start(void);
void wifi_telemetry_poll(void);
bool wifi_telemetry_send_line(const char *line);
bool wifi_telemetry_receive_line(char *line, size_t capacity);
int wifi_telemetry_read_byte(void);

#endif
