#ifndef FLOOD_GATEWAY_MQTT_CLIENT_H
#define FLOOD_GATEWAY_MQTT_CLIENT_H

#include "types.h"

using MqttCommandCallback = void (*)(const PumpCommand& cmd);

void mqttInit(MqttCommandCallback onCommand);
void mqttLoop();
bool mqttIsConnected();

bool mqttPublishTelemetry(const NodeTelemetry& data);
bool mqttPublishNodeStatus(const char* nodeId, bool online);

#endif  // FLOOD_GATEWAY_MQTT_CLIENT_H
