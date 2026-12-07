#ifndef WIFI_TELEMETRY_H
#define WIFI_TELEMETRY_H

bool wifi_telemetry_start(void);
void wifi_telemetry_poll(void);
bool wifi_telemetry_send_line(const char *line);
int wifi_telemetry_read_byte(void);

#endif
