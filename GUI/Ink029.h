// HINK-E029A14-A1. Coordinates are landscape, physical scan lines are 128 pixels.
#include "InkDigits.h"

static const char* const weekdays[] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
};
static const char* const months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

static void InkText(Adafruit_GFX* g, int cx, int base, uint16_t ink, const char* s) {
    GFX_setTextColor(g, ink, GFX_WHITE);
    GFX_drawUTF8(g, cx - GFX_getUTF8Width(g, s) / 2, base, s);
}

static void InkPower(Adafruit_GFX* g, int cx, int y, uint16_t mv) {
    char text[10] = "-- V";
    const int level = BatteryPercent(mv);
    const bool low = mv && level <= 15;
    const uint16_t color = low ? GFX_RED : GFX_BLACK;
    if (mv) {
        unsigned cv = (mv + 5u) / 10u;
        snprintf(text, sizeof text, "%u.%02u V", cv / 100, cv % 100);
    }
    int w = GFX_getUTF8Width(g, text);
    int x = cx + (w - 17) / 2;
    InkText(g, cx - 14, y + 4, color, text);
    GFX_drawRoundRect(g, x, y - 5, 20, 11, 3, color);
    GFX_drawFastVLine(g, x + 21, y - 2, 5, color);
    if (level && !low) GFX_fillRoundRect(g, x + 2, y - 3, (16 * level + 99) / 100, 7, 1, color);
}

// The full frame and the differential update share exactly the same native bits.
ink_cell_t InkClockCell(unsigned digit,bool plain) {
    if (plain) return (ink_cell_t){222,32,48,80,ink_large[digit%10]};
    return (ink_cell_t){INK_UNIT_X,INK_CELL_Y,INK_CELL_W,INK_CELL_H,ink_clock[digit%10]};
}
static void InkClockNumber(Adafruit_GFX* g,int x,int digit,bool plain) {
    ink_cell_t c=InkClockCell(digit,plain);
    for (unsigned col=0;col<c.w;col++)
        for (unsigned row=0;row<c.h;row++) {
            unsigned i=col*c.h+c.h-1-row;
            if (!(c.bits[i/8] & (128>>(i%8)))) GFX_drawPixel(g,x+col,c.y+row,GFX_BLACK);
        }
}

static void InkNumber(Adafruit_GFX* g, int x, int y, int digit) {
    for (int i = 0; i < 32 * 50; i++)
        if (ink_digits[digit][i / 8] & (128 >> (i % 8)))
            GFX_drawPixel(g, x + i % 32, y + i / 32, GFX_BLACK);
}

static void InkFace(Adafruit_GFX* g,int x,int y,int mood) {
    GFX_fillCircle(g,x,y,10,GFX_BLACK);
    GFX_fillCircle(g,x,y,8,GFX_WHITE);
    for(int i=-1;i<=1;i+=2) GFX_fillRect(g,x+3*i-1,y-4,2,3,GFX_BLACK);
    for(int i=-4;i<=4;i++) {
        int d=abs(i)==4?2:abs(i)==3?1:0;
        int top=mood==1?4-d:mood==2?3:2+d;
        GFX_drawFastVLine(g,x+i,y+top,2,GFX_BLACK);
    }
}

// Grid-fitted 6 x 9 figures. One clean stroke per stem at native resolution.
static void InkDay(Adafruit_GFX* g,int cx,int cy,int day,bool today) {
    static const uint8_t shapes[10][9]={
        {30,33,33,33,33,33,33,33,30}, {4,12,20,4,4,4,4,4,31},
        {30,33,1,1,2,4,8,16,63}, {30,33,1,2,14,1,1,33,30},
        {2,6,10,18,34,63,2,2,2}, {63,32,32,62,1,1,1,33,30},
        {14,16,32,32,62,33,33,33,30}, {63,1,2,2,4,4,8,8,8},
        {30,33,33,33,30,33,33,33,30}, {30,33,33,33,31,1,1,2,28}
    };
    int x=cx+(day<10?-3:1);
    do {
        for(int y=0;y<9;y++) for(int k=0;k<6;k++)
            if(shapes[day%10][y]&(32>>k))
                GFX_drawPixel(g,x+k,cy+y-4,today?GFX_WHITE:GFX_BLACK);
        x-=8;
    } while((day/=10));
}

