#pragma once
#include <PaperTarget.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <host/ble_hs.h>
#include <host/ble_gap.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>
#include <atomic>

extern "C" bool bleInUse(void){return true;}
extern "C" bool verifyRollbackLater(void){return true;}

namespace PaperOTA {
// Only a paired PaperLink save can arm this single-use session. No key in NVS.
struct Session { uint32_t magic,size; uint8_t key[32],digest[32]; };
static RTC_NOINIT_ATTR Session ticket;
static Session job;
static constexpr uint32_t magic=0x50555031;
static const esp_partition_t *slot;
static esp_ota_handle_t handle;
static uint8_t block[4096+16],plain[4096];
static unsigned used,offset;
static std::atomic<uint32_t> last;
static std::atomic<int> state; // 0 receive, 1 ready to commit, 2 committed, 3 failed
static ble_uuid128_t service=BLE_UUID128_INIT(0x52,0x38,0x67,0x1c,0xc1,0xb9,0x46,0x86,0x91,0x4c,0x84,0x32,1,0,0x70,0x50);
static ble_uuid128_t data=BLE_UUID128_INIT(0x52,0x38,0x67,0x1c,0xc1,0xb9,0x46,0x86,0x91,0x4c,0x84,0x32,2,0,0x70,0x50);
static bool decode(const char *s,uint8_t *out){
  if(strlen(s)!=64) return false;
  for(unsigned i=0;i<64;i++){
    char c=s[i];
    if(!isxdigit(c)) return false;
    unsigned v=isdigit(c)?c-'0':tolower(c)-'a'+10;
    out[i/2]=(i%2)?out[i/2]|v:v<<4;
  }
  return true;
}
static bool prepare(const JsonDocument &doc){
  auto p=esp_ota_get_next_update_partition(nullptr);
  job.size=doc["size"]|0u;
  return p && p!=esp_ota_get_running_partition() && job.size>=1024 && job.size<=p->size &&
    !strcmp(doc["target"]|"",PAPER_TARGET) && decode(doc["ota"]|"",job.key) &&
    decode(doc["sha"]|"",job.digest);
}
static void arm(){job.magic=magic;ticket=job;}
static bool store(unsigned n){
  uint8_t iv[12]={};
  memcpy(iv,&offset,4);
  mbedtls_gcm_context ctx;
  mbedtls_gcm_init(&ctx);
  bool ok=!mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,job.key,256) &&
    !mbedtls_gcm_auth_decrypt(&ctx,n,iv,12,nullptr,0,block+n,16,block,plain);
  mbedtls_gcm_free(&ctx);
  if(!ok) return false;
  if(!offset && (plain[0]!=0xe9 || plain[12]!=5 || plain[13]!=0 ||
      esp_ota_begin(slot,OTA_WITH_SEQUENTIAL_WRITES,&handle)!=ESP_OK)) return false;
  if(esp_ota_write(handle,plain,n)!=ESP_OK) return false;
  used=0; offset+=n;
  if(offset==job.size){
    if(esp_ota_end(handle)!=ESP_OK) return false;
    uint8_t digest[32];
    mbedtls_sha256_context hash;
    mbedtls_sha256_init(&hash);
    ok=!mbedtls_sha256_starts(&hash,0);
    for(unsigned i=0;ok && i<offset;i+=sizeof plain){
      size_t len=std::min(size_t(offset-i),sizeof plain);
      ok=esp_partition_read(slot,i,plain,len)==ESP_OK && !mbedtls_sha256_update(&hash,plain,len);
    }
    ok=ok && !mbedtls_sha256_finish(&hash,digest) && !memcmp(digest,job.digest,32);
    mbedtls_sha256_free(&hash);
    if(!ok) return false;
    state=1;
  }
  return true;
}
static int access(uint16_t,uint16_t,ble_gatt_access_ctxt *ct,void*){
  if(ct->op==BLE_GATT_ACCESS_OP_READ_CHR){
    uint8_t ack[5]={(uint8_t)state.load()};
    memcpy(ack+1,&offset,4);
    return os_mbuf_append(ct->om,ack,5)?BLE_ATT_ERR_INSUFFICIENT_RES:0;
  }
  unsigned len=OS_MBUF_PKTLEN(ct->om);
  if(state==1 && len==1 && ct->om->om_data[0]==0xa5){
    state=esp_ota_set_boot_partition(slot)==ESP_OK?2:3;
    return state==2?0:BLE_ATT_ERR_UNLIKELY;
  }
  if(state!=0) return BLE_ATT_ERR_UNLIKELY;
  unsigned n=std::min<unsigned>(4096u,job.size-offset);
  if(!len || used+len>n+16 || os_mbuf_copydata(ct->om,0,len,block+used)){
    state=3;return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  }
  used+=len;
  if(used==n+16 && !store(n)){state=3;return BLE_ATT_ERR_UNLIKELY;}
  last=millis();
  return 0;
}
static int gap(ble_gap_event *e,void*){
  if(e->type==BLE_GAP_EVENT_DISCONNECT && state!=2) state=3;
  return 0;
}
static void advertise(){
  uint8_t type;
  char name[12];
  snprintf(name,sizeof name,"Paper-%02X%02X",job.digest[0],job.digest[1]);
  ble_svc_gap_device_name_set(name);
  ble_hs_adv_fields fields={};
  fields.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
  fields.uuids128=&service;fields.num_uuids128=1;fields.uuids128_is_complete=1;
  ble_hs_adv_fields scan={};
  scan.name=(uint8_t*)name;scan.name_len=strlen(name);scan.name_is_complete=1;
  ble_gap_adv_params adv={};
  adv.conn_mode=BLE_GAP_CONN_MODE_UND;adv.disc_mode=BLE_GAP_DISC_MODE_GEN;
  if(ble_hs_id_infer_auto(0,&type) || ble_gap_adv_set_fields(&fields) ||
     ble_gap_adv_rsp_set_fields(&scan) || ble_gap_adv_start(type,nullptr,BLE_HS_FOREVER,&adv,gap,nullptr)) state=3;
}
static void start(){
  bool armed=esp_reset_reason()==ESP_RST_SW && ticket.magic==magic;
  if(armed) job=ticket;
  mbedtls_platform_zeroize(&ticket,sizeof ticket);
  if(!armed) return;
  WiFi.mode(WIFI_OFF);
  slot=esp_ota_get_next_update_partition(nullptr);
  if(!slot || slot==esp_ota_get_running_partition() || job.size>slot->size || nimble_port_init()!=ESP_OK) ESP.restart();
  ble_svc_gap_init();ble_svc_gatt_init();
  static ble_gatt_chr_def chars[2]={};
  static ble_gatt_svc_def services[2]={};
  chars[0].uuid=&data.u;chars[0].access_cb=access;chars[0].flags=BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_READ;
  services[0].type=BLE_GATT_SVC_TYPE_PRIMARY;services[0].uuid=&service.u;services[0].characteristics=chars;
  if(ble_gatts_count_cfg(services) || ble_gatts_add_svcs(services)) ESP.restart();
  ble_hs_cfg.sync_cb=advertise;
  last=millis();
  nimble_port_freertos_init([](void*){nimble_port_run();nimble_port_freertos_deinit();});
  while(state<2){
    uint32_t activity=last.load(),now=millis();
    if(now-activity>=120000 || now>=2700000) break;
    delay(100);
  }
  delay(1200);
  ESP.restart();
}
static void confirmBoot(bool ok){
  esp_ota_img_states_t state;
  if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)==ESP_OK && state==ESP_OTA_IMG_PENDING_VERIFY){
    if(ok) esp_ota_mark_app_valid_cancel_rollback();
    else esp_ota_mark_app_invalid_rollback_and_reboot();
  }
}
}
