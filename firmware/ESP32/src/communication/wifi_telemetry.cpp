#include "wifi_telemetry.h"
#include <Arduino.h>
#include <WiFi.h>
#include <string.h>

static WiFiServer server(3333);
static WiFiClient client;
static char recibidos[241];
static size_t longitud_rx = 0;
static bool descartando_rx = false;

bool wifi_telemetry_start(void)
{
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP("Arturito", "arturito123")) {
        Serial.println("ERROR: no se pudo crear la red Arturito.");
        return false;
    }
    server.begin();
    Serial.print("WiFi Arturito | IP: ");
    Serial.print(WiFi.softAPIP());
    Serial.println(" | TCP: 3333");
    return true;
}

void wifi_telemetry_poll(void)
{
    if (!client.connected()) {
        client.stop();
        longitud_rx = 0;
        descartando_rx = false;
        client = server.available();
        if (client) {
            Serial.println("Cliente TCP conectado.");
        }
    }
}

bool wifi_telemetry_send_line(const char *line)
{
    if (line == nullptr || !client.connected()) {
        return false;
    }
    const size_t length = strlen(line);
    if (client.write((const uint8_t *)line, length) != length ||
        client.write('\n') != 1U) {
        client.stop();
        return false;
    }
    return true;
}

int wifi_telemetry_read_byte(void)
{
    return client.connected() && client.available() ? client.read() : -1;
}

bool wifi_telemetry_receive_line(char *line, size_t capacity)
{
    if (line == nullptr || capacity == 0) return false;

    wifi_telemetry_poll();
    int byte;
    while ((byte = wifi_telemetry_read_byte()) >= 0) {
        if (byte == '\n') {
            if (!descartando_rx && longitud_rx > 0 && longitud_rx < capacity) {
                recibidos[longitud_rx] = '\0';
                memcpy(line, recibidos, longitud_rx + 1U);
                longitud_rx = 0;
                return true;
            }
            longitud_rx = 0;
            descartando_rx = false;
        } else if (byte != '\r' && !descartando_rx) {
            if (longitud_rx < sizeof(recibidos) - 1U) {
                recibidos[longitud_rx++] = (char)byte;
            } else {
                descartando_rx = true;
            }
        }
    }
    return false;
}
