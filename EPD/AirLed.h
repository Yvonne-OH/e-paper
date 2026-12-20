#ifndef AIR_LED_H
#define AIR_LED_H
#include "Voc21.h"
#include "EPD_config.h"

// QFN48 package pins 19, 20, 21. GPIO numbers differ from package numbers.
enum { LED_RED_PIN=16, LED_GREEN_PIN=17, LED_BLUE_PIN=18, LED_NONE=0xff };
enum { LED_NORMAL_SECONDS=500, LED_ALERT_SECONDS=120, LED_WAIT_SECONDS=500 };
typedef struct { uint16_t wait; uint8_t last; } led_state_t;
static inline bool led_reserved(uint8_t p) {
    return (p>=LED_RED_PIN && p<=LED_BLUE_PIN) || p==25 || p==26;
}
static inline bool led_pins_free(const epd_config_t *c) {
    const uint8_t pins[]={c->mosi_pin,c->sclk_pin,c->cs_pin,c->dc_pin,c->rst_pin,
        c->busy_pin,c->bs_pin,c->wakeup_pin,c->led_pin,c->en_pin};
    for(unsigned i=0;i<sizeof pins;i++) if(led_reserved(pins[i])) return false;
    return true;
}
// Called once per second. A transition always takes priority over the countdown.
static inline uint8_t led_due(led_state_t *s, bool enabled, air_t a) {
    if(!enabled) { *s=(led_state_t){0}; return LED_NONE; }
    uint8_t pin=!a.valid ? LED_BLUE_PIN : (air_flags(a)&28u) ? LED_RED_PIN : LED_GREEN_PIN;
    if(pin==s->last && s->wait) { --s->wait; return LED_NONE; }
    s->last=pin;
    s->wait=(pin==LED_GREEN_PIN ? LED_NORMAL_SECONDS :
             pin==LED_RED_PIN ? LED_ALERT_SECONDS : LED_WAIT_SECONDS)-1;
    return pin;
}
#endif
