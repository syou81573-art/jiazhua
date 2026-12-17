/* SENSOR-owned SPI. API names retained; synchronous SDK PIO is preemptible by COMM. */
#include "gw_spi_dma.h"
#include "gw_port.h"
#include "hpm_soc.h"
#include "hpm_spi_drv.h"
static gw_spi_dma_status_t state[2];
static SPI_Type *const spi[2]={HPM_SPI0,HPM_SPI3};
static int index_of(unsigned bus){return bus==0?0:bus==3?1:-1;}
bool gw_spi_dma_init(void)
{
 for(unsigned i=0;i<2;i++){
  spi_disable_dma(spi[i],spi_tx_dma_enable|spi_rx_dma_enable);
  spi_disable_interrupt(spi[i],UINT32_MAX);
  spi[i]->CTRL|=spi_reset_all;
  if(spi_poll_reset_complete(spi[i],spi_reset_all,200000)!=status_success)return false;
  state[i].initialized=true;
 }
 return true;
}
static int transfer(unsigned bus,const uint8_t *tx,uint8_t *rx,size_t length)
{
 int i=index_of(bus);if(i<0||!length||length>512||!state[i].initialized)return -1;
 spi_control_config_t control={0};spi_master_get_default_control_config(&control);
 control.master_config.cmd_enable=false;control.master_config.addr_enable=false;
 control.common_config.trans_mode=tx?spi_trans_write_only:spi_trans_read_only;
 state[i].busy=true;
 hpm_stat_t rc=spi_transfer(spi[i],&control,NULL,NULL,(uint8_t *)tx,tx?length:0,rx,rx?length:0);
 state[i].busy=false;
 if(rc==status_success){++state[i].completed;return 0;}
 ++state[i].errors;if(rc==status_timeout)++state[i].timeouts;
 spi[i]->CTRL|=spi_reset_all;(void)spi_poll_reset_complete(spi[i],spi_reset_all,200000);return -1;
}
int gw_spi_dma_write(unsigned bus,const uint8_t *data,size_t length){return transfer(bus,data,NULL,length);}
int gw_spi_dma_read(unsigned bus,uint8_t *data,size_t length){return transfer(bus,NULL,data,length);}
void gw_spi_dma_irq(void){}
bool gw_spi_dma_status(unsigned bus,gw_spi_dma_status_t *out)
{
 int i=index_of(bus);if(i<0||!out)return false;
 gw_irq_key_t key=gw_port_lock();*out=state[i];gw_port_unlock(key);return true;
}
