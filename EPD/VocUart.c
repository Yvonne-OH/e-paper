// nRF52811 is the sole bus master. Only scheduler jobs run a transaction.
#include "Voc21.h"
#include "PaperLink.h"
#include "EPD_service.h"
#include "main.h"
#include "app_scheduler.h"
#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "nrf_nvic.h"
#include "nrf_soc.h"
#include "app_error.h"

enum { TX=25, RX=26, OP_INFO=0x42, OP_DATA=0x43, OP_READ=0x44 };
static uint8_t pending[BR_LIMIT+7], sample[7], buffer[BR_REPLY], cache[12];
static volatile unsigned used, seconds, voc_count, voc_errors;
static volatile bool ready, active, queued;
static volatile uint8_t status, flags;
static uint16_t length;
static uint8_t seq;
static bool enabled;
static volatile bool valid;
static ble_epd_t *client;
static uint8_t lastOp;
uint8_t outdoor[15]={0,0,255};
uint8_t links; // bit 0 checked, bit 1 valid UART reply, bit 2 Wi-Fi configured, bit 3 connected


void UARTE0_UART0_IRQHandler(void) {
    if(NRF_UART0->EVENTS_ERROR) {
        NRF_UART0->EVENTS_ERROR=0;
        NRF_UART0->ERRORSRC=NRF_UART0->ERRORSRC;
        ++voc_errors; used=0;
    }
    if(NRF_UART0->EVENTS_RXDRDY) {
        NRF_UART0->EVENTS_RXDRDY=0;
        uint8_t b=NRF_UART0->RXD;
        if(!used && b==BR_READY) ready=true;
        if(used<BR_REPLY && (used || b==BR_RESP)) {
            buffer[used]=b;
            ++used;
        }
    }
}
void voc_enable(bool on) {
    enabled=on;
    if(!on) valid=false;
    if(!active) {nrf_gpio_pin_set(TX);nrf_gpio_cfg_output(TX);}
}
bool voc_tick(uint8_t *out) {
    ++seconds;
    if(!valid || seconds%3) return false;
    memcpy(out,cache,12);
    return true;
}
air_t voc_read(void) {return valid?voc_decode(cache):(air_t){0};}

