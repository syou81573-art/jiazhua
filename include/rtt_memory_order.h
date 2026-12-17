#ifndef GRIPPER_RTT_MEMORY_ORDER_H
#define GRIPPER_RTT_MEMORY_ORDER_H
/* Publish buffer bytes before the producer offset; order host/CPU accesses. */
#define _CORE_NEEDS_DMB 1
#define RTT__DMB() __asm volatile ("fence rw, rw" ::: "memory")
#endif
