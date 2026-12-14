#ifndef LORA_COMM_H
#define LORA_COMM_H

#include "types.h"

void loraInit();

bool loraSendTelemetry(const NodeTelemetry& data);
bool loraSendCommand(const PumpCommand& cmd);

bool loraReceiveTelemetry(NodeTelemetry& out);
bool loraReceiveCommand(PumpCommand& out);

#endif  // LORA_COMM_H
