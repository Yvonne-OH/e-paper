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
#include "BTHomeFrame.h"
#include "CityInitials.h"
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <host/ble_hs.h>
#include <host/ble_gap.h>
#include <mbedtls/gcm.h>
#include <esp_timer.h>
#include <esp_sntp.h>
#include <atomic>

// Direct NimBLE calls bypass the Arduino BLE library's memory reservation.
extern "C" bool bleInUse(void) { return true; }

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
  if(size && size<=sizeof old && prefs.getBytes("profile",old,size)==size){
    if(!unpack(old,size,config,true)) config.clear();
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
  if(!save) return true;
  JsonDocument next;
  if(!importProfile(request+5,len,next) || next["rev"].as<uint64_t>()<=(config["rev"]|uint64_t(0))) return false;
  if(prefs.putBytes("profile",request+5,len)!=len) return false;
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
static std::atomic<bool> synced(false);
static void runHost(void*) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}
static bool advertiseAir(const air_t &a){
  if(nimble_port_init()!=ESP_OK) return false;
  ble_hs_cfg.sync_cb=[](){synced=true;};
  nimble_port_freertos_init(runHost);
  uint32_t until=millis()+1300;
  while(!synced && before(until)) delay(5);
  uint8_t address;
  if(!synced || ble_hs_id_infer_auto(0,&address)) return false;
  uint8_t payload[31];
  buildAdvertisement(payload,a,(uint8_t)wakeCount,(uint16_t)(ESP.getEfuseMac()>>32));
  if(ble_gap_adv_set_data(payload,sizeof payload)) return false;
  ble_gap_adv_params params={};
  params.conn_mode=BLE_GAP_CONN_MODE_NON;
  params.disc_mode=BLE_GAP_DISC_MODE_GEN;
  params.itvl_min=160; params.itvl_max=192; // 100–120 ms
  return ble_gap_adv_start(address,nullptr,3200,&params,nullptr,nullptr)==0;
}
static void measure(bool air){
  auto &flags=reply[3];
  bool wifi=strlen(config["ssid"]|"")>0;
  bool ntp=wifi && config["ntp"].as<bool>();
  if(wifi) flags|=BR_NET_ENABLED;
  flags|=BR_HA_ENABLED;
  if(ntp) flags|=BR_NTP_ENABLED;
  if(air){
    Serial1.begin(9600,SERIAL_8N1,0,-1);
    gpio_set_pull_mode(GPIO_NUM_0,GPIO_FLOATING);
    gpio_set_level(EN_VOC,0);
  }
  if(wifi){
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
    // Advertise even if the access point is absent. Do not wait for NTP.
    if((flags&BR_AIR) && advertiseAir(voc_decode(reply+4))) flags|=BR_HA;
  }
  if(!wifi) return;
  end=millis()+(air?3400:7500);
  while(WiFi.status()!=WL_CONNECTED && before(end)) delay(40);
  if(WiFi.status()==WL_CONNECTED){
    flags|=BR_WIFI;
    if(ntp || config["wx"].as<bool>()){
      configTime(0,0,"ntp.aliyun.com","pool.ntp.org");
      end=millis()+2400;
      while(before(end) && sntp_get_sync_status()!=SNTP_SYNC_STATUS_COMPLETED) delay(50);
    }
    if(before(deadline)) forecast();
  }
  WiFi.mode(WIFI_OFF);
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
  if(!got) finish();
  request[0]=BR_REQ;
  if(Serial0.readBytes(request+1,4)!=4) finish();
  unsigned n=request[3]+256u*request[4];
  if(n>BR_LIMIT || Serial0.readBytes(request+5,n+2)!=n+2 || bridge_crc(request,n+7)) finish();
  reply[0]=BR_RESP;reply[1]=request[1];reply[22]=255;
  // Bound network failures, including a stuck DNS or TLS operation.
  esp_timer_handle_t guard;
  esp_timer_create_args_t timer={};
  timer.callback=[](void*){finish();};
  timer.name="awake-limit";
  ESP_ERROR_CHECK(esp_timer_create(&timer,&guard));
  ESP_ERROR_CHECK(esp_timer_start_once(guard,23500000));
  deadline=millis()+18500;
  if(request[2]==BR_SAVE && n){
    if(settings(true,n)) reply[3]=BR_STORED; else reply[2]=8;
  } else if((request[2]==BR_SAMPLE || request[2]==BR_WEATHER) && !n){
    settings(false,0); measure(request[2]==BR_SAMPLE);
  } else reply[2]=9;
  bridge_seal(reply,BR_REPLY-2);
  // Finish the burst before ACK so the next wake pulse cannot be lost.
  if(reply[3]&BR_HA){
    const uint32_t until=millis()+3400;
    while(ble_gap_adv_active() && before(until)) delay(20);
  }
  Serial0.write(reply,sizeof reply); Serial0.flush();
  esp_timer_stop(guard);
  finish();
}
void loop(){}
