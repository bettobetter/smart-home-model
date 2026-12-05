#pragma once
#include <esp_http_server.h>
#include <base64.h>
#include "freertos/semphr.h"

// A separate HTTP task serves ONE stream client without blocking sensor loop.
SemaphoreHandle_t cameraMutex=nullptr;
httpd_handle_t streamServer=nullptr;
String streamAuthorization;

esp_err_t streamHandler(httpd_req_t *req){
  size_t size=httpd_req_get_hdr_value_len(req,"Authorization");
  char supplied[256]={};
  if(size==0 || size>=sizeof(supplied) ||
     httpd_req_get_hdr_value_str(req,"Authorization",supplied,sizeof(supplied))!=ESP_OK ||
     streamAuthorization!=supplied){
    httpd_resp_set_status(req,"401 Unauthorized");
    httpd_resp_set_hdr(req,"WWW-Authenticate","Basic realm=\"SmartHome camera\"");
    return httpd_resp_send(req,"Authentication required",HTTPD_RESP_USE_STRLEN);
  }
  httpd_resp_set_type(req,"multipart/x-mixed-replace; boundary=smarthomeframe");
  httpd_resp_set_hdr(req,"Cache-Control","no-store");
  while(true){
    uint32_t started=millis();
    if(xSemaphoreTake(cameraMutex,pdMS_TO_TICKS(1000))!=pdTRUE)return ESP_FAIL;
    camera_fb_t *fb=esp_camera_fb_get();
    if(!fb){xSemaphoreGive(cameraMutex);return ESP_FAIL;}
    char header[160];
    int n=snprintf(header,sizeof(header),
      "\r\n--smarthomeframe\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",(unsigned)fb->len);
    esp_err_t result=httpd_resp_send_chunk(req,header,n);
    if(result==ESP_OK)result=httpd_resp_send_chunk(req,(const char*)fb->buf,fb->len);
    esp_camera_fb_return(fb);xSemaphoreGive(cameraMutex);
    if(result!=ESP_OK)return result;
    uint32_t elapsed=millis()-started;
    vTaskDelay(pdMS_TO_TICKS(elapsed<STREAM_FRAME_INTERVAL_MS?STREAM_FRAME_INTERVAL_MS-elapsed:1));
  }
}
bool startStreamServer(){
  cameraMutex=xSemaphoreCreateMutex();
  if(!cameraMutex)return false;
  streamAuthorization="Basic "+base64::encode(String(WEB_USER)+":"+WEB_PASSWORD);
  httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
  cfg.server_port=81;cfg.ctrl_port=32769;cfg.stack_size=6144;
  cfg.send_wait_timeout=3;cfg.recv_wait_timeout=3;cfg.max_open_sockets=2;
  if(httpd_start(&streamServer,&cfg)!=ESP_OK)return false;
  httpd_uri_t route={};route.uri="/stream";route.method=HTTP_GET;route.handler=streamHandler;
  return httpd_register_uri_handler(streamServer,&route)==ESP_OK;
}
