/* Register-model tests include the production C after replacing ONLY the
 * RISC-V memory-fence instruction with a host no-op. Hardware placement/init
 * remains cross-compiled against the real SDK, not simulated as verified. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mock.h"
UART_Type uart2;
DMA_Type hdma;
uint8_t __noncacheable_start__[1], __noncacheable_end__[1];
#include "gw_uart_dma_tested.c"

static uint64_t now;
static unsigned lock_depth, physical_position, input_value, inject_wrap;
static unsigned mux_disabled;
gw_irq_key_t gw_port_lock(void) { unsigned old=lock_depth; ++lock_depth; return old; }
void gw_port_unlock(gw_irq_key_t key) { assert(lock_depth==key+1u); lock_depth=key; }
uint64_t gw_port_now_us(void) { return now; }
uint32_t uart_get_status(UART_Type *p)
{ uint32_t v=p->LSR; assert(lock_depth); p->LSR &= (UART_LSR_DR_MASK | UART_LSR_THRE_MASK | UART_LSR_TEMT_MASK); return v; }
uint32_t dma_get_irq_status(DMA_Type *p) { return p->flags; }
void dma_clear_irq_status(DMA_Type *p,uint32_t flags)
{ assert(!(flags & ~RX_IRQS)); p->flags &= ~flags; }
uint32_t dma_get_remaining_transfer_size(DMA_Type *p,unsigned channel)
{
 assert(lock_depth && channel==4u);
 if(inject_wrap) {
  inject_wrap=0;
  rx_ring[2046]=0xa6; rx_ring[2047]=0xa7;
  physical_position=0; p->remaining=2048; p->flags |= RX_TC;
 }
 return p->remaining;
}
void dma_disable_channel_interrupt(DMA_Type *p,unsigned channel,unsigned mask)
{ (void)p; (void)mask; assert(channel==4u); }
void dma_disable_channel(DMA_Type *p,unsigned channel) { assert(channel==4u);p->enabled &= ~(1u<<channel); }
uint32_t dma_check_enabled_channel(DMA_Type *p,unsigned mask) { return p->enabled & mask; }
void dmamux_config(unsigned mux,unsigned channel,unsigned request,bool enable)
{ (void)mux;assert(channel==4u && request==12u);if(!enable)++mux_disabled; }
void clock_add_to_group(unsigned clock,unsigned group) { (void)clock;(void)group; }
void dma_default_channel_config(DMA_Type *p,dma_channel_config_t *cfg) { (void)p;memset(cfg,0,sizeof(*cfg)); }
uint32_t core_local_mem_to_sys_address(unsigned core,uint32_t address) { (void)core;return address; }
int dma_config_linked_descriptor(DMA_Type *p,dma_linked_descriptor_t *d,unsigned channel,dma_channel_config_t *cfg)
{ (void)p;(void)d;(void)cfg;assert(channel==4u);return 0; }
int dma_setup_channel(DMA_Type *p,unsigned channel,dma_channel_config_t *cfg,bool start)
{ (void)cfg;assert(channel==4u && start);p->enabled |= 1u<<channel;return 0; }

static void prepare(void)
{
 memset(&state,0,sizeof(state));memset(&uart2,0,sizeof(uart2));memset(&hdma,0,sizeof(hdma));
 state.initialized=state.ready=true;
 produced=consumed=0;previous_position=0;span_head=span_tail=span_count=0;
 pending_line_gap=consumer_gap=false;configured_baud=460800;
 now=1000;last_observation_us=state.last_activity_us=now;
 physical_position=input_value=inject_wrap=lock_depth=mux_disabled=0;
 hdma.remaining=2048;hdma.enabled=(1u<<4)|(1u<<1);hdma.flags=DMA_CHANNEL_IRQ_STATUS_TC(1);
}
static void feed(unsigned count)
{
 unsigned i;
 for(i=0;i<count;++i) {
  rx_ring[physical_position]=(uint8_t)input_value++;
  physical_position=(physical_position+1u)&2047u;
  if(!physical_position)hdma.flags |= RX_TC;
 }
 hdma.remaining=2048u-physical_position;
 now+=(uint64_t)count*22u;
}
static unsigned drain(void)
{
 unsigned n=0;uint8_t byte;uint64_t at;
 while(gw_uart_dma_pop(&byte,&at)){++n;assert(at<=now);}
 return n;
}
static void spi_intact(void)
{ assert(hdma.enabled & (1u<<1));assert(hdma.flags & DMA_CHANNEL_IRQ_STATUS_TC(1)); }
static void advance_to(unsigned count)
{
 while(count) {unsigned n=count>500u?500u:count;feed(n);gw_uart_dma_poll(now);assert(drain()==n);count-=n;}
}

static void test_timestamp_and_idle(void)
{
 uint8_t b;uint64_t t,old_time,new_time;unsigned i;
 prepare();assert(!gw_uart_dma_irq());assert(gw_uart_dma_idle_for(now+5000u,5000u));
 feed(5);old_time=now;gw_uart_dma_poll(now);
 now+=2000;assert(gw_uart_dma_pop(&b,&t)&&b==0&&t==old_time);
 feed(3);new_time=now;gw_uart_dma_poll(now);
 assert(!gw_uart_dma_idle_for(now+6000,5000));
 for(i=1;i<5;++i)assert(gw_uart_dma_pop(&b,&t)&&b==i&&t==old_time);
 for(i=5;i<8;++i)assert(gw_uart_dma_pop(&b,&t)&&b==i&&t==new_time);
 assert(!gw_uart_dma_pop(&b,&t));
 assert(!gw_uart_dma_idle_for(now+4999,5000));
 assert(gw_uart_dma_idle_for(now+5000,5000));
 uart2.LSR=UART_LSR_DR_MASK;now+=7000;
 assert(!gw_uart_dma_idle_for(now,5000));uart2.LSR=0;
 assert(!gw_uart_dma_idle_for(now+4999,5000));
 assert(gw_uart_dma_idle_for(now+5000,5000));spi_intact();
}
static void test_wrap_and_race(void)
{
 uint8_t b;uint64_t t;
 prepare();advance_to(2040);feed(16);assert(gw_uart_dma_irq());
 assert(state.full_events==1u&&state.half_events==2u);assert(drain()==16u);
 assert(state.bytes_observed==2056u&&state.bytes_popped==2056u&&!state.loss_epoch);spi_intact();
 prepare();advance_to(2046);now+=44;inject_wrap=1;
 assert(gw_uart_dma_pop(&b,&t)&&b==0xa6);assert(gw_uart_dma_pop(&b,&t)&&b==0xa7);
 assert(state.full_events==1u&&state.bytes_observed==2048u&&!state.loss_epoch);spi_intact();
 /* TRANSIZE=0 is not interpreted as an already reloaded cursor. */
 prepare();advance_to(2046);now+=44;hdma.flags |= RX_TC;hdma.remaining=0;
 assert(!gw_uart_dma_pop(&b,&t));assert(hdma.flags & RX_TC);
 hdma.remaining=2048;rx_ring[2046]=0x96;rx_ring[2047]=0x97;
 assert(gw_uart_dma_pop(&b,&t)&&b==0x96);assert(gw_uart_dma_pop(&b,&t)&&b==0x97);
 assert(state.full_events==1u);spi_intact();
}
static void test_loss_and_gap_barrier(void)
{
 uint8_t b;uint64_t t;unsigned i;
 prepare();feed(1985);gw_uart_dma_poll(now);
 assert(state.overflow_events==1u&&state.unknown_loss_events==1u&&state.loss_epoch==1u);
 assert(state.bytes_discarded==1985u&&state.highwater==1985u);
 feed(1);assert(!gw_uart_dma_pop(&b,&t)); /* a gap must end the previous drain */
 assert(gw_uart_dma_pop(&b,&t));assert(!gw_uart_dma_pop(&b,&t));spi_intact();
 prepare();feed(2048u*3u);assert(gw_uart_dma_irq());
 assert(state.full_events==1u&&state.unknown_loss_events==1u); /* sticky TC coalesced */
 assert(state.bytes_observed==2048u); /* never pretend to know all missed laps */
 assert(!gw_uart_dma_pop(&b,&t));assert(gw_uart_dma_idle_for(now+5000u,5000u));spi_intact();
 prepare();for(i=0;i<257u;++i){feed(1);gw_uart_dma_poll(now);}
 assert(state.metadata_overflow_events==1u&&state.overflow_events==1u);
 assert(state.bytes_discarded==257u&&state.unknown_loss_events==1u);assert(!gw_uart_dma_pop(&b,&t));
}
static void test_errors(void)
{
 uint8_t b;uint64_t t;gw_uart_dma_status_t status;
 prepare();feed(5);uart2.LSR=UART_LSR_PE_MASK;
 assert(gw_uart_dma_uart_irq());assert(state.uart_errors==1u&&state.loss_epoch==1u);
 assert(!gw_uart_dma_pop(&b,&t));feed(1);assert(gw_uart_dma_pop(&b,&t));spi_intact();
 assert(!gw_uart_dma_uart_irq());
 prepare();feed(4);gw_uart_dma_poll(now);hdma.flags |= DMA_CHANNEL_IRQ_STATUS_ERROR(4);
 assert(gw_uart_dma_irq());gw_uart_dma_status(&status);
 assert(status.fault&&!status.ready&&status.dma_errors==1u&&status.loss_epoch==1u);
 assert(mux_disabled==1u&&!(hdma.enabled&(1u<<4)));
 assert(!gw_uart_dma_idle_for(now+100000,5000));assert(!gw_uart_dma_pop(&b,&t));
 assert(!gw_uart_dma_init(460800));spi_intact();
}
static void test_tx_lsr_keeps_rx_errors(void)
{
 uint8_t b;uint64_t t;uint32_t lsr;
 prepare();feed(3);uart2.LSR=UART_LSR_PE_MASK | UART_LSR_THRE_MASK | UART_LSR_TEMT_MASK;
 lsr=gw_uart_dma_line_status(now);
 assert((lsr&(UART_LSR_THRE_MASK|UART_LSR_TEMT_MASK))==(UART_LSR_THRE_MASK|UART_LSR_TEMT_MASK));
 assert(lsr&UART_LSR_PE_MASK);assert(!(uart2.LSR&UART_LSR_PE_MASK));
 assert(state.uart_errors==1u&&pending_line_gap); /* error consumed by TX service, retained by RX */
 assert(!gw_uart_dma_pop(&b,&t)); /* a damaged prefix never escapes into the parser */
 assert(state.loss_epoch==1u&&state.unknown_loss_events==1u&&state.bytes_discarded==3u);
 assert(!gw_uart_dma_uart_irq());assert(state.uart_errors==1u); /* no duplicate event */
 feed(1);assert(gw_uart_dma_pop(&b,&t));spi_intact();
}
int main(void)
{
 test_timestamp_and_idle();test_wrap_and_race();test_loss_and_gap_barrier();test_errors();test_tx_lsr_keeps_rx_errors();
 assert(!lock_depth);
 puts("UART DMA register model: timestamps, wrap/races, overflow, unknown laps, gap barrier, idle, error quarantine, TX/RX LSR ownership, SPI isolation: PASS");
 return 0;
}