static void InkCalendarAir(Adafruit_GFX* g,const air_t* a) {
    GFX_drawFastHLine(g,7,100,282,GFX_BLACK);
    if(!a->valid) { InkText(g,148,118,GFX_BLACK,"Waiting for sensor"); return; }
    char text[16];
    int v=a->temp10;
    InkFace(g,16,114,temp_mood(v));
    InkFace(g,97,114,rh_mood(a->rh10));
    snprintf(text,sizeof text,"%s%d.%d",v<0?"-":"",abs(v)/10,abs(v)%10);
    GFX_setTextColor(g,GFX_BLACK,GFX_WHITE);
    GFX_drawUTF8(g,31,118,text);
    int deg=34+GFX_getUTF8Width(g,text);
    GFX_drawCircle(g,deg,110,2,GFX_BLACK);
    GFX_drawUTF8(g,deg+4,118,"C");
    snprintf(text,sizeof text,"%u%%",(a->rh10+5u)/10u);
    GFX_drawUTF8(g,112,118,text);
    const char* labels[]={"eCO2","TVOC","HCHO"};
    unsigned values[]={a->eco2,a->tvoc,a->hcho};
    for(int i=0;i<3;i++) {
        int x=168+49*i;
        InkText(g,x,111,GFX_BLACK,labels[i]);
        snprintf(text,sizeof text,"%u",values[i]);
        InkText(g,x,124,GFX_BLACK,text);
    }
}

static void InkCalendar(Adafruit_GFX* g, const tm_t* t, const gui_data_t* data) {
    int year = t->tm_year + YEAR0, week = data->week_start;
    int first = (get_first_day_week(year, t->tm_mon + 1) + 7 - week) % 7;
    int days = get_last_day(year, t->tm_mon), rows = (first + days + 6) / 7;
    char text[16];
    bool air=!data->plain_clock;
    int top=air?2:5, cap=air?18:22, num_y=air?22:31;
    GFX_drawRoundRect(g,6,top,92,air?83:95,10,GFX_BLACK);
    GFX_fillRoundRect(g,6,top,92,cap,8,GFX_RED);
    GFX_fillRect(g,6,top+8,92,cap-8,GFX_RED);
    InkText(g,52,top+cap/2+4,GFX_WHITE,weekdays[t->tm_wday]);
    if(t->tm_mday>=10) InkNumber(g,18,num_y,t->tm_mday/10);
    InkNumber(g,t->tm_mday>=10?54:36,num_y,t->tm_mday%10);
    snprintf(text,sizeof text,"%s %d",months[t->tm_mon],year);
    InkText(g,52,air?82:94,GFX_BLACK,text);
    InkPower(g,52,air?92:114,data->voltage);
    if(air) InkCalendarAir(g,&data->air);

    const int grid_left=120, pitch=26;
    for (int col = 0; col < 7; col++) {
        int wd = (week + col) % 7;
        char short_name[] = {weekdays[wd][0], weekdays[wd][1], 0};
        InkText(g, grid_left + pitch*col, air?12:17, wd == 6 || wd == 0 ? GFX_RED : GFX_BLACK, short_name);
    }
    GFX_drawFastHLine(g,108,air?17:23,181,GFX_BLACK);
    for (int day = 1; day <= days; day++) {
        int index = first + day - 1;
        int x = grid_left + pitch*(index % 7);
        int y = (air?18:26) + (2*(index/7)+1)*(air?80:98)/(2*rows);
        bool today = day == t->tm_mday;
        int r=air && rows==6?6:7;
        if(today) GFX_fillRoundRect(g,x-11,y-r,23,2*r+1,r,GFX_RED);
        InkDay(g,x,y,day,today);
    }
}

