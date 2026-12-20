// ESP32-C3 SuperMini, native USB Serial/JTAG console. R5/R6 populated. H1.2 forwards verified frames to nRF RX.
#include <Arduino.h>
#include <Voc21.h>
#include <driver/gpio.h>

#if !ARDUINO_USB_CDC_ON_BOOT || !CONFIG_IDF_TARGET_ESP32C3
#error Select ESP32C3 Dev Module and enable USB CDC On Boot
#endif

constexpr int kRx=0, kUnusedTx=1, kH1Rx=4, kH1Tx=5;
constexpr gpio_num_t kEnable=GPIO_NUM_2;
static voc_parser_t parser{};
static uint32_t rxCount, frames, lastFrame, lastReport;
static bool powered, raw, listening;

static void powerSensor(bool on, bool monitorOff=false) {
  const bool receive=on || monitorOff;
  if (powered==on && listening==receive) return;
  if (receive && !listening) {
    Serial1.begin(9600,SERIAL_8N1,kRx,kH1Tx);
    gpio_set_pull_mode(GPIO_NUM_0,GPIO_FLOATING);
  } else if (!receive && listening) {
    Serial1.flush();
    Serial1.end();
    pinMode(kH1Tx,INPUT_PULLUP);
    pinMode(kRx,INPUT);
  }
  listening=receive;
  while(listening && Serial1.available()) Serial1.read();
  if (on) {
    // R9 pulls the PMOS gate up when the open drain is released.
    gpio_set_level(kEnable,0);
  } else {
    gpio_set_level(kEnable,1);
  }
  powered=on;
  parser={};
  rxCount=frames=0;
  lastFrame=lastReport=millis();
  Serial.printf("21VOC power %s\n",on?"ON":"OFF");
}

static void statusReport() {
  Serial.printf("21VOC %s | RX=%lu bytes | valid=%lu | EN=%d | %s\n",
    powered?"ON":"OFF",(unsigned long)rxCount,(unsigned long)frames,gpio_get_level(kEnable),
    !powered?(listening?"listening while off":"idle"):!rxCount?"no UART data":!frames?"no valid frame":
    millis()-lastFrame>=6000?"stale":"receiving");
}

void setup() {
  pinMode(kUnusedTx,INPUT);
  pinMode(kH1Rx,INPUT);
  pinMode(kH1Tx,INPUT_PULLUP);
  gpio_set_level(kEnable,1);
  gpio_set_direction(kEnable,GPIO_MODE_INPUT_OUTPUT_OD);
  Serial.begin(115200);
  powerSensor(true);
}

void loop() {
  while(Serial.available()){
    switch(Serial.read()){
      case 'd': powerSensor(false,true); break;
      case '0': powerSensor(false); break;
      case '1': powerSensor(true); break;
      case 'r': raw=!raw; Serial.printf("raw %s\n",raw?"ON":"OFF"); break;
      case '?': statusReport(); break;
    }
  }
  uint8_t frame[VOC_LEN];
  while(listening && Serial1.available()){
    int c=Serial1.read();
    if(c<0) break;
    ++rxCount;
    if(!voc_push(&parser,(uint8_t)c,frame)) continue;
    // UART1 receives on GPIO0 and transmits on GPIO5. USB logs stay on Serial.
    if (powered) Serial1.write(frame, VOC_LEN);
    ++frames;
    lastFrame=millis();
    const air_t a=voc_decode(frame);
    if(raw) {
      for(uint8_t b:frame) Serial.printf("%02X ",b);
      Serial.println();
    }
    Serial.printf("#%lu | T=%.1f C | RH=%.1f %% | eCO2=%u ppm | TVOC=%u ug/m3 | HCHO=%u ug/m3\n",
      (unsigned long)frames,a.temp10/10.0,a.rh10/10.0,a.eco2,a.tvoc,a.hcho);
  }
  if(millis()-lastReport>=5000){
    lastReport=millis();
    statusReport();
  }
  delay(5);
}
