#include "can_gateway_queue.h"
#include <string.h>
unsigned gateway_length(unsigned dlc)
{
    static const uint8_t lengths[16] = {0,1,2,3,4,5,6,7,8,12,16,20,24,32,48,64};
    return dlc < 16 ? lengths[dlc] : 0;
}
int gateway_push(gateway_queue_t *q, const gateway_frame_t *f, uint64_t now)
{
    if (!q || !f || f->dlc > 15 || (f->flags & ~7u) ||
        f->id > ((f->flags & GATEWAY_EXT) ? 0x1fffffffu : 0x7ffu) ||
        (!(f->flags & GATEWAY_FD) && (f->dlc > 8 || (f->flags & GATEWAY_BRS)))) return -1;
    if (q->count == GATEWAY_QUEUE_SIZE) return -2;
    q->entries[q->head].frame = *f;
    q->entries[q->head].received = now;
    q->head = (q->head + 1u) % GATEWAY_QUEUE_SIZE;
    ++q->count;
    return 0;
}
gateway_entry_t *gateway_front(gateway_queue_t *q) { return q->count ? &q->entries[q->tail] : 0; }
void gateway_pop(gateway_queue_t *q)
{
    if (q->count) { q->tail = (q->tail + 1u) % GATEWAY_QUEUE_SIZE; --q->count; }
}
unsigned gateway_expire(gateway_queue_t *q, uint64_t now, uint64_t max_age)
{
    unsigned removed = 0;
    while (q->count && now - q->entries[q->tail].received >= max_age) {
        gateway_pop(q); ++removed;
    }
    return removed;
}
