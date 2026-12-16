#include "Voc21.h"
#include "nrf.h"
#include "nrf_gpio.h"
#include "nrf_nvic.h"
#include "app_error.h"

static voc_parser_t parser;
static volatile uint8_t voc_frame[VOC_LEN];
static volatile uint32_t voc_count, voc_errors, voc_seconds, voc_last;
static volatile uint32_t sequence;

void UARTE0_UART0_IRQHandler(void) {
    if (NRF_UART0->EVENTS_ERROR) {
        NRF_UART0->EVENTS_ERROR=0;
        NRF_UART0->ERRORSRC=NRF_UART0->ERRORSRC;
        ++voc_errors;
        parser.used=0;
    }
    if (NRF_UART0->EVENTS_RXDRDY) {
        NRF_UART0->EVENTS_RXDRDY=0;
        uint8_t frame[VOC_LEN];
        if (voc_push(&parser,(uint8_t)NRF_UART0->RXD,frame)) {
            ++sequence;
            for(unsigned i=0;i<VOC_LEN;++i) voc_frame[i]=frame[i];
            voc_last=voc_seconds;
            ++voc_count;
            ++sequence;
        }
    }
}

static volatile bool running;
void voc_enable(bool enabled) {
    if (enabled==running) return;
    if (!enabled) {
        running=false;
        APP_ERROR_CHECK(sd_nvic_DisableIRQ(UARTE0_UART0_IRQn));
        NRF_UART0->INTENCLR=UART_INTENSET_RXDRDY_Msk|UART_INTENSET_ERROR_Msk;
        NRF_UART0->TASKS_STOPRX=1;
        NRF_UART0->ENABLE=0;
        NRF_UART0->PSEL.RXD=0xffffffffu;
        nrf_gpio_cfg_default(VOC_RX);
        parser.used=0;
        voc_count=0;
        return;
    }
    running=true;
    nrf_gpio_cfg_input(VOC_RX,NRF_GPIO_PIN_NOPULL);
    NRF_UART0->PSEL.RXD=VOC_RX;
    NRF_UART0->PSEL.TXD=0xffffffffu;
    NRF_UART0->BAUDRATE=UART_BAUDRATE_BAUDRATE_Baud9600;
    NRF_UART0->CONFIG=0;
    NRF_UART0->ENABLE=UART_ENABLE_ENABLE_Enabled;
    NRF_UART0->EVENTS_RXDRDY=0;
    NRF_UART0->EVENTS_ERROR=0;
    NRF_UART0->INTENSET=UART_INTENSET_RXDRDY_Msk|UART_INTENSET_ERROR_Msk;
    APP_ERROR_CHECK(sd_nvic_SetPriority(UARTE0_UART0_IRQn,6));
    APP_ERROR_CHECK(sd_nvic_EnableIRQ(UARTE0_UART0_IRQn));
    NRF_UART0->TASKS_STARTRX=1;
}

static bool snapshot(uint8_t *out) {
    // Never spin in an interrupt. The next tick will retry a concurrent update.
    uint32_t start=sequence;
    if (!running || (start & 1) || !voc_count || (uint32_t)(voc_seconds-voc_last)>=6) return false;
    for(unsigned i=0;i<VOC_LEN;++i) out[i]=voc_frame[i];
    return start==sequence;
}
bool voc_tick(uint8_t *out) {
    ++voc_seconds;
    return voc_seconds%3==0 && snapshot(out);
}
air_t voc_read(void) {
    uint8_t f[VOC_LEN];
    return snapshot(f) ? voc_decode(f) : (air_t){0};
}
