// call to header
#include "message_queue.h"

// initialize the message queue
void message_queue_init(MessageQueue* queue)
{
    // initialize all to zero in the queue structure
    memset(queue, 0, sizeof(*queue));

    // initialize the mutex to protect the queue
    pthread_mutex_init(&queue->mutex, NULL);
    // initialize the condition variable for available messages
    pthread_cond_init(&queue->item_available, NULL);
}


// add a message to the queue
void message_queue_put(MessageQueue* queue, const Message* message)
{
    // lock the mutex before accessing the queue
    pthread_mutex_lock(&queue->mutex);

    // check if the queue is closed
    if (queue->closed)
    {
        // unlock the mutex before returning
        pthread_mutex_unlock(&queue->mutex);
        return;
    }

    // allocate memory for the new queue element
    MessageQueueElement* element = malloc(sizeof(*element));
    // check if allocating memory for the new element failed
    if (element == NULL)
    {
        // unlock the mutex before returning
        pthread_mutex_unlock(&queue->mutex);
        return;
    }
    // copy the message into the new element
    element->message = *message;
    // set the next element to NULL since this will be the last
    element->next = NULL;

    // check if there are already elements in the queue
    if (queue->last)
    {
        // link the new element to the end of the queue
        queue->last->next = element;
    }
    else
    {
        // if the queue is empty, set the new element as the first
        queue->first = element;
    }

    // update the last element in the queue
    queue->last = element;

    // signal a waiting thread that a message is available
    pthread_cond_signal(&queue->item_available);
    // unlock the mutex since we are done with the queue
    pthread_mutex_unlock(&queue->mutex);
}


// get the first message from the queue
bool message_queue_get(MessageQueue* queue, Message* message)
{
    // lock the mutex before accessing the queue
    pthread_mutex_lock(&queue->mutex);

    // wait while the queue is empty and still open
    while (queue->first == NULL && !queue->closed)
    {
        // wait for a message to become available
        pthread_cond_wait(&queue->item_available, &queue->mutex);
    }

    // check if the queue is empty after waiting
    if (queue->first == NULL)
    {
        // unlock the mutex before returning
        pthread_mutex_unlock(&queue->mutex);

        // return false since there is no message to get
        return false;
    }

    // store the first element to be removed
    MessageQueueElement* removed = queue->first;
    // copy the message from the first element
    *message = removed->message;
    // move the first pointer to the next element
    queue->first = removed->next;

    // check if the queue is now empty
    if (queue->first == NULL)
    {
        // set the last pointer to NULL since the queue is empty
        queue->last = NULL;
    }

    // unlock the mutex since we are done with the queue
    pthread_mutex_unlock(&queue->mutex);

    // free the memory of the removed element
    free(removed);

    // return true since a message was retrieved
    return true;
}


// get the first message without waiting for an item
bool message_queue_try_get(MessageQueue* queue, Message* message)
{
    // lock the mutex before accessing the queue
    pthread_mutex_lock(&queue->mutex);

    // check if the queue is empty 
    if (queue->first == NULL)
    {
        // unlock the mutex before returning
        pthread_mutex_unlock(&queue->mutex);

        // return false since there is no message to get
        return false;
    }

    // store the first element to be removed
    MessageQueueElement* removed = queue->first;
    // copy the message from the first element
    *message = removed->message;
    // move the first pointer to the next element
    queue->first = removed->next;

    // check if the queue is now empty
    if (queue->first == NULL)
    {
        // set the last pointer to NULL since the queue is empty
        queue->last = NULL;
    }

    // unlock the mutex since we are done with the queue
    pthread_mutex_unlock(&queue->mutex);

    // free the memory of the removed element
    free(removed);

    // return true since a message was retrieved
    return true;
}


// close the queue and optionally discard remaining messages
void message_queue_close(MessageQueue* queue, bool discard)
{
    // lock the mutex before closing the queue
    pthread_mutex_lock(&queue->mutex);
    // mark the queue as closed
    queue->closed = true;

    // check if the remaining messages should be discarded
    if (discard)
    {
        // iterate through the remaining elements in the queue
        while (queue->first)
        {
            // store the first element to be removed
            MessageQueueElement* removed = queue->first;
            // move the first pointer to the next element
            queue->first = removed->next;
            // free the memory of the removed element
            free(removed);
        }

        // set the last pointer to NULL since the queue is empty
        queue->last = NULL;
    }

    // wake up all threads waiting for a message
    pthread_cond_broadcast(&queue->item_available);
    // unlock the mutex since we are done with the queue
    pthread_mutex_unlock(&queue->mutex);
}


// destroy the message queue
void message_queue_destroy(MessageQueue* queue)
{
    // close the queue and discard all remaining messages
    message_queue_close(queue, true);
    // destroy the condition variable
    pthread_cond_destroy(&queue->item_available);
    // destroy the mutex
    pthread_mutex_destroy(&queue->mutex);
}
