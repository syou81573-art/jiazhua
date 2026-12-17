#ifndef UART_DMA_MOCK_H
#define UART_DMA_MOCK_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef unsigned gw_irq_key_t;
gw_irq_key_t gw_port_lock(void);
void gw_port_unlock(gw_irq_key_t key);
uint64_t gw_port_now_us(void);
typedef struct { uint32_t RBR, LSR; } UART_Type;
typedef struct { uint32_t flags, remaining, enabled; } DMA_Type;
extern UART_Type uart2;
extern DMA_Type hdma;
#define HPM_UART2 (&uart2)
#define HPM_HDMA (&hdma)
#define HPM_DMAMUX 0
#define HPM_CORE0 0
#define HPM_DMA_SRC_UART2_RX 12u
#define HPM_L1C_CACHELINE_SIZE 64u
#define DMA_LINKED_DESCRIPTOR_ALIGN 32u
#define ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(n)
#define DMA_CHANNEL_IRQ_STATUS_ERROR(n) (1u << (n))
#define DMA_CHANNEL_IRQ_STATUS_ABORT(n) (1u << (8u + (n)))
#define DMA_CHANNEL_IRQ_STATUS_TC(n) (1u << (16u + (n)))
#define DMA_CHANNEL_IRQ_STATUS(n) (DMA_CHANNEL_IRQ_STATUS_ERROR(n) | DMA_CHANNEL_IRQ_STATUS_ABORT(n) | DMA_CHANNEL_IRQ_STATUS_TC(n))
#define DMA_SOC_CHN_TO_DMAMUX_CHN(p,n) (n)
#define DMA_INTERRUPT_MASK_ALL 7u
#define DMA_INTERRUPT_MASK_NONE 0u
#define DMA_TRANSFER_WIDTH_BYTE 0u
#define DMA_ADDRESS_CONTROL_FIXED 0u
#define DMA_ADDRESS_CONTROL_INCREMENT 1u
#define DMA_HANDSHAKE_MODE_HANDSHAKE 1u
#define DMA_HANDSHAKE_MODE_NORMAL 0u
#define DMA_NUM_TRANSFER_PER_BURST_1T 0u
#define UART_LSR_DR_MASK 1u
#define UART_LSR_OE_MASK 2u
#define UART_LSR_PE_MASK 4u
#define UART_LSR_FE_MASK 8u
#define UART_LSR_LBREAK_MASK 16u
#define UART_LSR_THRE_MASK 32u
#define UART_LSR_TEMT_MASK 64u
#define clock_hdma 0
typedef struct { uint32_t words[8]; } dma_linked_descriptor_t;
typedef struct {
 uint32_t src_addr,src_width,src_addr_ctrl,src_mode,dst_addr,dst_width,dst_addr_ctrl,dst_mode;
 uint32_t src_burst_size,size_in_byte,interrupt_mask,linked_ptr;
} dma_channel_config_t;
uint32_t uart_get_status(UART_Type *p);
uint32_t dma_get_irq_status(DMA_Type *p);
void dma_clear_irq_status(DMA_Type *p,uint32_t flags);
uint32_t dma_get_remaining_transfer_size(DMA_Type *p,unsigned channel);
void dma_disable_channel_interrupt(DMA_Type *p,unsigned channel,unsigned mask);
void dma_disable_channel(DMA_Type *p,unsigned channel);
uint32_t dma_check_enabled_channel(DMA_Type *p,unsigned mask);
void dmamux_config(unsigned mux,unsigned channel,unsigned request,bool enable);
void clock_add_to_group(unsigned clock,unsigned group);
void dma_default_channel_config(DMA_Type *p,dma_channel_config_t *cfg);
uint32_t core_local_mem_to_sys_address(unsigned core,uint32_t address);
int dma_config_linked_descriptor(DMA_Type *p,dma_linked_descriptor_t *d,unsigned channel,dma_channel_config_t *cfg);
int dma_setup_channel(DMA_Type *p,unsigned channel,dma_channel_config_t *cfg,bool start);
#endif
