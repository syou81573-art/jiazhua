#include "gw_heartbeat_log.h"
#include "gw_protocol.h"
#include "gw_port.h"
#include "SEGGER_RTT.h"
#include <stdio.h>

/* One producer (COMM), whole-line nonblocking writes. A missing reader must
 * never stall control, sensor acquisition, or the watchdog. */
void gw_heartbeat_log_init(void)
{
 SEGGER_RTT_Init();
 SEGGER_RTT_SetFlagsUpBuffer(0,SEGGER_RTT_MODE_NO_BLOCK_SKIP);
 SEGGER_RTT_WriteString(0,"HPM heartbeat bringup: version=0x27 CAN0=1M/5M payload=20 DLC=11 period=100ms\n");
}
void gw_heartbeat_log(const gw_frame_t *f,uint32_t tx_ok,uint32_t tx_error)
{
 static const char hex[]="0123456789ABCDEF";
 char raw[41],line[320]; unsigned i; int n;
 for(i=0;i<20;i++) { raw[i*2]=hex[f->data[i]>>4]; raw[i*2+1]=hex[f->data[i]&15u]; }
 raw[40]=0;
 n=snprintf(line,sizeof(line),
  "HB id=0x%03X seq=%u time_us=%lu boot=0x%08lX uptime_ms=%lu ready=0x%02X runtime=%u motor=%u fault=0x%04X tx_ok=%lu tx_error=%lu raw=%s\n",
  (unsigned)f->id,(unsigned)gw_get_u16(f->data+2),(unsigned long)gw_get_u32(f->data+4),
  (unsigned long)gw_get_u32(f->data+8),(unsigned long)gw_get_u32(f->data+12),
  (unsigned)f->data[16],(unsigned)(f->data[17]&15u),(unsigned)(f->data[17]>>4),
  (unsigned)gw_get_u16(f->data+18),(unsigned long)tx_ok,(unsigned long)tx_error,raw);
 if(n>0 && (unsigned)n<sizeof(line)) SEGGER_RTT_Write(0,line,(unsigned)n);
}
void gw_heartbeat_log_status(const char *message)
{
 gw_irq_key_t key=gw_port_lock();
 SEGGER_RTT_WriteString(0,message);
 gw_port_unlock(key);
}
