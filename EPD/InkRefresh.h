#ifndef INK_REFRESH_H
#define INK_REFRESH_H
#include <stdint.h>
#include <stdbool.h>
#include "GUI.h"

// Full at :00, :03, :05, :08, ... so the minute tens always change on a
// full frame, and this three-colour panel gets at most two local cycles.
static inline bool ink_partial_due(uint32_t previous, uint32_t now, int8_t temperature) {
    unsigned slot = now / 60 % 5;
    return previous >= 1738368000u && now / 60 == previous / 60 + 1 &&
           slot != 0 && slot != 3 && temperature >= 16 && temperature <= 32;
}

// Native glyph bits are 1 for white. RAM2=1 selects the idle LUT rows.
// Only the union of old and new strokes gets the balanced cleaning cycle.
static inline uint8_t ink_hold_mask(uint8_t old_bits, uint8_t new_bits) {
    return old_bits & new_bits;
}

// Ten-group HINK LUT. Short opposing pulses loosen the previous image, then
// drive the inverse and the target for equal durations. No VSH2 (red) phase.
// 00 and 01 = black and white in the cell. 10, 11 and VCOM remain at idle.
static inline void ink_clean_lut(uint8_t table[100]) {
    for (unsigned i = 0; i < 100; ++i) table[i] = 0;
    table[0] = 0x99;   // - + - +
    table[10] = 0x66;  // + - + -
    table[50] = table[51] = 4;
    table[52] = table[53] = 28;
}

typedef enum { INK_FULL, INK_PARTIAL, INK_UNSUPPORTED, INK_TIMEOUT } ink_result_t;
#endif
