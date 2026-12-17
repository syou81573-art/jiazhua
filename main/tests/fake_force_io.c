#include "fake_force_io.h"
#include "gw_board_io.h"
#include "fake_port.h"
#include <assert.h>
#include <string.h>
volatile gw_board_diag_t gw_board_diag;
unsigned fake_force_published;
gw_sample_t fake_force_latest;
bool fake_force_tx_allowed;
unsigned fake_force_tx_count;
uint8_t fake_force_last_tx[64];
size_t fake_force_last_tx_length;
static uint8_t bytes[2048];
static uint64_t times[2048];
static unsigned head,tail;
static bool tx_pending;
static int tx_result;
static uint64_t tx_completed,last_rx_us;
void fake_force_io_reset(void) {
    head=tail=0; fake_force_published=0; fake_force_tx_allowed=true;
    fake_now=0; fake_force_tx_count=0; fake_force_last_tx_length=0;
    tx_pending=false; tx_result=0; tx_completed=last_rx_us=0;
    memset(&fake_force_latest,0,sizeof(fake_force_latest));
    memset((void *)&gw_board_diag,0,sizeof(gw_board_diag));
}
void fake_force_feed(const uint8_t *data,size_t length,uint64_t start_us,uint64_t step_us) {
    for(size_t i=0;i<length;i++) {
        assert(head<sizeof(bytes)); bytes[head]=data[i]; times[head]=start_us+i*step_us; ++head;
    }
    if (length) { last_rx_us=start_us+(length-1)*step_us; if(fake_now<last_rx_us) fake_now=last_rx_us; }
}
void fake_force_advance(uint64_t now_us) { fake_now=now_us; }
void fake_force_tx_complete(int result,uint64_t completed_us) {
    assert(tx_pending); tx_result=result; tx_completed=completed_us; tx_pending=false;
    if(fake_now<completed_us) fake_now=completed_us;
}
bool gw_board_uart_pop(uint8_t *byte,uint64_t *rx_us) {
    if(tail==head) return false;
    *byte=bytes[tail]; *rx_us=times[tail]; ++tail; return true;
}
bool gw_board_uart_start_tx(const uint8_t *data,size_t length) {
    assert(data && length>0 && length<=64);
    if(!fake_force_tx_allowed || tx_pending || tx_result) return false;
    ++fake_force_tx_count; fake_force_last_tx_length=length; memcpy(fake_force_last_tx,data,length);
    tx_pending=true; return true;
}
bool gw_board_uart_idle_for(uint64_t now_us,uint32_t quiet_us) {
    return head==tail && !tx_pending && !tx_result && now_us>=last_rx_us && now_us-last_rx_us>=quiet_us;
}
bool gw_board_uart_start_tx_idle(const uint8_t *data,size_t length,uint32_t quiet_us) {
    return gw_board_uart_idle_for(fake_now,quiet_us) && gw_board_uart_start_tx(data,length);
}
int gw_board_uart_tx_poll(uint64_t *completed_us) {
    int rc=tx_result; if(rc) { *completed_us=tx_completed; tx_result=0; } return rc;
}
void gw_board_sensor_publish(uint8_t stream,const gw_sample_t *sample) {
    assert(stream==GW_FORCE); fake_force_latest=*sample; ++fake_force_published;
}
