#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "InkRefresh.h"

uint8_t* render(uint32_t local_epoch, int mode, int week, int mv);

unsigned setAir(int,int,int,int,int,int);
void setWeather(int,int,int);
void setLinks(int,int,int,int,int);
static void check(bool plain) {
    setAir(plain?-1:1,4,0,358,271,331);
    const uint32_t start = 1797379200u; // 2026-12-16 00:00
    uint8_t visible[296*128];
    unsigned driven=0, total=0;
    int full = 0, partial = 0, streak = 0;
    uint8_t lut[100];
    ink_clean_lut(lut);
    for (int i=0; i<100; ++i) {
        if (i!=0 && i!=10 && (i<50 || i>53)) assert(lut[i]==0);
    }
    for (int white=0; white<=1; ++white) {
        int balance=0;
        for (int phase=0; phase<4; ++phase) {
            int drive=(lut[white*10] >> (6-2*phase)) & 3;
            assert(drive == 1 || drive == 2);
            balance += (drive==1 ? 1 : -1) * lut[50+phase];
            if (phase==3) assert(drive==1+white);
        }
        assert(balance==0);
    }
    assert(!ink_partial_due(0, start+60, 25));
    assert(!ink_partial_due(start, start+120, 25));
    assert(!ink_partial_due(start, start+60, 15));
    assert(!ink_partial_due(start, start+60, 33));
    assert(ink_partial_due(start+25, start+60, 25));
    for (int minute=0; minute<=1440; ++minute) {
        uint32_t now = start + minute * 60u;
        const uint8_t* target = render(now, MODE_CLOCK, 0, 2940);
        if (ink_partial_due(now-60, now, 25)) {
            assert(++streak <= 2);
            ink_cell_t cell = InkClockCell(minute%10,plain);
            const uint8_t *b=cell.bits;
            const uint8_t *old=InkClockCell((minute-1)%10,plain).bits;
            int refreshed = 0;
            for (int i=0; i<(int)(cell.w*cell.h/8); i++) {
                for (int j=0; j<8; ++j) {
                    int bit = i*8 + j;
                    int x = cell.x + bit/cell.h;
                    int y = cell.y + cell.h - 1 - (bit%cell.h);
                    int at = y*296+x;
                    assert(visible[at]!=2 && target[at]!=2);
                    bool hold=(ink_hold_mask(old[i],b[i]) & (128>>j))!=0;
                    assert(hold==(visible[at]==0 && target[at]==0));
                    ++total;
                    if(hold) continue;
                    ++driven;
                    visible[at] = !(b[i] & (128>>j));
                    ++refreshed;
                }
            }
            assert(refreshed > 0 && refreshed < cell.w*cell.h && !memcmp(visible, target, sizeof visible));
            ++partial;
        } else {
            streak = 0;
            assert(minute%5==0 || minute%5==3);
            memcpy(visible, target, sizeof visible);
            if (minute<1440) ++full;
        }
    }
    printf("White pixels held: %.1f%% of cell area\n",100.0*(total-driven)/total);
    assert(full==576 && partial==864);
    printf("24h clock: %d full, %d partial, all frames identical, midnight OK\n",full,partial);
}

int main(void) {
    check(false); check(true);
    setWeather(-39,0,0x4a42);
    setLinks(31,0,0,-8,2);
    check(false); check(true);
}
