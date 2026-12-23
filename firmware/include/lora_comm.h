#ifndef LORA_COMM_H
#define LORA_COMM_H

#include "types.h"

// Giao tiếp LoRa E32 qua UART2 (khung ASCII có checksum XOR):
// - Telemetry: $T,<node_id>,<level_cm>,<rate_cm_s>,<pump>,<alert>*<XX>\n
// - Command:   $C,<node_id>,<A|M>,<0|1>*<XX>\n
void loraInit();

bool loraSendTelemetry(const NodeTelemetry& data);
bool loraSendCommand(const PumpCommand& cmd);

bool loraReceiveTelemetry(NodeTelemetry& out);
bool loraReceiveCommand(PumpCommand& out);

#endif  // LORA_COMM_H
