#include <cassert>
#include "BTHomeFrame.h"
int main(){
    uint8_t packet[31]={};
    air_t a={65535,0,400,-25,1000,true};
    buildAdvertisement(packet,a,7,0x1234);
    const uint8_t expected[]={2,1,6,15,0x16,0xd2,0xfc,0x44,0,7,2,6,255,3,16,39,0x13,255,255,11,9};
    assert(!memcmp(packet,expected,sizeof expected));
    assert(!memcmp(packet+21,"Paper-1234",10));
}
