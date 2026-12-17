static bool stat_value(uint16_t key,uint32_t *out)
{
 unsigned index=key&15u,limit=GW_STREAM_COUNT; const uint32_t *values=0;
 gw_device_status_t device;
 if((key&0xfff0u)==0x200u || (key&0xfff0u)==0x210u) {
  if(!gw_startup_status((uint8_t)index,&device)) return false;
  *out=(key&0xfff0u)==0x200u?(uint32_t)device.stage|((uint32_t)device.retries<<8)|((uint32_t)device.error<<16):device.measured_millihz;
  return true;
 }
 if(key==0x300u || key==0x301u) { *out=0; return true; }
 if((key>=0x350u && key<=0x352u) || (key>=0x360u && key<=0x362u) || (key>=0x370u && key<=0x372u)) {
  gw_health_metrics_t metrics; memset(&metrics,0,sizeof(metrics));gw_health_metrics_copy(&metrics);
  if(key<=0x352u) *out=metrics.stack_free_words[key-0x350u];
  else if(key<=0x362u) *out=metrics.cpu_permille[key-0x360u];
  else *out=key==0x370u?metrics.idle_permille:key==0x371u?metrics.valid:metrics.sequence;
  return true;
 }
 if(key>=0x310u && key<=0x31eu) {
  switch(key) {
  case 0x310: *out=gw_stats.management_highwater; break;
  case 0x311: *out=gw_stats.motor_command_highwater; break;
  case 0x312: *out=gw_stats.motor_result_highwater; break;
  case 0x313: *out=gw_stats.motor_error_highwater; break;
  case 0x314: *out=gw_stats.motor_command_full; break;
  case 0x315: *out=gw_stats.motor_result_full; break;
  case 0x316: *out=gw_stats.motor_error_overflow; break;
  case 0x317: *out=gw_stats.motor_missed_cycles; break;
  case 0x318: *out=gw_stats.motor_command_accepted; break;
  case 0x319: *out=gw_stats.motor_response_max_us; break;
  case 0x31a: *out=gw_stats.motor_submit_lateness_max_us; break;
  case 0x31b: *out=gw_stats.motor_rejected; break;
  case 0x31c: *out=gw_stats.motor_timeout; break;
  case 0x31d: *out=gw_stats.motor_late; break;
  default: *out=gw_stats.motor_results; break;
  }
  return true;
 }
 switch(key&0xfff0u) {
 case 0x100: values=gw_stats.input_valid; break;
 case 0x110: values=gw_stats.input_error; break;
 case 0x120: values=gw_stats.ready_replaced; break;
 case 0x130: values=gw_stats.report_dropped; break;
 case 0x140: values=gw_stats.missed_period; break;
 case 0x150: values=gw_stats.reports; break;
 case 0x160: values=gw_stats.report_repeated; break;
 case 0x170: values=gw_stats.report_stale; break;
 case 0x180: values=gw_stats.report_rejected; break;
 case 0x190: values=gw_stats.report_expired; break;
 case 0x1a0: values=gw_stats.active_residence_max_us; break;
 case 0x1b0: values=gw_stats.report_delay_max_us; break;
 case 0x1c0: values=gw_stats.ready_highwater; break;
 case 0x1d0: values=gw_stats.input_crc_error; break;
 case 0x1e0: values=gw_stats.input_format_error; break;
 case 0x1f0: values=gw_stats.input_fifo_overflow; break;
 case 0x220: values=gw_stats.input_loss_unknown; break;
 case 0x230: values=gw_stats.tx_busy; limit=1; break;
 case 0x240: values=gw_stats.tx_submitted; limit=1; break;
 case 0x250: values=gw_stats.tx_completed; limit=1; break;
 case 0x260: values=gw_stats.tx_error; limit=1; break;
 case 0x270: values=gw_stats.rx_highwater; limit=1; break;
 case 0x280: values=gw_stats.rx_overflow; limit=1; break;
 case 0x290: values=gw_stats.bus_off; limit=1; break;
 case 0x2a0: values=gw_stats.tactile_group_dropped; limit=2; break;
 default: return false;
 }
 if((key>=0x120u && key<0x1d0u)) { static const uint8_t map[]={0,1,2,6}; if(index>=4)return false;index=map[index]; }
 if(index>=limit) return false;
 *out=values[index]; return true;
}

