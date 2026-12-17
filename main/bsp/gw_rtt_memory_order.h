#ifndef GW_RTT_MEMORY_ORDER_H
#define GW_RTT_MEMORY_ORDER_H
#define _CORE_NEEDS_DMB 1
#define RTT__DMB() __asm volatile ("fence rw, rw" ::: "memory")
#endif
