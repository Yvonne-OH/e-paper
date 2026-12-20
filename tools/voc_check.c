#include "AirLed.h"
#include "PaperLink.h"
#include "AirSchedule.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    assert(bridge_crc((const uint8_t*)"123456789",9)==0x29b1);
    uint8_t packet[BR_LIMIT+7]={BR_REQ,42,BR_SAVE,0,3};
    for(unsigned len=7;len<=sizeof packet;len+=1){
        bridge_seal(packet,len-2);
        assert(!bridge_crc(packet,len));
    }
    for(unsigned j=0;j<sizeof packet;j++){
        packet[j]^=1;
        assert(bridge_crc(packet,sizeof packet));
        packet[j]^=1;
    }
    assert(temp_mood(235)==1 && rh_mood(270)==3);
    assert(temp_mood(290)==3 && rh_mood(500)==1);
    assert(temp_mood(271)==2 && rh_mood(331)==2);
    voc_parser_t s={0};
    uint8_t raw[12]={0x2c,0,4,0,0,1,0x66,1,15,1,75,13}, out[12];
    air_t a=voc_decode(raw);
    assert(a.valid && a.tvoc==4 && !a.hcho && a.eco2==358 && a.temp10==271 && a.rh10==331);
    for (unsigned i=0;i<12;i++) {
        raw[i]^=1;
        assert(!voc_decode(raw).valid);
        raw[i]^=1;
    }
    for (int cut=0;cut<12;cut++) {
        assert(!voc_push(&s,0xff,out));
        for (int j=0;j<cut;j++) assert(!voc_push(&s,raw[j],out));
        for (int j=0;j<12;j++) assert(voc_push(&s,raw[j],out)==(j==11));
        assert(!memcmp(raw,out,12));
    }
    raw[7]=0xff; raw[8]=0xf6; raw[11]=0;
    for(int i=0;i<11;++i) raw[11]-=raw[i];
    assert(voc_decode(raw).valid && voc_decode(raw).temp10==-10);
    a=(air_t){600,80,1000,235,500,true};
    assert(air_flags(a)==1);
    a.temp10=271; a.rh10=335;
    assert(air_flags(a)==2);
    a.temp10=290; a.eco2++; a.tvoc++; a.hcho++;
    assert(air_flags(a)==31);
    a.valid=false;
    assert(!air_flags(a));
    led_state_t state={0};
    assert(led_due(&state,true,a)==18);
    for(int i=1;i<500;i++) assert(led_due(&state,true,a)==LED_NONE);
    assert(led_due(&state,true,a)==18);
    a.valid=true;
    assert(led_due(&state,true,a)==16);
    for(int i=1;i<120;i++) assert(led_due(&state,true,a)==LED_NONE);
    assert(led_due(&state,true,a)==16);
    a=(air_t){600,80,1000,235,500,true};
    assert(led_due(&state,true,a)==17);
    for(int i=1;i<500;i++) assert(led_due(&state,true,a)==LED_NONE);
    assert(led_due(&state,true,a)==17);
    assert(led_due(&state,false,a)==LED_NONE);
    assert(led_due(&state,true,a)==17);
    for(unsigned pin=16;pin<=18;pin++) assert(!led_pins_free(&(epd_config_t){.cs_pin=pin}));
    assert(led_pins_free(&(epd_config_t){.mosi_pin=20,.sclk_pin=19}));
    epd_config_t cfg;
    memset(&cfg,0xff,sizeof cfg);
    cfg.display_mode=MODE_CALENDAR;
    air_defaults(&cfg);
    assert(sizeof cfg==20 && air_enabled(&cfg) && air_period(&cfg)==60);
    const uint8_t choices[]={5,10,15,30,60,120};
    for(unsigned i=0;i<sizeof choices;i++) {
        unsigned n=choices[i];
        uint8_t cmd[]={32,0,0,0,0,8,1,1,1,n,1};
        assert(air_apply(&cfg,cmd,11) && cfg.week_start==1);
        unsigned count=0;
        for(unsigned t=0;t<86400;t++) count+=calendar_due(&cfg,t);
        assert(count==1440/n);
        cmd[6]=MODE_CLOCK;
        cfg.display_mode=MODE_CLOCK;
        assert(air_apply(&cfg,cmd,10));
        uint32_t prev=86400;
        for(unsigned m=1;m<=1440;m++) {
            bool due=air_refresh(&cfg,86400+60*m,prev);
            assert(due==(m%n==0));
            if(due) prev=86400+60*m;
        }
        cfg.display_mode=MODE_CALENDAR;
        cmd[6]=MODE_CALENDAR;cmd[7]=0;
        assert(air_apply(&cfg,cmd,11));
        assert(!air_enabled(&cfg) && !calendar_due(&cfg,3600) && calendar_due(&cfg,86400));
        cfg.display_mode=MODE_CLOCK;
        assert(air_enabled(&cfg));
        cfg.display_mode=MODE_CALENDAR;
        cmd[9]=0;
        assert(!air_apply(&cfg,cmd,11));
    }
    puts("Clock and calendar schedules, old defaults and independent switches OK");
    puts("21VOC real frame, corruption, truncation, signed temperature OK");
}
