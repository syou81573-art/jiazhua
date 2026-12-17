/* UART2 FIFO IRQ -> static ring. API retained; no HDMA dependency. */
#include "gw_uart_dma.h"
#include "gw_port.h"
#include "hpm_soc.h"
#include "hpm_uart_drv.h"
#include <string.h>
#define MASK (GW_UART_DMA_RING_BYTES-1u)
#define ERRORS (UART_LSR_OE_MASK|UART_LSR_PE_MASK|UART_LSR_FE_MASK|UART_LSR_LBREAK_MASK)
static uint8_t bytes[GW_UART_DMA_RING_BYTES];
static uint64_t times[GW_UART_DMA_RING_BYTES];
static unsigned head,tail;
static gw_uart_dma_status_t state;
static uint32_t status_locked(uint64_t now)
{
 uint32_t status=uart_get_status(HPM_UART2);
 if(status&ERRORS){
  ++state.uart_errors;++state.unknown_loss_events;++state.loss_epoch;
  state.bytes_discarded+=(head-tail)&MASK;tail=head;state.last_activity_us=now;
 }
 return status;
}
static bool drain_locked(uint64_t now)
{
 bool any=false;
 for(unsigned budget=0;budget<64;budget++){
  if(!(status_locked(now)&UART_LSR_DR_MASK))break;
  uint8_t byte=uart_read_byte(HPM_UART2);unsigned next=(head+1u)&MASK;
  ++state.bytes_observed;state.last_activity_us=now;any=true;
  if(next==tail){
   state.bytes_discarded+=(head-tail)&MASK;tail=head;
   ++state.overflow_events;++state.unknown_loss_events;++state.loss_epoch;
  }
  bytes[head]=byte;times[head]=now;head=next;
  unsigned used=(head-tail)&MASK;if(used>state.highwater)state.highwater=used;
 }
 return any;
}
bool gw_uart_dma_init(uint32_t baud)
{
 if(!baud)return false;
 memset(&state,0,sizeof(state));head=tail=0;state.initialized=state.ready=true;
 state.last_activity_us=gw_port_now_us();return true;
}
void gw_uart_dma_poll(uint64_t now)
{gw_irq_key_t key=gw_port_lock();drain_locked(now);gw_port_unlock(key);}
bool gw_uart_dma_pop(uint8_t *byte,uint64_t *observed_us)
{
 if(!byte||!observed_us)return false;
 gw_irq_key_t key=gw_port_lock();if(tail==head){gw_port_unlock(key);return false;}
 *byte=bytes[tail];*observed_us=times[tail];tail=(tail+1u)&MASK;++state.bytes_popped;
 gw_port_unlock(key);return true;
}
bool gw_uart_dma_idle_for(uint64_t now,uint32_t quiet_us)
{
 gw_irq_key_t key=gw_port_lock();drain_locked(now);
 bool idle=head==tail&&now>=state.last_activity_us&&now-state.last_activity_us>=quiet_us;
 gw_port_unlock(key);return idle;
}
bool gw_uart_dma_irq(void){return false;}
bool gw_uart_dma_uart_irq(void)
{gw_irq_key_t key=gw_port_lock();bool any=drain_locked(gw_port_now_us());gw_port_unlock(key);return any;}
uint32_t gw_uart_dma_line_status(uint64_t now)
{gw_irq_key_t key=gw_port_lock();uint32_t status=status_locked(now);gw_port_unlock(key);return status;}
void gw_uart_dma_status(gw_uart_dma_status_t *out)
{if(out){gw_irq_key_t key=gw_port_lock();*out=state;gw_port_unlock(key);}}
