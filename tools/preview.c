// Adapter for both local C tests and the offline WebAssembly preview.
#include "GUI.h"
#include <stdio.h>

static air_t air;
static bool plain_clock;
static int out10, weather, city;
static uint8_t links;
static int8_t days[9];
#ifdef __wasm__
__attribute__((export_name("setLinks")))
#endif
void setLinks(int state,int i,int code,int lo,int hi){
    links=state;
    if((unsigned)i<3){days[3*i]=code;days[3*i+1]=lo;days[3*i+2]=hi;}
}
#ifdef __wasm__
__attribute__((export_name("setWeather")))
#endif
void setWeather(int t,int code,int tag){city=tag;out10=t;weather=code>=0 && code<100?code+1:0;}
#ifdef __wasm__
__attribute__((export_name("setAir")))
#endif
unsigned setAir(int valid,int tvoc,int hcho,int eco2,int temp,int rh) {
    plain_clock=valid<0;
    air=(air_t){tvoc,hcho,eco2,temp,rh,valid>0};
    return air_flags(air);
}

static uint8_t pixels[128 * 296];

static void page(void* unused, uint8_t* black, uint8_t* red, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    (void)unused;
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            const int offset = j * (w / 8) + i / 8, bit = 128 >> (i % 8);
            // Undo clockwise rotation into native 128 x 296 panel memory.
            pixels[(127 - x - i) * 296 + y + j] = !(red[offset] & bit) ? 2 : !(black[offset] & bit);
        }
    }
}

uint8_t* render(uint32_t local_epoch, int mode, int week, int mv) {
    gui_data_t data = {.city={city&255,city>>8,0},.links=links,.days=days,.weather=weather,.out10=out10,.air=air,.plain_clock=plain_clock,.width = 128, .height = 296, .color = 2, .mode = mode,
                       .timestamp = local_epoch, .week_start = week, .voltage = mv};
    DrawGUI(&data, page, NULL);
    return pixels;
}

#if !defined(__wasm__) && !defined(INK_TEST)
int main(int argc, char **argv) {
    if (argc != 4 && argc != 5 && argc != 10) return 2;
    if (argc!=10 && atoi(argv[2])==1) setAir(-1,0,0,0,0,0);
    if (argc==10) setAir(1,atoi(argv[5]),atoi(argv[6]),atoi(argv[7]),atoi(argv[8]),atoi(argv[9]));
    render(strtoul(argv[1], NULL, 10), atoi(argv[2]), atoi(argv[3]), argc >= 5 ? atoi(argv[4]) : 0);
    return fwrite(pixels, 1, sizeof pixels, stdout) == sizeof pixels ? 0 : 1;
}
#endif
