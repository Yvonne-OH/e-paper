#pragma once
#include <Voc21.h>
#include <stdint.h>
#include <stdio.h>

// BTHome v2. Passive, unencrypted, trigger based. Only advertise fields with
// matching units and semantics. eCO2 is not directly measured CO2.
static inline void buildAdvertisement(uint8_t *p, const air_t &a, uint8_t id, uint16_t suffix) {
  uint16_t t=(uint16_t)(a.temp10*10), rh=a.rh10*10;
  const uint8_t fields[]={
    2,0x01,0x06,
    15,0x16,0xd2,0xfc,0x44,0x00,id,
    0x02,(uint8_t)t,(uint8_t)(t>>8),
    0x03,(uint8_t)rh,(uint8_t)(rh>>8),
    0x13,(uint8_t)a.tvoc,(uint8_t)(a.tvoc>>8),
    11,0x09
  };
  static_assert(sizeof fields==21,"BTHome header");
  memcpy(p,fields,sizeof fields);
  char name[11];
  snprintf(name,sizeof name,"Paper-%04X",suffix);
  memcpy(p+sizeof fields,name,10);
}