static void report(ble_epd_t *epd,uint8_t op,uint8_t code) {
    bool extended=epd->max_data_len>=22 && outdoor[2]<100;
    uint8_t msg[22]={OP_INFO,extended?3:2,op,code,flags,seq};
    memcpy(msg+6,outdoor,13);
    msg[19]=links;
    memcpy(msg+20,outdoor+13,2);
    (void)ble_epd_string_send(epd,msg,extended?22:20);
}
static void transact(ble_epd_t *epd,uint8_t cmd) {
    app_feed_wdt();
    active=true;
    uint8_t *p=cmd==BR_SAVE?pending:sample;
    unsigned n=cmd==BR_SAVE?length:0;
    p[0]=BR_REQ; p[1]=++seq; p[2]=cmd; p[3]=n; p[4]=n>>8;
    bridge_seal(p,5+n);
    if(cmd!=BR_SAVE) outdoor[2]=255;
    links=(links&12)|1;
    status=1; flags=0; used=0; ready=false;
    // Keep P0.25 under GPIO control for the wake pulse. Enabling the
    // UART first routes its idle level onto this pin and masks the pulse.
    nrf_gpio_pin_clear(TX);
    nrf_delay_ms(80);
    nrf_gpio_pin_set(TX);
    nrf_gpio_cfg_input(RX,NRF_GPIO_PIN_PULLUP);
    NRF_UART0->PSEL.RXD=RX;
    NRF_UART0->PSEL.TXD=TX;
    NRF_UART0->BAUDRATE=UART_BAUDRATE_BAUDRATE_Baud9600;
    NRF_UART0->CONFIG=0;
    NRF_UART0->ENABLE=4;
    NRF_UART0->EVENTS_RXDRDY=NRF_UART0->EVENTS_ERROR=0;
    NRF_UART0->INTENSET=UART_INTENSET_RXDRDY_Msk|UART_INTENSET_ERROR_Msk;
    APP_ERROR_CHECK(sd_nvic_SetPriority(UARTE0_UART0_IRQn,6));
    APP_ERROR_CHECK(sd_nvic_EnableIRQ(UARTE0_UART0_IRQn));
    NRF_UART0->TASKS_STARTRX=1;
    unsigned start=seconds;
    while(!ready && seconds-start<4) sd_app_evt_wait();
    if(!ready) goto done;
    used=0;
    NRF_UART0->TASKS_STARTTX=1;
    for(unsigned i=0;i<n+7;i++) {
        NRF_UART0->EVENTS_TXDRDY=0;
        NRF_UART0->TXD=p[i];
        while(!NRF_UART0->EVENTS_TXDRDY) if(seconds-start>=6) goto done;
    }
    status=2;
    while(used<BR_REPLY && seconds-start<28) sd_app_evt_wait();
    if(used==BR_REPLY) {
        status=3;
        if(buffer[1]!=seq || bridge_crc(buffer,BR_REPLY)) goto done;
        flags=buffer[3];
        links|=2;
        if(cmd!=BR_SAVE){
            memcpy(outdoor,buffer+20,sizeof outdoor);
            links=3 | ((flags&BR_NET_ENABLED)?4:0) | ((flags&BR_WIFI)?8:0);
        } else if(flags&BR_STORED){links=3; outdoor[2]=255; outdoor[12]=0;}
        status=buffer[2];
        if(cmd==BR_SAMPLE && !status) {
            if(!(flags&BR_AIR) || !voc_decode(buffer+4).valid) {status=4;goto done;}
            memcpy(cache,buffer+4,12);
            ++voc_count;
            valid=enabled;
            (void)ble_epd_string_send(epd,cache,12);
        }
        uint32_t t;
        memcpy(&t,buffer+16,4);
        if((flags&BR_CLOCK) && t>=1738368000u && t<2556144000u) set_timestamp(t);
    }
done:
    if(cmd==BR_SAMPLE && status) valid=false;
    NRF_UART0->TASKS_STOPTX=1;
    NRF_UART0->TASKS_STOPRX=1;
    NRF_UART0->INTENCLR=UART_INTENSET_RXDRDY_Msk|UART_INTENSET_ERROR_Msk;
    sd_nvic_DisableIRQ(UARTE0_UART0_IRQn);
    NRF_UART0->ENABLE=0;
    NRF_UART0->PSEL.TXD=NRF_UART0->PSEL.RXD=0xffffffff;
    nrf_gpio_cfg_default(RX);
    nrf_gpio_pin_set(TX);
    active=false;
    report(epd,cmd,status);
}
void bridge_sample(ble_epd_t *epd,bool air) {transact(epd,air?BR_SAMPLE:BR_WEATHER);}
static void job(void *data,uint16_t size) {
    transact(client,lastOp);
    length=0;
    queued=false;
}
void bridge_disconnect(void){ if(!queued) length=0; }
void bridge_write(ble_epd_t *epd,const uint8_t *p,unsigned n) {
    if(*p==OP_INFO){report(epd,0,status);return;}
    if(queued || active){report(epd,0,5);return;}
    if(*p==OP_DATA) {
        ble_gap_conn_sec_t sec;
        if(sd_ble_gap_conn_sec_get(epd->conn_handle,&sec)!=NRF_SUCCESS ||
           sec.sec_mode.sm!=1 || sec.sec_mode.lv<3 || sec.encr_key_size!=16){
            length=0;
            report(epd,BR_SAVE,10);
            return;
        }
        if(n<=2 || n>20) goto bad;
        unsigned offset=(p[1]&127)*18;
        if(!offset) length=0;
        if(offset!=length || length+n-2>BR_LIMIT) goto bad;
        memcpy(pending+5+length,p+2,n-2);
        length+=n-2;
        if(!(p[1]&128)) return;
    }
    client=epd;
    lastOp=*p==OP_DATA?BR_SAVE:BR_SAMPLE;
    queued=true;
    if(app_sched_event_put(NULL,0,job)==NRF_SUCCESS) return;
    queued=false;
bad:
    length=0;
    report(epd,0,6);
}
