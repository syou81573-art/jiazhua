"""Run the actual SPI DMA C state machine against modeled SDK/RTOS hardware.

Run directly with Python and --lcc-root PATH. Outputs stay under build/.
The target source's RISC-V fence is removed in the generated host copy and
aggregate designated initializers are converted for the older LCC compiler.
This validates software ownership/error paths; it is not a hardware DMA test.
"""
from pathlib import Path
import argparse
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lcc-root", default="D:/software/Matlab/sys/lcc64/lcc64")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    test = root / 'build' / 'spi_dma_check' / 'mock'
    test.mkdir(parents=True, exist_ok=True)
    source = (root/'bsp/gw_spi_dma.c').read_text(encoding='utf-8')
    source = source.replace('__asm volatile("fence iorw,iorw" ::: "memory");', '/* host model: no RISC-V fence */')
    source = source.replace('{.hw = HPM_SPI0, .hz = GW_TACTILE_SPI_HZ, .rx_channel = 0, .tx_channel = 1}', '{HPM_SPI0, GW_TACTILE_SPI_HZ, 0, 1}')
    source = source.replace('{.hw = HPM_SPI3, .hz = GW_IMU_SPI_HZ, .rx_channel = 2, .tx_channel = 3}', '{HPM_SPI3, GW_IMU_SPI_HZ, 2, 3}')
    (test/'gw_spi_dma_tested.c').write_text(source,encoding='utf-8')
    (test/'gw_spi_dma.h').write_bytes((root/'bsp/gw_spi_dma.h').read_bytes())
    stub = r'''
    #ifndef MOCK_H
    #define MOCK_H
    #include <stdbool.h>
    #include <stdint.h>
    #include <stddef.h>
    typedef unsigned gw_irq_key_t;
    gw_irq_key_t gw_port_lock(void); void gw_port_unlock(gw_irq_key_t);
    uint64_t gw_port_now_us(void);
    typedef int BaseType_t;
    typedef struct {int count;} StaticSemaphore_t;
    typedef StaticSemaphore_t *SemaphoreHandle_t;
    #define pdFALSE 0
    #define pdTRUE 1
    #define taskSCHEDULER_RUNNING 2
    #define portYIELD_FROM_ISR(x) ((void)(x))
    SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t*);
    int xSemaphoreTake(SemaphoreHandle_t,unsigned);
    int xSemaphoreGiveFromISR(SemaphoreHandle_t,BaseType_t*);
    int xTaskGetSchedulerState(void);
    typedef struct {uint32_t CTRL, DATA, flags; bool active;} SPI_Type;
    typedef struct {uint32_t CHABORT, enabled, flags;} DMA_Type;
    extern SPI_Type spi0,spi3;
    extern DMA_Type hdma;
    #define HPM_SPI0 (&spi0)
    #define HPM_SPI3 (&spi3)
    #define HPM_HDMA (&hdma)
    #define HPM_DMAMUX 0
    #define HPM_L1C_CACHELINE_SIZE 64
    #define ATTR_PLACE_AT_NONCACHEABLE_BSS_WITH_ALIGNMENT(x)
    #define HPM_SPI_DRV_DEFAULT_RETRY_COUNT 20000
    #define GW_TACTILE_SPI_HZ 1000000u
    #define GW_IMU_SPI_HZ 12000000u
    #define DMA_CHANNEL_IRQ_STATUS_ERROR(x) (1u<<(x))
    #define DMA_CHANNEL_IRQ_STATUS_ABORT(x) (1u<<(8+(x)))
    #define DMA_CHANNEL_IRQ_STATUS_TC(x) (1u<<(16+(x)))
    #define DMA_CHANNEL_IRQ_STATUS(x) (DMA_CHANNEL_IRQ_STATUS_ERROR(x)|DMA_CHANNEL_IRQ_STATUS_ABORT(x)|DMA_CHANNEL_IRQ_STATUS_TC(x))
    #define DMA_INTERRUPT_MASK_ALL 0xff
    #define DMA_CHABORT_CHABORT_SET(x) (x)
    #define DMA_SOC_CHN_TO_DMAMUX_CHN(a,b) (b)
    #define HPM_DMA_SRC_SPI0_RX 0
    #define HPM_DMA_SRC_SPI0_TX 1
    #define HPM_DMA_SRC_SPI3_RX 6
    #define HPM_DMA_SRC_SPI3_TX 7
    #define DMA_TRANSFER_WIDTH_BYTE 0
    #define DMA_HANDSHAKE_MODE_HANDSHAKE 1
    #define DMA_ADDRESS_CONTROL_FIXED 2
    #define spi_end_int 1
    #define spi_rx_fifo_overflow_int 2
    #define spi_tx_fifo_underflow_int 4
    #define spi_tx_dma_enable 1
    #define spi_rx_dma_enable 2
    #define spi_reset_all 7
    #define spi_trans_write_only 1
    #define spi_trans_read_only 2
    #define status_success 0
    #define IRQn_SPI0 25
    #define IRQn_SPI3 28
    #define SDK_DECLARE_EXT_ISR_M(a,b)
    #define clock_hdma 0
    typedef int hpm_stat_t;
    typedef struct {
     unsigned src_width,dst_width,size_in_byte,src_addr,dst_addr,src_mode,dst_mode,src_addr_ctrl,dst_addr_ctrl;
    } dma_channel_config_t;
    typedef struct {
     struct {bool cmd_enable,addr_enable;} master_config;
     struct {bool slave_data_only;} slave_config;
     struct {bool tx_dma_enable,rx_dma_enable;unsigned trans_mode;} common_config;
    } spi_control_config_t;
    uint32_t dma_get_irq_status(DMA_Type*); void dma_clear_irq_status(DMA_Type*,uint32_t);
    uint32_t spi_get_interrupt_status(SPI_Type*); void spi_clear_interrupt_status(SPI_Type*,uint32_t);
    void spi_disable_dma(SPI_Type*,uint32_t); void spi_disable_interrupt(SPI_Type*,uint32_t);
    void spi_enable_interrupt(SPI_Type*,uint32_t); bool spi_is_active(SPI_Type*);
    void clock_add_to_group(int,int); uint32_t dma_check_enabled_channel(DMA_Type*,uint32_t);
    void dma_disable_channel_interrupt(DMA_Type*,unsigned,unsigned);
    void dmamux_config(int,unsigned,unsigned,bool); void intc_m_enable_irq_with_priority(unsigned,unsigned);
    int spi_poll_reset_complete(SPI_Type*,unsigned,unsigned);
    void dma_default_channel_config(DMA_Type*,dma_channel_config_t*);
    void spi_master_get_default_control_config(spi_control_config_t*);
    int dma_setup_channel(DMA_Type*,unsigned,dma_channel_config_t*,bool);
    int spi_setup_dma_transfer(SPI_Type*,spi_control_config_t*,void*,void*,uint32_t,uint32_t);
    #endif
    '''
    (test/'mock.h').write_text(stub)
    for name in ['gw_board_config.h','gw_port.h','FreeRTOS.h','task.h','semphr.h','hpm_soc.h','hpm_clock_drv.h','hpm_spi_drv.h','hpm_dma_drv.h','hpm_dmamux_drv.h','hpm_interrupt.h']:
        (test/name).write_text('#include "mock.h"\n')
    harness=r'''
    #include <assert.h>
    #include <stdio.h>
    #include <string.h>
    #include "mock.h"
    SPI_Type spi0,spi3;
    DMA_Type hdma;
    uint8_t __noncacheable_start__[1],__noncacheable_end__[1];
    #include "gw_spi_dma_tested.c"
    static uint64_t now;
    static unsigned scenario, step, selected, direction, setup_count, reset_count;
    static dma_channel_config_t saved;
    static void advance(void) {
     spi_bus_t *bus=&buses[selected]; unsigned ch=bus->active_channel;
     now+=50; ++step;
     if(hdma.CHABORT && scenario!=4) {
      assert(hdma.CHABORT==(1u<<ch));
      hdma.enabled&=~hdma.CHABORT; hdma.flags|=DMA_CHANNEL_IRQ_STATUS_ABORT(ch); hdma.CHABORT=0;
      gw_spi_dma_irq(); return;
     }
     if(scenario>=3) return;
     if(scenario==2) {
      if(step==1) {hdma.enabled&=~(1u<<ch);hdma.flags|=DMA_CHANNEL_IRQ_STATUS_ERROR(ch);gw_spi_dma_irq();}
      return;
     }
     if((scenario==0 && step==1)||(scenario==1 && step==2)) {
      if(direction==2) memset(staging[selected],0x5a,saved.size_in_byte);
      hdma.enabled&=~(1u<<ch);hdma.flags|=DMA_CHANNEL_IRQ_STATUS_TC(ch);gw_spi_dma_irq();
     } else if((scenario==0 && step==2)||(scenario==1 && step==1)) {
      bus->hw->active=false; bus->hw->flags|=spi_end_int;
      if(selected)gw_spi3_dma_isr();else gw_spi0_dma_isr();
     }
    }
    gw_irq_key_t gw_port_lock(void){return 0;} void gw_port_unlock(gw_irq_key_t k){(void)k;}
    uint64_t gw_port_now_us(void){return now;}
    SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t *s){s->count=0;return s;}
    int xSemaphoreTake(SemaphoreHandle_t s,unsigned ticks){if(s->count){s->count=0;return 1;}if(ticks)advance();if(s->count){s->count=0;return 1;}return 0;}
    int xSemaphoreGiveFromISR(SemaphoreHandle_t s,BaseType_t *w){s->count=1;*w=1;return 1;}
    int xTaskGetSchedulerState(void){return taskSCHEDULER_RUNNING;}
    uint32_t dma_get_irq_status(DMA_Type*d){return d->flags;}
    void dma_clear_irq_status(DMA_Type*d,uint32_t f){d->flags&=~f;}
    uint32_t spi_get_interrupt_status(SPI_Type*s){return s->flags;}
    void spi_clear_interrupt_status(SPI_Type*s,uint32_t f){s->flags&=~f;}
    void spi_disable_dma(SPI_Type*s,uint32_t f){(void)s;(void)f;}
    void spi_disable_interrupt(SPI_Type*s,uint32_t f){(void)s;(void)f;}
    void spi_enable_interrupt(SPI_Type*s,uint32_t f){(void)s;(void)f;}
    bool spi_is_active(SPI_Type*s){return s->active;}
    void clock_add_to_group(int a,int b){(void)a;(void)b;}
    uint32_t dma_check_enabled_channel(DMA_Type*d,uint32_t m){return d->enabled&m;}
    void dma_disable_channel_interrupt(DMA_Type*d,unsigned a,unsigned b){(void)d;(void)a;(void)b;}
    void dmamux_config(int a,unsigned b,unsigned c,bool d){(void)a;(void)b;(void)c;(void)d;}
    void intc_m_enable_irq_with_priority(unsigned a,unsigned b){(void)a;(void)b;}
    int spi_poll_reset_complete(SPI_Type*s,unsigned a,unsigned b){(void)a;(void)b;s->CTRL=0;s->active=false;++reset_count;return 0;}
    void dma_default_channel_config(DMA_Type*d,dma_channel_config_t*c){(void)d;memset(c,0,sizeof(*c));}
    void spi_master_get_default_control_config(spi_control_config_t*c){
     /* Match SDK 1.12.1: the master helper does NOT write slave_config. */
     memset(&c->master_config,0,sizeof(c->master_config));
     memset(&c->common_config,0,sizeof(c->common_config));
    }
    int dma_setup_channel(DMA_Type*d,unsigned ch,dma_channel_config_t*c,bool start){
     saved=*c;++setup_count;assert(start);assert(ch<4);
     assert(c->size_in_byte>0 && c->size_in_byte<=512);
     d->enabled|=1u<<ch;return 0;
    }
    int spi_setup_dma_transfer(SPI_Type*s,spi_control_config_t*c,void*a,void*b,uint32_t tx,uint32_t rx){
     (void)a;(void)b;assert(!c->master_config.cmd_enable&&!c->master_config.addr_enable);
     /* SDK spi_control_init reads this field even in master mode. */
     assert(!c->slave_config.slave_data_only);
     direction=tx?1:2;assert((tx!=0)!=(rx!=0));s->active=true;return 0;
    }
    static void prepare(unsigned sc,unsigned which){
     unsigned i;memset(&spi0,0,sizeof(spi0));memset(&spi3,0,sizeof(spi3));memset(&hdma,0,sizeof(hdma));
     for(i=0;i<2;++i){memset(&buses[i].status,0,sizeof(buses[i].status));buses[i].status.initialized=true;buses[i].active=false;buses[i].semaphore=xSemaphoreCreateBinaryStatic(&buses[i].semaphore_storage);}
     initialized=true;scenario=sc;selected=which;now=0;step=0;setup_count=0;reset_count=0;
     hdma.enabled=1u<<4;hdma.flags=DMA_CHANNEL_IRQ_STATUS_TC(4); /* unrelated UART remains live */
    }
    static void uart_intact(void){assert(hdma.enabled&(1u<<4));assert(hdma.flags==DMA_CHANNEL_IRQ_STATUS_TC(4));}
    int main(void){
     uint8_t tx[16],rx[16];unsigned n;gw_spi_dma_status_t diag;
     memset(tx,0x37,sizeof(tx));prepare(0,0);
     assert(gw_spi_dma_write(0,tx,sizeof(tx))==0);assert(step==2);assert(memcmp(staging[0],tx,sizeof(tx))==0);
     assert(saved.src_addr==(uint32_t)(uintptr_t)staging[0]);assert(saved.src_addr!=(uint32_t)(uintptr_t)tx);uart_intact();
     prepare(1,1);memset(rx,0xa5,sizeof(rx));
     assert(gw_spi_dma_read(3,rx,sizeof(rx))==0);assert(step==2);for(n=0;n<sizeof(rx);++n)assert(rx[n]==0x5a);
     assert(saved.dst_addr==(uint32_t)(uintptr_t)staging[1]);assert(saved.dst_addr!=(uint32_t)(uintptr_t)rx);uart_intact();
     prepare(2,0);memset(rx,0xa5,sizeof(rx));assert(gw_spi_dma_read(0,rx,sizeof(rx))==-1);
     for(n=0;n<sizeof(rx);++n)assert(rx[n]==0xa5);assert(reset_count==1);assert(!buses[0].status.quarantined);uart_intact();
     prepare(3,1);memset(rx,0xa5,sizeof(rx));assert(gw_spi_dma_read(3,rx,sizeof(rx))==-1);
     assert(gw_spi_dma_status(3,&diag));assert(diag.timeouts==1&&!diag.quarantined);assert(reset_count==1);uart_intact();
     for(n=0;n<sizeof(rx);++n)assert(rx[n]==0xa5);
     prepare(4,0);assert(gw_spi_dma_write(0,tx,sizeof(tx))==-1);
     assert(gw_spi_dma_status(0,&diag));assert(diag.timeouts==1&&diag.cancel_faults==1&&diag.quarantined);
     assert(reset_count==0);assert(gw_spi_dma_write(0,tx,sizeof(tx))==-1);assert(setup_count==1);uart_intact();
     prepare(0,0);hdma.enabled|=1u<<1;assert(gw_spi_dma_read(0,rx,sizeof(rx))==-1);
     assert(setup_count==0&&buses[0].status.quarantined);uart_intact();
     prepare(0,0);assert(gw_spi_dma_read(2,rx,1)==-1);assert(gw_spi_dma_read(0,rx,513)==-1);assert(setup_count==0);uart_intact();
     puts("SPI DMA mock: completion order, staging ownership, DMA error, timeout abort, failed abort quarantine, UART isolation: PASS");return 0;
    }
    '''
    (test/'test.c').write_text(harness)
    lcc=Path(args.lcc_root)
    subprocess.run([str(lcc/'bin/lcc64.exe'),'-noregistrylookup','-I'+str(lcc/'include64'),'-I'+str(test),'-o',str(test/'test.obj'),str(test/'test.c')],check=True)
    subprocess.run([str(lcc/'bin/lcclnk64.exe'),'-L'+str(lcc/'lib64'),'-o',str(test/'test.exe'),str(test/'test.obj')],check=True)
    subprocess.run([str(test/'test.exe')],check=True)


if __name__ == "__main__":
    main()
