#ifndef AIR_SCHEDULE_H
#define AIR_SCHEDULE_H
#include "EPD_config.h"
#include "GUI.h"

// All fixed clock intervals coincide with existing full updates.
static inline bool valid_period(uint8_t n) {
    return n==5 || n==10 || n==15 || n==30 || n==60 || n==120;
}
static inline uint8_t air_period(const epd_config_t *c) {
    if(c->display_mode==MODE_CALENDAR)
        return valid_period(c->calendar_min) ? c->calendar_min : 60;
    return valid_period(c->clock_min) ? c->clock_min : 0;
}
static inline bool air_enabled(const epd_config_t *c) {
    return (c->display_mode==MODE_CALENDAR ? c->calendar_disabled : c->air_disabled)!=0xa5;
}
static inline bool calendar_due(const epd_config_t *c,uint32_t t) {
    if(c->display_mode!=MODE_CALENDAR) return false;
    return t%(air_enabled(c)?60u*air_period(c):86400u)==0;
}
static inline bool air_refresh(const epd_config_t *c,uint32_t t,uint32_t sampled) {
    unsigned period=air_period(c);
    if (!sampled || t<sampled || !period) return true;
    return t/(period*60u)!=sampled/(period*60u);
}
// Legacy records end at byte 15. The new word is FF after reading an old record.
static inline void air_defaults(epd_config_t *c) {
    if(c->calendar_disabled==0xff) c->calendar_disabled=c->air_disabled==0xa5?0xa5:0;
    if(!valid_period(c->calendar_min)) c->calendar_min=60;
    if(!valid_period(c->clock_min)) c->clock_min=0;
}
static inline bool air_apply(epd_config_t *c,const uint8_t *cmd,unsigned len) {
    if(len<8 || len>11 || cmd[7]>1 || (len>=9 && cmd[8]>1)) return false;
    bool cal=cmd[6]==MODE_CALENDAR;
    if(!cal && cmd[6]!=MODE_CLOCK) return false;
    if(len>=10 && !valid_period(cmd[9]) && (cal || cmd[9])) return false;
    if(len==11 && (!cal || cmd[10]>1)) return false;
    uint8_t off=cmd[7]?0:0xa5;
    if(cal) {
        c->calendar_disabled=off;
        if(len>=10) c->calendar_min=cmd[9];
        if(len==11) c->week_start=cmd[10];
    } else {
        c->air_disabled=off;
        if(len>=10) c->clock_min=cmd[9];
    }
    if(len>=9) c->led_disabled=cmd[8]?0:0xa5;
    return true;
}
#endif
