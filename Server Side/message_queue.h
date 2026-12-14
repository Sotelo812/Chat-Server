// prevent the header from being included more than once
#ifndef MESSAGE_QUEUE_H
#define MESSAGE_QUEUE_H

// include necessary headers
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// include the header for messages
#include "message.h"

// struct holds a message and a pointer to the next element
typedef struct message_queue_element
{
    // stores the message in the element
    Message message;
    // points to the next element in the queue
    struct message_queue_element* next;
} MessageQueueElement;

// struct holds the message queue information
typedef struct
{
    // mutex used to protect the queue
    pthread_mutex_t mutex;
    // condition variable used to wait for available messages
    pthread_cond_t item_available;
    // points to the first element in the queue
    MessageQueueElement* first;
    // points to the last element in the queue
    MessageQueueElement* last;
    // keeps track of whether the queue is closed
    bool closed;
} MessageQueue;

// initialize the message queue
void message_queue_init(MessageQueue* queue);
// add a message to the queue
void message_queue_put(MessageQueue* queue, const Message* message);
// get the first message from the queue
bool message_queue_get(MessageQueue* queue, Message* message);
// get a message without waiting for new messages
bool message_queue_try_get(MessageQueue* queue, Message* message);
// close the queue and optionally discard remaining messages
void message_queue_close(MessageQueue* queue, bool discard);
// destroy the message queue
void message_queue_destroy(MessageQueue* queue);

#endif
