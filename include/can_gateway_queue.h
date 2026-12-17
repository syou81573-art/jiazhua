#ifndef CAN_GATEWAY_QUEUE_H
#define CAN_GATEWAY_QUEUE_H
#include <stdint.h>
#define GATEWAY_QUEUE_SIZE 32u
#define GATEWAY_EXT 1u
#define GATEWAY_FD 2u
#define GATEWAY_BRS 4u
typedef struct {
    uint32_t id;
    uint8_t dlc, flags;
    uint8_t data[64];
} gateway_frame_t;
typedef struct {
    gateway_frame_t frame;
    uint64_t received;
} gateway_entry_t;
typedef struct {
    gateway_entry_t entries[GATEWAY_QUEUE_SIZE];
    unsigned head, tail, count;
} gateway_queue_t;
unsigned gateway_length(unsigned dlc);
/* 0 accepted, -1 malformed, -2 full. Rejected writes leave the queue intact. */
int gateway_push(gateway_queue_t *queue, const gateway_frame_t *frame, uint64_t now);
gateway_entry_t *gateway_front(gateway_queue_t *queue);
void gateway_pop(gateway_queue_t *queue);
unsigned gateway_expire(gateway_queue_t *queue, uint64_t now, uint64_t max_age);
#endif
