#ifndef VOC21_H
#define VOC21_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef struct {
    uint16_t tvoc, hcho, eco2;
    int16_t temp10;
    uint16_t rh10;
    bool valid;
} air_t;

static inline unsigned temp_mood(int v) {
    return v>=200 && v<=260 ? 1 : v>=180 && v<=280 ? 2 : 3;
}
static inline unsigned rh_mood(int v) {
    return v>=400 && v<=600 ? 1 : v>=300 && v<=700 ? 2 : 3;
}

// Instantaneous UI reminders, not time-averaged exposure measurements.
static inline unsigned air_flags(air_t a) {
    if (!a.valid) return 0;
    unsigned t=temp_mood(a.temp10), h=rh_mood(a.rh10);
    unsigned mood=t>h?t:h;
    return mood | (a.eco2>1000 ? 4u:0) | (a.tvoc>600 ? 8u:0) | (a.hcho>80 ? 16u:0);
}

enum { VOC_LEN = 12, VOC_RX = 26 };
typedef struct { uint8_t bytes[VOC_LEN], used; } voc_parser_t;

static inline uint16_t voc_word(const uint8_t *p) { return (uint16_t)((p[0]<<8)|p[1]); }
static inline air_t voc_decode(const uint8_t *p) {
    uint8_t sum=0;
    for (unsigned i=0;i<VOC_LEN;i++) sum+=p[i];
    air_t a={voc_word(p+1),voc_word(p+3),voc_word(p+5),(int16_t)voc_word(p+7),voc_word(p+9),false};
    a.valid = p[0]==0x2c && sum==0 && a.rh10<=1000;
    return a;
}

// Rescan the suffix on failure: a payload may contain another 0x2c.
static inline bool voc_push(voc_parser_t *s,uint8_t b,uint8_t *out) {
    if (!s->used && b!=0x2c) return false;
    s->bytes[s->used++]=b;
    if (s->used<VOC_LEN) return false;
    if (voc_decode(s->bytes).valid) {
        memcpy(out,s->bytes,VOC_LEN);
        s->used=0;
        return true;
    }
    unsigned skip=1;
    while(skip<VOC_LEN && s->bytes[skip]!=0x2c) ++skip;
    s->used=VOC_LEN-skip;
    memmove(s->bytes,s->bytes+skip,s->used);
    return false;
}
void voc_enable(bool enabled);
bool voc_tick(uint8_t *out);
air_t voc_read(void);
#endif
