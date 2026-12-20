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

static void InkNumber(Adafruit_GFX* g, int x, int y, int digit, bool compact) {
    for (int i = 0; i < 32 * 50; i++)
        if (ink_digits[digit][i / 8] & (128 >> (i % 8)))
            GFX_drawPixel(g, x + i % 32, y + (compact?(i/32)*9/10:i/32), GFX_BLACK);
}

static void InkFace(Adafruit_GFX* g,int x,int y,int mood,int r) {
    GFX_fillCircle(g,x,y,r,GFX_BLACK);
    GFX_fillCircle(g,x,y,r-2,GFX_WHITE);
    for(int i=-1;i<=1;i+=2) GFX_fillRect(g,x+3*i-1,y-4,2,3,GFX_BLACK);
    for(int i=-4;i<=4;i++) {
        if(r==8 && abs(i)==4) continue;
        int d=abs(i)==4?2:abs(i)==3?1:0;
        int top=(mood==1?4-d:mood==2?3:2+d)-(r==8?1:0);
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

// Hand-hinted 15 px symbols. Keep the lower strip clear of the minute cell.
static void InkWeatherIcon(Adafruit_GFX *g,int x,int y,int w){
    static const uint16_t glyphs[][15]={
        {0x180,0x1188,0x818,0x3e0,0x770,0x630,0xc18,0x6c1b,0xc18,0x630,0x770,0x3e0,0x818,0x1188,0x180},
        {0,0,0x7c0,0xfe0,0x1830,0x3018,0x781c,0x600e,0x6006,0x6006,0x300c,0x1ff8,0xff0,0,0},
        {0,0,0x1ff0,0x3ff8,0,0x7fc,0xffc,0,0x3fe0,0x3ff0,0,0xffe,0xffc,0,0},
        {0x7c0,0xfe0,0x1830,0x3018,0x781c,0x6006,0x6006,0x300c,0x1ff8,0,0x888,0x1998,0x1110,0x3330,0},
        {0x80,0x490,0x2a0,0x2082,0x388e,0x1c9c,0x7f0,0x3e0,0x7f0,0x1c9c,0x388e,0x2082,0x2a0,0x490,0x80},
        {0x78,0xf0,0x1e0,0x3c0,0x780,0xf00,0x1ffc,0x1ff8,0xf0,0x1e0,0x3c0,0x780,0x700,0x600,0x400}
    };
    int k=w==0?0:w<=3?1:w<=48?2:w<=67?3:w<=77?4:w<=82?3:w<=86?4:5;
    for(int j=0;j<15;j++) for(int i=0;i<15;i++)
        if(glyphs[k][j]&(1<<i)) GFX_drawPixel(g,x+7-i,y+j-7,k==0?GFX_RED:GFX_BLACK);
}

static const char *InkCity(const gui_data_t *d){
    return d->city[0] && d->city[1]?d->city:"--";
}
static void InkOutside(Adafruit_GFX *g,const gui_data_t* d,int x,int y){
    char text[12];
    InkText(g,x,y+4,GFX_RED,InkCity(d));
    InkWeatherIcon(g,x+24,y,d->weather-1);
    int v=d->out10;
    snprintf(text,sizeof text,"%d",(v+(v>=0?5:-5))/10);
    int end=x+40+GFX_getUTF8Width(g,text);
    GFX_setTextColor(g,GFX_BLACK,GFX_WHITE);
    GFX_drawUTF8(g,x+40,y+4,text);
    GFX_drawCircle(g,end+2,y-4,2,GFX_BLACK);
    GFX_drawUTF8(g,end+6,y+4,"C");
}

static void InkLinks(Adafruit_GFX* g,int cx,int y,int step,int state){
    static const uint16_t icon[3][14]={
        {96,112,120,3180,1656,1008,480,480,1008,1656,3180,120,112,96},
        {0,48,24,4092,4092,24,48,192,384,1023,1023,384,192,0},
        {0,1008,4092,7182,12291,1020,2046,3591,0,240,408,0,96,96}
    };
    int count=!!(state&16)+!!(state&2)+((state&10)==10);
    int x=cx-7;
    if(step<0) y+=(count-1)*step/2;
    else x-=(count-1)*step/2;
    for(int i=0;i<3;i++){
        if(!(i==0?(state&16):i==1?(state&2):((state&10)==10))) continue;
        for(int j=0;j<14;j++) for(int k=0;k<14;k++)
            if(icon[i][j]&(8192>>k)) GFX_drawPixel(g,x+k,y+j,i==0?GFX_RED:GFX_BLACK);
        if(step<0) y-=step; else x+=step;
    }
}

static void InkCalendar(Adafruit_GFX* g, const tm_t* t, const gui_data_t* data) {
    int year = t->tm_year + YEAR0, week = data->week_start;
    int first = (get_first_day_week(year, t->tm_mon + 1) + 7 - week) % 7;
    int days = get_last_day(year, t->tm_mon), rows = (first + days + 6) / 7;
    char text[16];
    bool air=!data->plain_clock;
    bool wx=data->weather && data->days;
    bool compact=wx && air;
    bool shortPage=air || wx;
    int end=compact?86:shortPage?98:124;
    int top=shortPage?1:5;
    int num_y=compact?21:shortPage?23:32;
    int cx=(data->links&18)?40:52;
    GFX_drawRoundRect(g,3,top,99,end-top,6,GFX_BLACK);
    GFX_fillRoundRect(g,3,top,99,16,6,GFX_RED);
    GFX_fillRect(g,3,top+8,99,8,GFX_RED);
    snprintf(text,sizeof text,"%.3s %s %d",weekdays[t->tm_wday],months[t->tm_mon],year);
    InkText(g,52,top+12,GFX_WHITE,text);
    if(t->tm_mday>=10) InkNumber(g,cx-34,num_y,t->tm_mday/10,compact);
    InkNumber(g,cx+(t->tm_mday>=10?2:-16),num_y,t->tm_mday%10,compact);
    InkLinks(g,89,num_y+16,-17,data->links);
    InkPower(g,52,end-(shortPage?9:14),data->voltage);
    if(air){
        const air_t *a=&data->air;
        int y=wx?97:114;
        if(!wx) GFX_drawFastHLine(g,7,100,282,GFX_BLACK);
        if(!a->valid) InkText(g,148,y+4,GFX_BLACK,"Waiting for sensor");
        else{
            int v=a->temp10;
            InkFace(g,16,y,temp_mood(v),wx?8:10);
            InkFace(g,96,y,rh_mood(a->rh10),wx?8:10);
            snprintf(text,sizeof text,"%s%d.%d",v<0?"-":"",abs(v)/10,abs(v)%10);
            int end=48+GFX_getUTF8Width(g,text)/2;
            InkText(g,48,y+4,GFX_BLACK,text);
            GFX_drawCircle(g,end+3,y-4,2,GFX_BLACK);
            GFX_drawUTF8(g,end+7,y+4,"C");
            snprintf(text,sizeof text,"%u%%",(a->rh10+5u)/10u);
            InkText(g,125,y+4,GFX_BLACK,text);
            const char* labels[]={"eCO2","TVOC","HCHO"};
            unsigned values[]={a->eco2,a->tvoc,a->hcho};
            for(int i=0;i<3;i++) {
                int x=168+49*i;
                InkText(g,x,y-2,GFX_BLACK,labels[i]);
                snprintf(text,sizeof text,"%u",values[i]);
                InkText(g,x,y+10,GFX_BLACK,text);
            }
        }
    }
    if(wx){
        int y=air?119:113;
        int rowTop=air?109:99;
        GFX_drawRoundRect(g,27,rowTop,265,128-rowTop,3,GFX_BLACK);
        for(int i=1;i<3;i++)
            GFX_drawFastVLine(g,27+88*i,rowTop,128-rowTop,GFX_BLACK);
        InkText(g,15,y+4,GFX_RED,InkCity(data));
        for(int i=0;i<3;i++){
            const int8_t *d=data->days+i*3;
            int x=40+i*88;
            snprintf(text,sizeof text,"%.2s",weekdays[(t->tm_wday+i)%7]);
            InkText(g,x,y+4,GFX_BLACK,text);
            InkWeatherIcon(g,x+23,y,d[0]);
            snprintf(text,sizeof text,"%d/%d",d[1],d[2]);
            InkText(g,x+54,y+4,GFX_BLACK,text);
        }
    }

    const int grid_left=120, pitch=26;
    for (int col = 0; col < 7; col++) {
        int wd = (week + col) % 7;
        char short_name[] = {weekdays[wd][0], weekdays[wd][1], 0};
        InkText(g, grid_left + pitch*col, shortPage?12:17, wd == 6 || wd == 0 ? GFX_RED : GFX_BLACK, short_name);
    }
    GFX_drawFastHLine(g,108,compact?14:shortPage?17:23,181,GFX_BLACK);
    for (int day = 1; day <= days; day++) {
        int index = first + day - 1;
        int x = grid_left + pitch*(index % 7);
        int y = (compact?15:shortPage?18:26) + (2*(index/7)+1)*(compact?71:shortPage?80:98)/(2*rows);
        bool today = day == t->tm_mday;
        int r=compact && rows==6?5:shortPage && rows==6?6:7;
        if(today) GFX_fillRoundRect(g,x-11,y-r,23,2*r+1,r,GFX_RED);
        InkDay(g,x,y,day,today);
    }
}

static void Ink029(Adafruit_GFX* g, const tm_t* t, const gui_data_t* data) {
    GFX_setRotation(g, GFX_ROTATE_90);
    GFX_setFont(g, u8g2_font_wqy9_t_lunar);
    GFX_setFontMode(g, 1);
    if(data->pin && data->pin[0]){
        InkText(g,148,18,GFX_RED,"Bluetooth pairing");
        for(int i=0;i<6;i++) InkNumber(g,23+42*i,34,data->pin[i]-'0',false);
        InkText(g,148,111,GFX_BLACK,"Enter this code on your computer");
        return;
    }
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
            snprintf(date,sizeof date,"%.3s, %s %d",weekdays[t->tm_wday],months[t->tm_mon],t->tm_mday);
            GFX_setTextColor(g,GFX_RED,GFX_WHITE);
            GFX_drawUTF8(g,9,22,date);
            if(data->weather) InkOutside(g,data,120,119);
            InkLinks(g,146,10,30,data->links);
            InkPower(g,247,18,data->voltage);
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
        if(data->links&18) snprintf(text,sizeof text,"%s %d",months[t->tm_mon],t->tm_mday);
        else snprintf(text,sizeof text,"%.3s %s %d",weekdays[t->tm_wday],months[t->tm_mon],t->tm_mday);
        GFX_setTextColor(g,GFX_RED,GFX_WHITE);
        GFX_drawUTF8(g,6,18,text);
        InkLinks(g,101,7,26,data->links);
        InkPower(g,(data->links&18)?181:177,14,data->voltage);
        InkClockNumber(g,11,t->tm_hour/10,false);
        InkClockNumber(g,58,t->tm_hour%10,false);
        GFX_fillCircle(g,112,50,4,GFX_RED);
        GFX_fillCircle(g,112,78,4,GFX_RED);
        InkClockNumber(g,124,t->tm_min/10,false);
        InkClockNumber(g,INK_UNIT_X,t->tm_min%10,false);
        GFX_drawFastVLine(g,224,6,93,GFX_BLACK);
        if(data->weather) InkOutside(g,data,16,115);
        int left=data->weather?116:54;
        int right=data->weather?221:183;
        if (a->valid) {
            int v=a->temp10;
            InkFace(g,left,114,temp_mood(v),10);
            InkFace(g,right,114,rh_mood(a->rh10),10);
            snprintf(text,sizeof text,"%s%d.%d",v<0?"-":"",abs(v)/10,abs(v)%10);
            GFX_setTextColor(g,GFX_BLACK,GFX_WHITE);
            GFX_drawUTF8(g,left+16,118,text);
            int deg=left+19+GFX_getUTF8Width(g,text);
            GFX_drawCircle(g,deg,109,2,GFX_BLACK);
            GFX_drawUTF8(g,deg+4,118,"C");
            snprintf(text,sizeof text,"%u.%u%%",a->rh10/10u,a->rh10%10u);
            GFX_drawUTF8(g,right+16,118,text);
        } else InkText(g,175,117,GFX_BLACK,"No sensor");

        const int sensor_center = 259;
        const char* labels[]={"eCO2","TVOC","HCHO"};
        unsigned values[]={a->eco2,a->tvoc,a->hcho};
        for(int i=0;i<3;i++){
            const uint16_t ink=GFX_BLACK;
            InkText(g,sensor_center,12+33*i,ink,labels[i]);
            if (a->valid) snprintf(text,sizeof text,"%u",values[i]);
            else strcpy(text,"--");
            GFX_setFont(g,u8g2_font_helvB14_tn);
            InkText(g,sensor_center,30+33*i,ink,text);
            GFX_setFont(g,u8g2_font_wqy9_t_lunar);
        }
    }
}