static void Ink029(Adafruit_GFX* g, const tm_t* t, const gui_data_t* data) {
    GFX_setRotation(g, GFX_ROTATE_90);
    GFX_setFont(g, u8g2_font_wqy9_t_lunar);
    GFX_setFontMode(g, 1);
    if (t->tm_year + YEAR0 < 2025 || (t->tm_year + YEAR0 == 2025 && !t->tm_mon)) {
        InkPower(g, 252, 17, data->voltage);
        InkText(g, 148, 61, GFX_RED, "Set the time");
        InkText(g, 148, 82, GFX_BLACK, "Connect to Paper to sync");
        return;
    }
    if (data->mode == MODE_CALENDAR) {
        InkCalendar(g, t, data);
    } else if (data->mode == MODE_CLOCK) {
        if (data->plain_clock) {
            char date[32];
            snprintf(date,sizeof date,"%s, %s %d",weekdays[t->tm_wday],months[t->tm_mon],t->tm_mday);
            GFX_setTextColor(g,GFX_RED,GFX_WHITE);
            GFX_drawUTF8(g,27,22,date);
            InkPower(g,235,18,data->voltage);
            InkClockNumber(g,26,t->tm_hour/10,true);
            InkClockNumber(g,82,t->tm_hour%10,true);
            GFX_fillCircle(g,148,55,5,GFX_RED);
            GFX_fillCircle(g,148,89,5,GFX_RED);
            InkClockNumber(g,166,t->tm_min/10,true);
            InkClockNumber(g,222,t->tm_min%10,true);
            return;
        }
        const air_t* a = &data->air;
        char text[36];
        snprintf(text,sizeof text,"%.3s, %s %d",weekdays[t->tm_wday],months[t->tm_mon],t->tm_mday);
        GFX_setTextColor(g,GFX_RED,GFX_WHITE);
        GFX_drawUTF8(g,12,18,text);
        InkPower(g,177,14,data->voltage);
        InkClockNumber(g,11,t->tm_hour/10,false);
        InkClockNumber(g,58,t->tm_hour%10,false);
        GFX_fillCircle(g,112,50,4,GFX_RED);
        GFX_fillCircle(g,112,78,4,GFX_RED);
        InkClockNumber(g,124,t->tm_min/10,false);
        InkClockNumber(g,INK_UNIT_X,t->tm_min%10,false);
        GFX_drawFastVLine(g,224,9,110,GFX_BLACK);
        if (a->valid) {
            int v=a->temp10;
            InkFace(g,29,113,temp_mood(v));
            InkFace(g,133,113,rh_mood(a->rh10));
            snprintf(text,sizeof text,"%s%d.%d",v<0?"-":"",abs(v)/10,abs(v)%10);
            GFX_setTextColor(g,GFX_BLACK,GFX_WHITE);
            GFX_drawUTF8(g,46,117,text);
            int deg=49+GFX_getUTF8Width(g,text);
            GFX_drawCircle(g,deg,109,2,GFX_BLACK);
            GFX_drawUTF8(g,deg+4,117,"C");
            snprintf(text,sizeof text,"%u.%u%%",a->rh10/10u,a->rh10%10u);
            GFX_drawUTF8(g,150,117,text);
        } else InkText(g,112,117,GFX_BLACK,"No sensor");
        const int sensor_center = 253;
        const char* labels[]={"eCO2","TVOC","HCHO"};
        unsigned values[]={a->eco2,a->tvoc,a->hcho};
        for(int i=0;i<3;i++){
            const uint16_t ink=GFX_BLACK;
            InkText(g,sensor_center,16+40*i,ink,labels[i]);
            if (a->valid) snprintf(text,sizeof text,"%u",values[i]);
            else strcpy(text,"--");
            GFX_setFont(g,u8g2_font_helvB14_tn);
            InkText(g,sensor_center,35+40*i,ink,text);
            GFX_setFont(g,u8g2_font_wqy9_t_lunar);
        }
    }
}
