#pragma once
#include <stdint.h>
#include <stddef.h>
enum { BR_READY=0x7e, BR_REQ=0xa5, BR_RESP=0xa6, BR_SAMPLE=1, BR_SAVE=2,
       BR_LIMIT=768, BR_WEATHER=3, BR_REPLY=37, BR_WIFI=1, BR_CLOCK=2, BR_HOME=4, BR_AIR=8,
       BR_STORED=16, BR_NET_ENABLED=32, BR_HOME_ENABLED=64, BR_NTP_ENABLED=128 };
static inline uint16_t bridge_crc(const uint8_t *p, size_t n) {
    uint16_t c=0xffff;
    while(n--) {
        c^=(uint16_t)*p++<<8;
        for(int j=0;j<8;++j) c=(uint16_t)((c<<1)^((c&0x8000)?0x1021:0));
    }
    return c;
}
static inline void bridge_seal(uint8_t *p,size_t n){
    uint16_t c=bridge_crc(p,n);
    p[n]=(uint8_t)(c>>8); p[n+1]=(uint8_t)c;
}
