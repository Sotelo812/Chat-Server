#ifndef RECEIVER_HANDLER_H
#define RECEIVER_HANDLER_H
#include "message.h"
void* receive_from_server(void* arg);
void display_message(const Message* message);
#endif
