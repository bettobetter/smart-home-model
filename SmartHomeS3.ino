// Target: Arduino-ESP32 4.0.0 APIs. Libraries: OneWire, DallasTemperature.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "esp_camera.h"
#include "Config.h"
#include "LightLogic.h"
#include "DeviceLogic.h"
#include "CameraStream.h"
#include "WebUi.h"

WebServer server(80);
LightLogic light;
DoorLogic doorLogic;
GasLogic gasLogic;
GasFanLogic gasFan;
OneWire oneWire;
DallasTemperature thermometer(&oneWire);
bool hardware=false, cameraReady=false, streamReady=false, fan=false;
bool door=false, doorManual=false, gasBuzzerOn=false;
bool gasWarmed=false;
float temperature=NAN, distanceCm=NAN;
int ldrRaw=-1;
int gasRaw=-1;
uint32_t lastSensors=0, lastTemp=0, lastDistance=0;
bool buttonRaw=HIGH, buttonStable=HIGH;
uint32_t buttonSince=0;

bool usable(int pin) {
  // Conservative exclusion: flash/PSRAM, boot straps, native USB and serial console.
  return pin>=1 && pin<=48 && pin!=3 && pin!=19 && pin!=20 &&
    !(pin>=22 && pin<=37) && pin!=43 && pin!=44 && pin!=45 && pin!=46;
}
bool cameraMapValid() {
  int p[]={CAM_D0,CAM_D1,CAM_D2,CAM_D3,CAM_D4,CAM_D5,CAM_D6,CAM_D7,
    CAM_XCLK,CAM_PCLK,CAM_VSYNC,CAM_HREF,CAM_SDA,CAM_SCL,CAM_PWDN,CAM_RESET};
  if(!CAMERA_PINS_CONFIRMED) return false;
  for(int i=0;i<16;i++) {
    if(i<14 && p[i]<0) return false;
    if(p[i]>=0 && (p[i]>48 || (p[i]>=22 && p[i]<=37))) return false;
    for(int j=0;j<i;j++) if(p[i]>=0 && p[i]==p[j]) return false;
  }
  return true;
}
bool hardwareMapValid() {
  if(!HARDWARE_CONFIRMED) return false;
  if(!CAMERA_PHYSICALLY_DISCONNECTED && !cameraMapValid()) return false;
  int p[]={PIN_LDR,PIN_TEMP,PIN_GAS_ADC,PIN_TRIG,PIN_ECHO,
    PIN_SERVO,PIN_FAN,PIN_LIGHT,PIN_BUZZER,PIN_BUTTON};
  int c[]={CAM_D0,CAM_D1,CAM_D2,CAM_D3,CAM_D4,CAM_D5,CAM_D6,CAM_D7,
    CAM_XCLK,CAM_PCLK,CAM_VSYNC,CAM_HREF,CAM_SDA,CAM_SCL,CAM_PWDN,CAM_RESET};
  for(unsigned i=0;i<sizeof(p)/sizeof(p[0]);i++) {
    if(!usable(p[i])) return false;
    for(int j=0;j<i;j++) if(p[i]==p[j]) return false;
    if(!CAMERA_PHYSICALLY_DISCONNECTED)
      for(int x:c) if(x>=0 && p[i]==x) return false;
  }
  // ESP32-S3 ADC1 only; do not use classic ESP32 ADC mapping.
  return PIN_GAS_ADC>=1 && PIN_GAS_ADC<=10;
}
void output(int pin,bool value,bool activeHigh) {
  digitalWrite(pin,(value==activeHigh)?HIGH:LOW);
}
void initOutput(int pin,bool activeHigh) {
  output(pin,false,activeHigh); pinMode(pin,OUTPUT);
}
void servoAngle(int angle) {
  uint32_t us=SERVO_MIN_US+(uint32_t)constrain(angle,0,180)*(SERVO_MAX_US-SERVO_MIN_US)/180;
  ledcWrite(PIN_SERVO,us*16383UL/20000UL);
}
void setDoor(bool open) {
  if(door!=open) { door=open; servoAngle(open?SERVO_OPEN_DEG:SERVO_CLOSED_DEG); }
}
void applyOutputs() {
  if(!hardware) return;
  output(PIN_LIGHT,light.on,LIGHT_ACTIVE_HIGH);
  output(PIN_FAN,fan,FAN_ACTIVE_HIGH);
  output(PIN_BUZZER,gasBuzzerOn,BUZZER_ACTIVE_HIGH);
}
void pollButton(uint32_t now) {
  bool b=digitalRead(PIN_BUTTON);
  if(b!=buttonRaw){buttonRaw=b;buttonSince=now;}
  if(b!=buttonStable && (uint32_t)(now-buttonSince)>=40) {
    buttonStable=b;
    if(b==LOW) {light.command(!light.on);applyOutputs();}
  }
}
void pollDistance(uint32_t now) {
  digitalWrite(PIN_TRIG,LOW);delayMicroseconds(2);
  digitalWrite(PIN_TRIG,HIGH);delayMicroseconds(10);digitalWrite(PIN_TRIG,LOW);
  unsigned long us=pulseIn(PIN_ECHO,HIGH,25000);
  distanceCm=us?us*0.0343f/2:NAN;
  // pulseIn timeout/invalid range is not proof that the doorway is empty.
  if(isfinite(distanceCm) && (distanceCm<2 || distanceCm>400))distanceCm=NAN;
  doorLogic.sample(distanceCm,now);
  doorManual=doorLogic.manual;setDoor(doorLogic.open);
}
void pollSensors(uint32_t now) {
  if(!hardware) return;
  if(now>=GAS_WARMUP_MS) gasWarmed=true;
  pollButton(now);
  if((uint32_t)(now-lastDistance)>=150){lastDistance=now;pollDistance(now);}
  if((uint32_t)(now-lastTemp)>=TEMP_INTERVAL_MS) {
    lastTemp=now;
    float t=thermometer.getTempCByIndex(0);
    temperature=(t>=-55 && t<=125)?t:NAN;
    if(isfinite(temperature))Serial.printf("TEMP_C=%.2f\n",temperature);
    else Serial.println("TEMP_ERROR=DS18B20_DISCONNECTED_OR_INVALID");
    thermometer.requestTemperatures();
  }
  if((uint32_t)(now-lastSensors)>=250) {
    lastSensors=now;ldrRaw=digitalRead(PIN_LDR);
    light.sampleDigital(ldrRaw==(LDR_DARK_IS_HIGH?HIGH:LOW),now);
    gasRaw=analogRead(PIN_GAS_ADC);
    gasFan.sample(gasRaw,GAS_ON_RAW);fan=gasFan.on;
    gasLogic.sample(gasRaw,GAS_ON_RAW,gasWarmed,now);
  }
  // Stop audible burst on time without waiting for next ADC sampling tick.
  gasLogic.sample(gasRaw,GAS_ON_RAW,gasWarmed,now);
  gasBuzzerOn=gasLogic.beeping;applyOutputs();
}
bool authorize() {
  if(server.authenticate(WEB_USER,WEB_PASSWORD)) return true;
  server.requestAuthentication();return false;
}
String jsonNumber(float f) {return isfinite(f)?String(f,1):String("null");}
String jsonBool(bool b) {return b?"true":"false";}
void statusHandler() {
  if(!authorize()) return;
  String gasState=!hardware?"Chưa kích hoạt phần cứng":
    (GAS_ON_RAW<0 || GAS_ON_RAW>=4095)?"Ngưỡng gas chưa hợp lệ":
    !gasWarmed?"Đang làm nóng cảm biến":gasLogic.exceeded?
    (gasBuzzerOn?"GAS VƯỢT NGƯỠNG — còi đang kêu":"GAS VƯỢT NGƯỠNG — còi đang nghỉ giữa các lượt"):
    gasBuzzerOn?"Còi đang hoàn tất lượt cảnh báo":"Không vượt ngưỡng đã cài";
  String sky=light.sky==LightLogic::NIGHT?"Tối":light.sky==LightLogic::DAY?"Sáng":"Chưa xác định";
  String s="{\"hardware\":"+jsonBool(hardware)+",\"camera\":"+jsonBool(cameraReady);
  s+=",\"stream\":"+jsonBool(streamReady);
  s+=",\"ip\":\""+(WiFi.status()==WL_CONNECTED?WiFi.localIP():WiFi.softAPIP()).toString()+"\"";
  s+=",\"ldrRaw\":"+(ldrRaw<0?String("null"):String(ldrRaw));
  s+=",\"ldrDarkLevel\":"+String(LDR_DARK_IS_HIGH?1:0);
  s+=",\"ldrPin\":"+String(PIN_LDR);
  s+=",\"lightConfirming\":"+jsonBool(light.confirming());
  s+=",\"lightPendingDark\":"+jsonBool(light.pendingDark());
  s+=",\"lightRemainingMs\":"+String(light.remainingMs(millis()));
  s+=",\"lightConfirmMs\":"+String(light.confirmMs);
  s+=",\"temp\":"+jsonNumber(temperature)+",\"distance\":"+jsonNumber(distanceCm);
  s+=",\"light\":"+jsonBool(light.on)+",\"lightManual\":"+jsonBool(light.manual)+",\"sky\":\""+sky+"\"";
  s+=",\"fan\":"+jsonBool(fan);
  s+=",\"door\":"+jsonBool(door)+",\"doorManual\":"+jsonBool(doorManual);
  s+=",\"gasRaw\":"+(gasRaw<0?String("null"):String(gasRaw))+",\"gasState\":\""+gasState+"\"}";
  server.sendHeader("Cache-Control","no-store");server.send(200,"application/json; charset=utf-8",s);
}
void controlHandler() {
  if(!authorize()) return;
  if(!hardware){server.send(409,"text/plain; charset=utf-8","Chưa xác nhận sơ đồ chân");return;}
  String device=server.arg("device"),value=server.arg("value");bool valid=true;
  if(device=="light") {
    if(value=="auto") light.automatic();
    else if(value=="on" || value=="off") light.command(value=="on");
    else valid=false;
  } else if(device=="door") {
    if(value=="open"){doorLogic.holdOpen();doorManual=true;setDoor(true);}
    else if(value=="auto"){doorLogic.automatic();doorManual=false;}
    else valid=false;
  } else valid=false;
  applyOutputs();server.send(valid?200:400,"text/plain",valid?"OK":"Invalid command");
}
void initCamera() {
  if(!CAMERA_ENABLED || CAMERA_PHYSICALLY_DISCONNECTED || !cameraMapValid()) return;
  camera_config_t c={};
  c.ledc_channel=LEDC_CHANNEL_0;c.ledc_timer=LEDC_TIMER_0;
  c.pin_d0=CAM_D0;c.pin_d1=CAM_D1;c.pin_d2=CAM_D2;c.pin_d3=CAM_D3;
  c.pin_d4=CAM_D4;c.pin_d5=CAM_D5;c.pin_d6=CAM_D6;c.pin_d7=CAM_D7;
  c.pin_xclk=CAM_XCLK;c.pin_pclk=CAM_PCLK;c.pin_vsync=CAM_VSYNC;c.pin_href=CAM_HREF;
  c.pin_sccb_sda=CAM_SDA;c.pin_sccb_scl=CAM_SCL;c.pin_pwdn=CAM_PWDN;c.pin_reset=CAM_RESET;
  c.xclk_freq_hz=20000000;c.pixel_format=PIXFORMAT_JPEG;c.frame_size=FRAMESIZE_QVGA;
  c.jpeg_quality=12;c.fb_count=1;c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
  c.fb_location=psramFound()?CAMERA_FB_IN_PSRAM:CAMERA_FB_IN_DRAM;
  cameraReady=esp_camera_init(&c)==ESP_OK;
}
void captureHandler() {
  if(!authorize()) return;
  if(!cameraReady){server.send(503,"text/plain","Camera not ready");return;}
  if(cameraMutex && xSemaphoreTake(cameraMutex,pdMS_TO_TICKS(250))!=pdTRUE){
    server.send(503,"text/plain","Camera busy; use the Python preview");return;
  }
  camera_fb_t *fb=esp_camera_fb_get();
  if(!fb){if(cameraMutex)xSemaphoreGive(cameraMutex);server.send(503,"text/plain","Capture failed");return;}
  server.sendHeader("Cache-Control","no-store");
  server.send_P(200,"image/jpeg",(const char*)fb->buf,fb->len);
  esp_camera_fb_return(fb);
  if(cameraMutex)xSemaphoreGive(cameraMutex);
}
void setup() {
  Serial.begin(115200);
  light.onWhenDark=LIGHT_ON_WHEN_DARK;
  doorLogic.thresholdCm=DOOR_NEAR_CM;doorLogic.holdMs=DOOR_HOLD_MS;
  doorLogic.closeOnNoEcho=CLOSE_ON_NO_ECHO;
  gasLogic.beepMs=GAS_BEEP_MS;gasLogic.pauseMs=GAS_PAUSE_MS;
  // Reserve camera LEDC resources before allocating servo channel 6 (timer 3).
  initCamera();
  hardware=hardwareMapValid();
  if(hardware) {
    initOutput(PIN_LIGHT,LIGHT_ACTIVE_HIGH);initOutput(PIN_FAN,FAN_ACTIVE_HIGH);
    initOutput(PIN_BUZZER,BUZZER_ACTIVE_HIGH);
    pinMode(PIN_BUTTON,INPUT_PULLUP);buttonRaw=buttonStable=digitalRead(PIN_BUTTON);
    pinMode(PIN_LDR,INPUT_PULLUP);
    pinMode(PIN_TRIG,OUTPUT);digitalWrite(PIN_TRIG,LOW);pinMode(PIN_ECHO,INPUT);
    if(!ledcAttachChannel(PIN_SERVO,50,14,6)) {
      hardware=false;Serial.println("Servo PWM failed; hardware disabled");
    } else {
      servoAngle(SERVO_CLOSED_DEG);
      oneWire.begin(PIN_TEMP);thermometer.begin();thermometer.setWaitForConversion(false);
      thermometer.requestTemperatures();analogReadResolution(12);
    }
  }
  Serial.println(hardware?"Hardware enabled":"Hardware disabled: check Config.h and schematic");
  WiFi.mode(WIFI_STA);
  if(strlen(WIFI_SSID)) {
    WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
    uint32_t start=millis();
    while(WiFi.status()!=WL_CONNECTED && (uint32_t)(millis()-start)<12000) {
      pollSensors(millis());delay(5);
    }
  }
  if(WiFi.status()!=WL_CONNECTED){WiFi.mode(WIFI_AP);WiFi.softAP(AP_NAME,AP_PASSWORD);Serial.println(WiFi.softAPIP());}
  else Serial.println(WiFi.localIP());
  server.on("/",HTTP_GET,[]{if(authorize()) server.send_P(200,"text/html; charset=utf-8",WEB_UI);});
  server.on("/api/status",HTTP_GET,statusHandler);
  server.on("/api/control",HTTP_POST,controlHandler);
  server.on("/capture",HTTP_GET,captureHandler);
  server.onNotFound([]{server.send(404,"text/plain","Not found");});
  server.begin();
  if(cameraReady)streamReady=startStreamServer();
}
void loop() {server.handleClient();pollSensors(millis());delay(2);}
