// PaperLink. UART0 is routed away from the USB console. GPIO4 is also the wake input.
#include <Arduino.h>
#include <Voc21.h>
#include <PaperLink.h>
#include <PaperKey.h>
#include <PaperPrivate.h>
#include <mbedtls/pk.h>
#include <mbedtls/platform_util.h>
#include <esp_random.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include "PaperHome.h"
#include "CityInitials.h"
#include <mbedtls/gcm.h>
#include <esp_timer.h>
#include <esp_sntp.h>
#include "PaperOTA.h"
static bool updateRequested;
constexpr gpio_num_t EN_VOC=GPIO_NUM_2, WAKE=GPIO_NUM_4;
constexpr int TX_LINK=5;
static uint8_t request[BR_LIMIT+7],reply[BR_REPLY],plain[BR_LIMIT+1];
static JsonDocument config;
static RTC_DATA_ATTR int16_t out10;
static RTC_DATA_ATTR uint8_t weather=255;
static RTC_DATA_ATTR time_t forecastTime;
static RTC_DATA_ATTR int8_t days[9];
static RTC_DATA_ATTR char cityTag[3];
static RTC_DATA_ATTR uint32_t wakeCount;
static uint32_t deadline;
static bool before(uint32_t t){return (int32_t)(t-millis())>0;}
static void finish(){
  gpio_set_level(EN_VOC,1);
  gpio_hold_en(EN_VOC);
  gpio_set_direction(WAKE,GPIO_MODE_INPUT);
  gpio_pullup_en(WAKE);
  // A stuck-low cable must not cause an endless brownout/reboot cycle.
  if(gpio_get_level(WAKE))
    ESP_ERROR_CHECK(esp_deep_sleep_enable_gpio_wakeup(1ULL<<WAKE,ESP_GPIO_WAKEUP_GPIO_LOW));
  else esp_sleep_enable_timer_wakeup(30000000ULL);
  esp_deep_sleep_start();
}
static bool unpack(const uint8_t *p,size_t n,JsonDocument &doc,bool legacy=false){
  if(n<=28 || n>BR_LIMIT) return false;
  mbedtls_gcm_context ctx;
  mbedtls_gcm_init(&ctx);
  int error=mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,paperKey,256);
  if(!error) error=mbedtls_gcm_auth_decrypt(&ctx,n-28,p,12,nullptr,0,p+n-16,16,p+12,plain);
  mbedtls_gcm_free(&ctx);
  if(error) return false;
  auto bad=deserializeJson(doc,(const char*)plain,n-28);
  memset(plain,0,sizeof plain);
  if(!legacy && !bad && doc["ota"].is<const char*>())
    return doc["v"]==1 && doc["rev"].is<uint64_t>() && doc["ssid"].isNull();
  if(!legacy && !bad && doc["switchOnly"].as<bool>())
    return doc["v"]==1 && doc["rev"].is<uint64_t>() && doc["hk"].is<bool>() && doc["ssid"].isNull();
  return !bad && doc["v"]==1 && doc["rev"].is<uint64_t>() &&
    doc["ssid"].is<const char*>() && strlen(doc["ssid"].as<const char*>())<=32 &&
    strlen(doc["pass"]|"")<=63 && abs(doc["tz"]|0)<=840 &&
    ((legacy && (!doc["lat"].isNull() || !doc["lon"].isNull())) ||
     (doc["lat"].isNull() && doc["lon"].isNull() &&
      (!doc["wx"].as<bool>() || (legacy && doc["city"].is<uint32_t>()) ||
       (doc["byIP"].as<bool>() && doc["city"].isNull()) ||
       (!doc["byIP"].as<bool>() && strlen(doc["city"]|"")>0 && strlen(doc["city"]|"")<=72))));
}
static bool sealProfile(uint8_t *p,size_t n){
  mbedtls_gcm_context g;
  mbedtls_gcm_init(&g);
  int rc=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,paperKey,256);
  if(!rc){
    esp_fill_random(p,12);
    rc=mbedtls_gcm_crypt_and_tag(&g,MBEDTLS_GCM_ENCRYPT,n-28,p,12,nullptr,0,plain,p+12,16,p+n-16);
  }
  mbedtls_gcm_free(&g);
  return !rc;
}
// Web Crypto wraps a fresh AES key with this board's RSA public key.
// Re-seal the profile for NVS so existing encrypted records still work.
static int randomBytes(void*,unsigned char* b,size_t n){
  esp_fill_random(b,n);
  return 0;
}
static bool importProfile(uint8_t *p,unsigned &n,JsonDocument &doc){
  if(n<=256+28 || n>BR_LIMIT) return false;
  uint8_t session[32];
  size_t size=0;
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int rc=mbedtls_pk_parse_key(&pk,PaperPrivate,sizeof PaperPrivate,nullptr,0,randomBytes,nullptr);
  if(!rc) rc=mbedtls_rsa_set_padding(mbedtls_pk_rsa(pk),MBEDTLS_RSA_PKCS_V21,MBEDTLS_MD_SHA256);
  if(!rc) rc=mbedtls_pk_decrypt(&pk,p,256,session,&size,sizeof session,randomBytes,nullptr);
  mbedtls_pk_free(&pk);
  n-=256;
  memmove(p,p+256,n);
  mbedtls_gcm_context g;
  mbedtls_gcm_init(&g);
  if(!rc && size==32) rc=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,session,256);
  else rc=-1;
  mbedtls_platform_zeroize(session,sizeof session);
  if(!rc) rc=mbedtls_gcm_auth_decrypt(&g,n-28,p,12,nullptr,0,p+n-16,16,p+12,plain);
  mbedtls_gcm_free(&g);
  if(!rc && !sealProfile(p,n)) rc=-1;
  mbedtls_platform_zeroize(plain,sizeof plain);
  return !rc && unpack(p,n,doc);
}
static bool settings(bool save,unsigned len){
  Preferences prefs;
  if(!prefs.begin("paper",false)) return false;
  uint8_t old[BR_LIMIT];
  size_t size=prefs.getBytesLength("profile");
  bool readable=!size;
  if(size && size<=sizeof old && prefs.getBytes("profile",old,size)==size){
    readable=unpack(old,size,config,true);
    if(!readable) config.clear();
    else if(!config["lat"].isNull() || !config["lon"].isNull() || config["city"].is<uint32_t>()){
      config.remove("city");
      // Replace the old encrypted value once. Keep revision, network and time.
      config.remove("lat");
      config.remove("lon");
      config["wx"]=false;
      size_t n=measureJson(config)+28;
      if(n>sizeof old) return false;
      bool ok=serializeJson(config,plain,sizeof plain)==n-28 && sealProfile(old,n);
      mbedtls_platform_zeroize(plain,sizeof plain);
      if(!ok || prefs.putBytes("profile",old,n)!=n) return false;
    }
  }
  if(!save) return readable;
  JsonDocument next;
  if(!importProfile(request+5,len,next) || next["rev"].as<uint64_t>()<=(config["rev"]|uint64_t(0))) return false;
  bool updating=next["ota"].is<const char*>();
  if(updating){
    if(!readable || !PaperOTA::prepare(next)) return false;
    uint64_t rev=next["rev"].as<uint64_t>();
    next=config;
    next["v"]=1;
    next["rev"]=rev;
    if(next["ssid"].isNull()) next["ssid"]="";
    // Persist the revision before arming the one-shot update after a successful save.
  } else if(next["switchOnly"].as<bool>()){
    if(!next["hk"].is<bool>() || !strlen(config["ssid"]|"")) return false;
    JsonDocument merged=config;
    merged["hk"]=next["hk"].as<bool>();
    merged["rev"]=next["rev"].as<uint64_t>();
    next=merged;
  } else next["hk"]=strlen(next["ssid"]|"") && config["hk"].as<bool>();
  len=measureJson(next)+28;
  if(len>BR_LIMIT || serializeJson(next,plain,sizeof plain)!=len-28) return false;
  bool sealed=sealProfile(request+5,len);
  mbedtls_platform_zeroize(plain,sizeof plain);
  if(!sealed || prefs.putBytes("profile",request+5,len)!=len) return false;
  updateRequested=updating;
  config=next;
  weather=255; forecastTime=0;
  return true;
}
static String body;
static esp_err_t collectHttp(esp_http_client_event_t *e){
  if(e->event_id==HTTP_EVENT_ON_DATA && e->data_len>0 && body.length()+e->data_len<8192)
    body.concat((const char*)e->data,e->data_len);
  return ESP_OK;
}
static bool getJson(const char *url,JsonDocument &doc){
  if(!before(deadline)) return false;
  body.clear();
  esp_http_client_config_t c={};
  c.url=url; c.crt_bundle_attach=esp_crt_bundle_attach; c.timeout_ms=3200; c.event_handler=collectHttp;
  auto client=esp_http_client_init(&c);
  if(!client) return false;
  bool ok=esp_http_client_perform(client)==ESP_OK && esp_http_client_get_status_code(client)==200 &&
          !deserializeJson(doc,body);
  esp_http_client_cleanup(client);
  body.clear();
  return ok;
}
// Normalize UAPI labels to the existing display's WMO categories.
static uint8_t skyCode(const char *s){
  if(!s || !*s) return 255;
  if(strstr(s,"雷")) return 95;
  if(strstr(s,"雪") || strstr(s,"冰粒")) return 73;
  if(strstr(s,"雨")) return 63;
  if(strstr(s,"雾") || strstr(s,"霾") || strstr(s,"沙") || strstr(s,"尘")) return 45;
  if(strstr(s,"阴")) return 3;
  if(strstr(s,"云")) return 2;
  if(strstr(s,"晴")) return 0;
  return 255;
}
// Romanize on the ESP, including districts returned in IP mode.
static bool initials(const char *name){
  const char *overrides[]={"BJBeijing","SHShanghai","GZGuangzhou","SZShenzhen","HZHangzhou",
    "CDChengdu","CQChongqing","TJTianjin","WHWuhan","NJNanJing",
    "CQ重庆","CS长沙","CC长春","CZ长治","CA长安","XM厦门","XA西安",
    "LF廊坊","LS乐山","LH漯河","LY龙岩","QD青岛","HK香港","MO澳门","TP台北",
    "DL大连","DL大理","CY朝阳","LA六安","CZ潮州","BJ北京市"};
  for(const auto tag:overrides){
    if(!strncasecmp(name,tag+2,strlen(tag+2))){memcpy(cityTag,tag,2);return true;}
  }
  char first[2]={},word[2]={};
  unsigned n=0,m=0;
  bool start=true;
  for(const uint8_t *p=(const uint8_t*)name;*p && m<2;){
    unsigned c=*p++;
    if((c&0xf0)==0xe0 && p[0] && p[1]){
      c=((c&15)<<12)|((p[0]&63)<<6)|(p[1]&63);
      p+=2;
      if(c>=0x4e00 && c<=0x9fff && hanInitial[c-0x4e00]!='-') word[m++]=hanInitial[c-0x4e00];
      start=true;
    }else if(c<128 && isalpha(c)){
      if(n<2) first[n++]=toupper(c);
      if(start) word[m++]=toupper(c);
      start=false;
    }else start=true;
  }
  if(m==2 || n==2){memcpy(cityTag,m==2?word:first,2);return true;}
  return false;
}
static void weatherCity(const JsonDocument &doc){
  const char *custom=config["abbr"]|"";
  if(strlen(custom)==2 && custom[0]>='A' && custom[0]<='Z' && custom[1]>='A' && custom[1]<='Z'){
    memcpy(cityTag,custom,2);return;
  }
  if(initials(doc["city"]|"") || initials(config["city"]|"") ||
     initials(doc["district"]|"") || initials(doc["province"]|"")) return;
  memcpy(cityTag,config["byIP"].as<bool>()?"IP":"CN",2);
}
static void forecast(){
  time_t now=time(nullptr);
  if(!config["wx"].as<bool>() || now<1738368000) return;
  const int zone=(config["tz"]|0)*60;
  if(forecastTime && now>=forecastTime && now-forecastTime<1800 &&
     (now+zone)/86400==(forecastTime+zone)/86400) return;
  String url="https://uapis.cn/api/v1/misc/weather?forecast=true";
  if(!config["byIP"].as<bool>()){
    const char *name=config["city"]|"北京";
    if(!*name || strlen(name)>72) return;
    url+="&city=";
    static const char digits[]="0123456789ABCDEF";
    for(const uint8_t *p=(const uint8_t*)name;*p;++p){
      url+='%';url+=digits[*p>>4];url+=digits[*p&15];
    }
  }
  JsonDocument doc;
  if(!getJson(url.c_str(),doc) || !doc["temperature"].is<float>()) return;
  uint8_t current=skyCode(doc["weather"]|"");
  float t=doc["temperature"].as<float>();
  if(current==255 || t < -99 || t > 99) return;
  auto daily=doc["forecast"];
  int8_t next[9];
  for(int i=0;i<3;i++){
    auto lo=daily[i]["temp_min"],hi=daily[i]["temp_max"];
    uint8_t w=skyCode(daily[i]["weather_day"]|"");
    if(w==255 || !lo.is<float>() || !hi.is<float>() || lo.as<float>() < -99 ||
       hi.as<float>()>99 || lo.as<float>()>hi.as<float>()) return;
    next[3*i]=w;
    next[3*i+1]=lroundf(lo.as<float>());
    next[3*i+2]=lroundf(hi.as<float>());
  }
  weatherCity(doc);
  memcpy(days,next,9);
  weather=current;
  out10=lroundf(t*10);
  forecastTime=now;
}
static bool homeEnabled(){
  return config["hk"].as<bool>() && strlen(config["ssid"]|"");
}
static void measure(bool air){
  auto &flags=reply[3];
  bool wifi=strlen(config["ssid"]|"")>0;
  bool ntp=wifi && config["ntp"].as<bool>();
  if(wifi) flags|=BR_NET_ENABLED;
  if(PaperHome::active) flags|=BR_HOME_ENABLED;
  if(ntp) flags|=BR_NTP_ENABLED;
  if(air){
    Serial1.begin(9600,SERIAL_8N1,0,-1);
    gpio_set_pull_mode(GPIO_NUM_0,GPIO_FLOATING);
    gpio_set_level(EN_VOC,0);
  }
  if(wifi && !PaperHome::active){
    WiFi.persistent(false); WiFi.mode(WIFI_STA);
    WiFi.begin(config["ssid"].as<const char*>(),config["pass"]|"");
  }
  uint32_t end;
  if(air){
    voc_parser_t parser={};
    unsigned frames=0;
    end=millis()+5900;
    while(before(end) && frames<3){
      while(Serial1.available() && frames<3) if(voc_push(&parser,Serial1.read(),reply+4)) ++frames;
      delay(5);
    }
    Serial1.end();pinMode(0,INPUT);gpio_set_level(EN_VOC,1);
    if(frames>=2) flags|=BR_AIR;
    else reply[2]=7;
    PaperHome::publish(frames>=2?voc_decode(reply+4):air_t{});
  }
  if(!wifi) return;
  end=millis()+(air?3400:7500);
  while(WiFi.status()!=WL_CONNECTED && before(end)) delay(40);
  if(WiFi.status()==WL_CONNECTED){
    flags|=BR_WIFI;
    if(PaperHome::active){
      auto state=homeSpan.getStatus().first;
      if(state==HS_PAIRING_NEEDED || state==HS_PAIRED || state==HS_CONNECTED) flags|=BR_HOME;
    }
    if(ntp || config["wx"].as<bool>()){
      configTime(0,0,"ntp.aliyun.com","pool.ntp.org");
      end=millis()+2400;
      while(before(end) && sntp_get_sync_status()!=SNTP_SYNC_STATUS_COMPLETED) delay(50);
    }
    if(before(deadline)) forecast();
  }
  if(!PaperHome::active) WiFi.mode(WIFI_OFF);
  time_t now=time(nullptr);
  if(ntp && now>=1738368000){
    uint32_t local=now+(config["tz"]|0)*60;
    memcpy(reply+16,&local,4); flags|=BR_CLOCK;
  }
  int zone=(config["tz"]|0)*60;
  if(config["wx"].as<bool>()) reply[32]=255;
  if(config["wx"].as<bool>() && weather<100 && now>=forecastTime && now-forecastTime<7200 &&
     (now+zone)/86400==(forecastTime+zone)/86400){
    memcpy(reply+20,&out10,2);reply[22]=weather; memcpy(reply+33,cityTag,2);
    memcpy(reply+23,days,9); reply[32]=1+(now-forecastTime)/60;
  }
}
void setup(){
  ++wakeCount;
  pinMode(1,INPUT);
  gpio_set_level(EN_VOC,1);
  gpio_set_direction(EN_VOC,GPIO_MODE_OUTPUT_OD);
  gpio_hold_dis(EN_VOC);
  Serial0.begin(9600,SERIAL_8N1,WAKE,TX_LINK);
  gpio_pullup_en(WAKE);
  Serial0.setTimeout(1600);
  PaperOTA::start();
  bool loaded=settings(false,0);
  if(homeEnabled()) PaperHome::begin(config["ssid"].as<const char*>(),config["pass"]|"");
  PaperOTA::confirmBoot(loaded && (!homeEnabled() || PaperHome::active));
}
static void serve(){
  memset(reply,0,sizeof reply);
  uint32_t end=millis()+3300;
  bool got=false;
  while(before(end)){
    Serial0.write(BR_READY);
    delay(75);
    while(Serial0.available()){
      if(Serial0.read()==BR_REQ){got=true;break;}
    }
    if(got) break;
  }
  if(!got) return;
  request[0]=BR_REQ;
  if(Serial0.readBytes(request+1,4)!=4) return;
  unsigned n=request[3]+256u*request[4];
  if(n>BR_LIMIT || Serial0.readBytes(request+5,n+2)!=n+2 || bridge_crc(request,n+7)) return;
  reply[0]=BR_RESP;reply[1]=request[1];reply[22]=255;
  // Bound network failures, including a stuck DNS or TLS operation.
  esp_timer_handle_t guard;
  esp_timer_create_args_t timer={};
  timer.callback=[](void*){if(PaperHome::active) ESP.restart(); else finish();};
  timer.name="awake-limit";
  ESP_ERROR_CHECK(esp_timer_create(&timer,&guard));
  ESP_ERROR_CHECK(esp_timer_start_once(guard,23500000));
  deadline=millis()+18500;
  if(request[2]==BR_SAVE && n){
    if(settings(true,n)) reply[3]=BR_STORED | (homeEnabled()?BR_HOME_ENABLED:0);
    else reply[2]=8;
  } else if((request[2]==BR_SAMPLE || request[2]==BR_WEATHER) && !n){
    measure(request[2]==BR_SAMPLE);
  } else reply[2]=9;
  bridge_seal(reply,BR_REPLY-2);
  Serial0.write(reply,sizeof reply); Serial0.flush();
  esp_timer_stop(guard);
  esp_timer_delete(guard);
  if(reply[3]&BR_STORED){if(updateRequested) PaperOTA::arm();delay(80); ESP.restart();}
}
void loop(){
  if(!PaperHome::active){serve();finish();return;}
  // The nRF holds RX low for 80 ms before it starts listening for READY.
  if(!gpio_get_level(WAKE)){
    uint32_t end=millis()+200;
    while(!gpio_get_level(WAKE) && before(end)) delay(2);
    while(Serial0.available()) Serial0.read();
    if(gpio_get_level(WAKE)) serve();
  }
  delay(5);
}
