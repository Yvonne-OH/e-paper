#ifndef __GUI_H
#define __GUI_H

#include "Adafruit_GFX.h"
#include "Voc21.h"

typedef enum {
    MODE_PICTURE = 0,
    MODE_CALENDAR = 1,
    MODE_CLOCK = 2,
} display_mode_t;

typedef struct {
    display_mode_t mode;
    uint16_t color;
    uint16_t width;
    uint16_t height;
    uint32_t timestamp;
    uint8_t week_start;  // 0: Sunday, 1: Monday
    int8_t temperature;
    uint16_t voltage;
    char ssid[20];
    air_t air;
    bool plain_clock;
    uint8_t weather; // WMO code + 1, zero when unavailable
    int16_t out10;
    char city[3];
    uint8_t links;
    const int8_t* days;
    const char* pin;
} gui_data_t;

enum { INK_CELL_W = 42, INK_CELL_H = 80, INK_UNIT_X = 171, INK_CELL_Y = 24,
       INK_CELL_BYTES = INK_CELL_W * INK_CELL_H / 8 };
typedef struct { unsigned x,y,w,h; const uint8_t *bits; } ink_cell_t;
ink_cell_t InkClockCell(unsigned digit,bool plain);

// Approximation for a nominal 3 V coin cell, based on measured VDD.
uint8_t BatteryPercent(uint16_t voltage);
void DrawGUI(gui_data_t* data, buffer_callback callback, void* callback_data);

#endif
