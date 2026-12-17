#include "can_gateway_queue.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static gateway_queue_t a, b;
    gateway_frame_t f = {0};
    unsigned dlc, i;
    f.id = 0x11101;
    f.flags = GATEWAY_EXT | GATEWAY_FD;
    for (i = 0; i < 64; ++i) f.data[i] = (uint8_t)(i ^ 0xa5);
    for (dlc = 0; dlc < 16; ++dlc) {
        f.dlc = (uint8_t)dlc;
        assert(!gateway_push(&a, &f, dlc));
        assert(!memcmp(&gateway_front(&a)->frame, &f, sizeof(f)));
        assert(b.count == 0);
        gateway_pop(&a);
    }
    assert(gateway_length(9) == 12 && gateway_length(13) == 32);
    assert(gateway_length(14) == 48 && gateway_length(15) == 64);
    f.flags |= GATEWAY_BRS;
    for (i = 0; i < GATEWAY_QUEUE_SIZE; ++i) {
        f.id = 0x10000 + i;
        assert(!gateway_push(&a, &f, 100 + i));
    }
    assert(gateway_push(&a, &f, 500) == -2);
    for (i = 0; i < GATEWAY_QUEUE_SIZE; ++i) {
        assert(gateway_front(&a)->frame.id == 0x10000 + i);
        assert(gateway_front(&a)->received == 100 + i);
        gateway_pop(&a);
    }
    assert(!gateway_front(&a));
    f.flags = 0; f.id = 0x123; f.dlc = 8;
    assert(!gateway_push(&a, &f, 1000));
    assert(!gateway_push(&b, &f, 1010));
    assert(gateway_expire(&a, 1019, 20) == 0);
    assert(gateway_expire(&a, 1020, 20) == 1);
    assert(gateway_expire(&b, 1020, 20) == 0);
    assert(gateway_expire(&b, 1030, 20) == 1);
    f.id = 0x800; assert(gateway_push(&a, &f, 0) == -1);
    f.id = 1; f.dlc = 9; assert(gateway_push(&a, &f, 0) == -1);
    f.dlc = 8; f.flags = GATEWAY_BRS; assert(gateway_push(&a, &f, 0) == -1);
    f.flags = GATEWAY_EXT | GATEWAY_FD; f.id = 0x20000000;
    assert(gateway_push(&a, &f, 0) == -1);
    f.id = 1; f.dlc = 16; assert(gateway_push(&a, &f, 0) == -1);
    assert(a.count == 0 && b.count == 0);
    puts("CAN gateway frame preservation, queue isolation, overflow, wrap and expiry: PASS");
    return 0;
}
