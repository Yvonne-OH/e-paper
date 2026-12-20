#pragma once
#include <HomeSpan.h>
#include <PaperHomeKey.h>
#include <Voc21.h>

namespace PaperHome {
static char ssid[33], password[64], name[24];
static SpanCharacteristic *temp,*humidity,*quality,*voc,*fault[3];
static bool active=false;
static void begin(const char* network,const char* pass){
  strlcpy(ssid,network,sizeof ssid);
  strlcpy(password,pass,sizeof password);
  snprintf(name,sizeof name,"Paper-%04X",unsigned(ESP.getEfuseMac()>>32)&65535);
  homeSpan.setLogLevel(-1).setSerialInputDisable(true).setQRID(PAPER_ID);
  // HomeSpan persists its supplied credentials. Keep only a placeholder there.
  homeSpan.setWifiCredentials("PaperLink","").setWifiBegin([](const char*,const char*){
    WiFi.begin(ssid,password);
  });
  homeSpan.begin(Category::Sensors,name,"Paper","Paper Air");
  homeSpan.setPairingCode(PAPER_PIN);
  // Never start pairing if NVS failed to store the private setup verifier.
  Preferences verify;
  if(!verify.begin("SRP",true) || !verify.getBytesLength("VERIFYDATA")) return;
  verify.end();
  new SpanAccessory();
  new Service::AccessoryInformation();
  new Characteristic::Identify();
  new Characteristic::Manufacturer("Paper");
  new Characteristic::Model("Paper Air");
  new Characteristic::SerialNumber(name);
  new Characteristic::FirmwareRevision("1.0.0");
  new Service::TemperatureSensor();
  temp=(new Characteristic::CurrentTemperature())->setRange(-100,100,0.1);
  fault[0]=new Characteristic::StatusFault(1);
  new Service::HumiditySensor();
  humidity=new Characteristic::CurrentRelativeHumidity();
  fault[1]=new Characteristic::StatusFault(1);
  new Service::AirQualitySensor();
  quality=new Characteristic::AirQuality();
  voc=new Characteristic::VOCDensity();
  fault[2]=new Characteristic::StatusFault(1);
  homeSpan.autoPoll(12288);
  active=true;
}
static void publish(const air_t &a){
  if(!active) return;
  homeSpanPAUSE
  bool good=a.valid && a.temp10>=-1000 && a.temp10<=1000;
  for(auto f:fault) f->setVal(good?0:1);
  if(!good){quality->setVal(0);return;}
  temp->setVal(a.temp10/10.f);
  humidity->setVal(a.rh10/10.f);
  voc->setVal(a.tvoc>1000?1000:a.tvoc);
  quality->setVal((air_flags(a)&28)?5:2);
}
}
