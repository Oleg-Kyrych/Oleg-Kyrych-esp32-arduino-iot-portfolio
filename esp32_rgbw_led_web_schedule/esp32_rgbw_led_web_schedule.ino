#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "time.h"
#include <driver/ledc.h>
#include <esp32-hal-ledc.h>




// ===================== USER CONFIG =====================
// ---- WiFi ----
const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";



// ---- LED Pins & Settings ----
#define USE_WHITE_CHANNEL 0   // set to 1 if you have a separate White channel
const int PIN_R = 18;
const int PIN_G = 5;
const int PIN_B = 19;
const int PIN_W = 21;  // used only if USE_WHITE_CHANNEL==1

// Common anode strip? If true, PWM must be inverted (duty = max - value)
const bool COMMON_ANODE = false;

// LEDC settings
const int LEDC_FREQ = 1000;  // Hz
const int LEDC_RES_BITS = 12; // 12-bit resolution (0..4095)

// ---- Time / Timezone ----
// Europe/Kyiv timezone (EET/EEST DST rules)
// TZ format: std offset [dst [offset]],start[/time],end[/time]
// EET is UTC+2 (negative sign because of POSIX), EEST is UTC+3
const char* TZ_EUROPE_KYIV = "EET-2EEST,M3.5.0/3,M10.5.0/4";
const char* NTP1 = "pool.ntp.org";
const char* NTP2 = "time.nist.gov";

// ===================== GLOBALS =====================
WebServer server(80);
WiFiClient espClient;
Preferences prefs;

// LEDC Channels
const int CH_R = 0;
const int CH_G = 1;
const int CH_B = 2;
const int CH_W = 3; // used if white available
const int MAX_DUTY = (1 << LEDC_RES_BITS) - 1;
struct RGBW { uint8_t r=255,g=255,b=255,w=0; };
String s;
// Modes
enum Mode : uint8_t { MODE_STATIC=0, MODE_BLINK=1, MODE_CROSSFADE=2 };

struct ScheduleEntry {
  uint16_t year = 0;  // 0 = С–РіРЅРѕСЂСѓРІР°С‚Рё РґР°С‚Сѓ
  uint8_t month = 0;
  uint8_t day = 0;
  
  
  uint8_t start_h=0, start_m=0; // inclusive
  uint8_t end_h=0,   end_m=0;   // exclusive
  Mode mode = MODE_STATIC;
  RGBW c1; RGBW c2;
  uint8_t brightness = 255;
  uint16_t blink_ms = 800;
  uint16_t fade_ms = 3000;
  bool enabled = false;
};
struct State {
  Mode mode = MODE_STATIC;
  RGBW c1;                  // primary color
  RGBW c2;                  // secondary for crossfade
  uint8_t brightness = 255; // 0..255 master
  uint16_t blink_ms = 800;  // on/off duration each (square wave => full period = 2*blink_ms)
  uint16_t fade_ms  = 3000; // full cycle duration for crossfade
  bool power = true;        // global on/off
  bool autoschedule = true; // if true, scheduler can override state
} state;
const char* modeName(Mode m){
  switch(m){
    case MODE_STATIC: return "STATIC";
    case MODE_BLINK: return "BLINK";
    case MODE_CROSSFADE: return "CROSSFADE";
    default: return "UNKNOWN";
  }
}







const size_t MAX_SCHEDULE = 8;
ScheduleEntry scheduleTbl[MAX_SCHEDULE];

RGBW lerp(const RGBW&a, const RGBW&b, float t){
  RGBW o; o.r=a.r + (int)((b.r-a.r)*t); o.g=a.g + (int)((b.g-a.g)*t); o.b=a.b + (int)((b.b-a.b)*t); o.w=a.w + (int)((b.w-a.w)*t); return o;
}
// Runtime
unsigned long lastAnimMs = 0;
unsigned long lastScheduleCheck = 0;

// ===================== UTIL =====================
uint32_t clamp8(int v){ if(v<0) return 0; if(v>255) return 255; return (uint8_t)v; }

void saveConfig();
void applyOutput(const RGBW &rgbw, uint8_t master);
void applyCurrentFrame();
void handleScheduler();

// time helpers
void printLocal(const char* tag){
  time_t now = time(nullptr);
  struct tm tinfo; localtime_r(&now, &tinfo);
  char buf[64]; strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tinfo);
  Serial.printf("[%s] %s\n", tag, buf);
}

bool timeInRange(uint8_t sh, uint8_t sm, uint8_t eh, uint8_t em, uint8_t h, uint8_t m){
  int s = sh*60 + sm;
  int e = eh*60 + em;
  int t = h*60 + m;
  if(s==e) return false;        // zero-length
  if(s<e) return t>=s && t<e;   // same day
  // overnight wrap (e.g., 22:00-02:00)
  return (t>=s) || (t<e);
}

// ===================== LEDC =====================
void setupLEDC(){
  ledc_timer_config_t timer = {
    .speed_mode       = LEDC_HIGH_SPEED_MODE,
    .duty_resolution  = (ledc_timer_bit_t)LEDC_RES_BITS,
    .timer_num        = LEDC_TIMER_0,
    .freq_hz          = LEDC_FREQ,
    .clk_cfg          = LEDC_AUTO_CLK
  };
  ledc_timer_config(&timer);

  // РџСЂРёРІвЂ™СЏР·СѓС”РјРѕ РєРѕР¶РµРЅ РєР°РЅР°Р» РґРѕ СЃРІРѕРіРѕ GPIO
  ledc_channel_config_t ch_r = {
    .gpio_num       = PIN_R,
    .speed_mode     = LEDC_HIGH_SPEED_MODE,
    .channel        = (ledc_channel_t)CH_R,
    .intr_type      = LEDC_INTR_DISABLE,
    .timer_sel      = LEDC_TIMER_0,
    .duty           = 0,
    .hpoint         = 0
  };
  ledc_channel_config(&ch_r);

  ledc_channel_config_t ch_g = ch_r; ch_g.gpio_num = PIN_G; ch_g.channel = (ledc_channel_t)CH_G; ledc_channel_config(&ch_g);
  ledc_channel_config_t ch_b = ch_r; ch_b.gpio_num = PIN_B; ch_b.channel = (ledc_channel_t)CH_B; ledc_channel_config(&ch_b);
  ledc_channel_config_t ch_w = ch_r; ch_w.gpio_num = PIN_W; ch_w.channel = (ledc_channel_t)CH_W; ledc_channel_config(&ch_w);

}

void writeChannel(int ch, int value) { // value: 0..MAX_DUTY
  int duty = COMMON_ANODE ? (MAX_DUTY - value) : value;
  ledc_set_duty(LEDC_HIGH_SPEED_MODE, (ledc_channel_t)ch, duty);
  ledc_update_duty(LEDC_HIGH_SPEED_MODE, (ledc_channel_t)ch);
}

void applyOutput(const RGBW &rgbw, uint8_t master){
  // master scale 0..255
  auto scale = [&](uint8_t v){ return (int)((v * (int)master) / 255); };
  uint8_t r = scale(rgbw.r);
  uint8_t g = scale(rgbw.g);
  uint8_t b = scale(rgbw.b);
  uint8_t w = scale(rgbw.w);

#if USE_WHITE_CHANNEL
  // optional: naive RGB->W extraction if white not explicitly set
  // Uncomment if you prefer auto-white from RGB
  // uint8_t w_auto = min(min(r,g), b);
  // r -= w_auto; g -= w_auto; b -= w_auto; w = max(w, w_auto);
#endif
  // map 0..255 -> 0..MAX_DUTY
  auto mapDuty = [&](uint8_t v){ return (int)( (v * (uint32_t)MAX_DUTY) / 255 ); };
  writeChannel(CH_R, mapDuty(r));
  writeChannel(CH_G, mapDuty(g));
  writeChannel(CH_B, mapDuty(b));
  writeChannel(CH_W, mapDuty(w));

}

// ===================== NETWORK =====================
void connectWiFi(){
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("Connecting WiFi to %s\n", WIFI_SSID);
  unsigned long start = millis();
  while(WiFi.status()!=WL_CONNECTED){
    delay(250);
    Serial.print(".");
    if(millis()-start>20000) break;
  }
  Serial.println();
  if(WiFi.status()==WL_CONNECTED){
    Serial.printf("WiFi OK: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("WiFi NOT connected");
  }
}



// ===================== STORAGE =====================
void saveConfig(){
  prefs.begin("LEDCTL", false);
  StaticJsonDocument<2048> doc;
  doc["power"] = state.power;
  doc["mode"] = modeName(state.mode);
  doc["brightness"] = state.brightness;
  doc["blink_ms"] = state.blink_ms;
  doc["fade_ms"]  = state.fade_ms;
  doc["autoschedule"] = state.autoschedule;
  JsonObject j1 = doc.createNestedObject("c1"); j1["r"]=state.c1.r; j1["g"]=state.c1.g; j1["b"]=state.c1.b; j1["w"]=state.c1.w;
  JsonObject j2 = doc.createNestedObject("c2"); j2["r"]=state.c2.r; j2["g"]=state.c2.g; j2["b"]=state.c2.b; j2["w"]=state.c2.w;

  JsonArray arr = doc.createNestedArray("schedule");
  for(size_t i=0;i<MAX_SCHEDULE;i++){
    JsonObject o = arr.createNestedObject();
    o["enabled"] = scheduleTbl[i].enabled;
    o["sh"] = scheduleTbl[i].start_h; o["sm"] = scheduleTbl[i].start_m;
    o["eh"] = scheduleTbl[i].end_h;   o["em"] = scheduleTbl[i].end_m;
    o["mode"] = modeName(scheduleTbl[i].mode);
    JsonObject oc1 = o.createNestedObject("c1"); oc1["r"]=scheduleTbl[i].c1.r; oc1["g"]=scheduleTbl[i].c1.g; oc1["b"]=scheduleTbl[i].c1.b; oc1["w"]=scheduleTbl[i].c1.w;
    JsonObject oc2 = o.createNestedObject("c2"); oc2["r"]=scheduleTbl[i].c2.r; oc2["g"]=scheduleTbl[i].c2.g; oc2["b"]=scheduleTbl[i].c2.b; oc2["w"]=scheduleTbl[i].c2.w;
    o["brightness"] = scheduleTbl[i].brightness;
    o["blink_ms"] = scheduleTbl[i].blink_ms;
    o["fade_ms"]  = scheduleTbl[i].fade_ms;
    o["year"] = scheduleTbl[i].year;
    o["month"] = scheduleTbl[i].month;
    o["day"] = scheduleTbl[i].day;
  }
  String s; serializeJson(doc, s);
  prefs.putString("cfg", s);
  prefs.end();
}

void loadConfig(){
  prefs.begin("LEDCTL", true);
  String s = prefs.getString("cfg", "");
  prefs.end();
  if(s.length()==0){
    // Defaults
state.c1 = {255,0,0,0};
state.c2 = {0,0,255,0};
    // example schedule
    // scheduleTbl[0] default
scheduleTbl[0] = ScheduleEntry();
scheduleTbl[0].start_h = 3;
scheduleTbl[0].start_m = 0;
scheduleTbl[0].end_h   = 4;
scheduleTbl[0].end_m   = 0;
scheduleTbl[0].mode    = MODE_STATIC;
scheduleTbl[0].c1      = {255,200,180,0};
scheduleTbl[0].c2      = {0,0,0,0};
scheduleTbl[0].brightness = 180;
scheduleTbl[0].blink_ms   = 800;
scheduleTbl[0].fade_ms    = 3000;
scheduleTbl[0].enabled    = true;

// scheduleTbl[1] default
scheduleTbl[1] = ScheduleEntry();
scheduleTbl[1].start_h = 18;
scheduleTbl[1].start_m = 0;
scheduleTbl[1].end_h   = 22;
scheduleTbl[1].end_m   = 0;
scheduleTbl[1].mode    = MODE_CROSSFADE;
scheduleTbl[1].c1      = {255,0,0,0};
scheduleTbl[1].c2      = {0,0,255,0};
scheduleTbl[1].brightness = 220;
scheduleTbl[1].blink_ms   = 600;
scheduleTbl[1].fade_ms    = 3500;
scheduleTbl[1].enabled    = true;

    saveConfig();
    return;
  }
  StaticJsonDocument<4096> doc;
  auto err = deserializeJson(doc, s);
  if(err){ Serial.println("Config JSON parse error, using defaults"); return; }
  state.power = doc["power"].as<bool>();
  String mm = doc["mode"].as<String>(); mm.toUpperCase();
  if(mm=="STATIC") state.mode=MODE_STATIC; else if(mm=="BLINK") state.mode=MODE_BLINK; else state.mode=MODE_CROSSFADE;
  state.brightness = clamp8(doc["brightness"].as<int>());
  state.blink_ms = doc["blink_ms"].as<uint16_t>();
  state.fade_ms = doc["fade_ms"].as<uint16_t>();
  state.autoschedule = doc["autoschedule"].as<bool>();
  JsonObject j1 = doc["c1"]; state.c1.r=j1["r"]; state.c1.g=j1["g"]; state.c1.b=j1["b"]; state.c1.w=j1["w"];
  JsonObject j2 = doc["c2"]; state.c2.r=j2["r"]; state.c2.g=j2["g"]; state.c2.b=j2["b"]; state.c2.w=j2["w"];
  JsonArray arr = doc["schedule"].as<JsonArray>();
  for(size_t i=0;i<MAX_SCHEDULE;i++) scheduleTbl[i]=ScheduleEntry();
  if(!arr.isNull()){
    size_t n = min((size_t)arr.size(), MAX_SCHEDULE);
    for(size_t i=0;i<n;i++){
      JsonObject o = arr[i];
      ScheduleEntry e;
      e.enabled = o["enabled"].as<bool>();
      e.start_h = o["sh"].as<uint8_t>(); e.start_m = o["sm"].as<uint8_t>();
      e.end_h   = o["eh"].as<uint8_t>(); e.end_m   = o["em"].as<uint8_t>();
      String m2 = o["mode"].as<String>(); m2.toUpperCase();
      if(m2=="STATIC") e.mode=MODE_STATIC; else if(m2=="BLINK") e.mode=MODE_BLINK; else e.mode=MODE_CROSSFADE;
      JsonObject oc1 = o["c1"]; e.c1.r=oc1["r"]; e.c1.g=oc1["g"]; e.c1.b=oc1["b"]; e.c1.w=oc1["w"];
      JsonObject oc2 = o["c2"]; e.c2.r=oc2["r"]; e.c2.g=oc2["g"]; e.c2.b=oc2["b"]; e.c2.w=oc2["w"];
      e.brightness = clamp8(o["brightness"].as<int>());
      e.blink_ms = o["blink_ms"].as<uint16_t>();
      e.fade_ms  = o["fade_ms"].as<uint16_t>();
      e.year  = o["year"] .as<uint16_t>();
      e.month = o["month"].as<uint8_t>();
      e.day   = o["day"]  .as<uint8_t>();

      scheduleTbl[i] = e;
    }
  }
}

// ===================== API ENDPOINTS =====================
void handleApiGetState() {
  StaticJsonDocument<512> doc;
  doc["power"] = state.power;
  doc["mode"] = modeName(state.mode);
  doc["brightness"] = state.brightness;
  doc["autoschedule"] = state.autoschedule;
  
  JsonObject c1 = doc.createNestedObject("color1");
  c1["r"] = state.c1.r;
  c1["g"] = state.c1.g;
  c1["b"] = state.c1.b;
  c1["w"] = state.c1.w;
  
  JsonObject c2 = doc.createNestedObject("color2");
  c2["r"] = state.c2.r;
  c2["g"] = state.c2.g;
  c2["b"] = state.c2.b;
  c2["w"] = state.c2.w;
  
  doc["blink_speed"] = state.blink_ms;
  doc["fade_speed"] = state.fade_ms;
  
  time_t now = time(nullptr);
  if(now >= 1000000000){
    struct tm t;
    localtime_r(&now, &t);
    char buf[32];
    strftime(buf, sizeof(buf), "%H:%M:%S", &t);
    doc["time"] = buf;
  }
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleApiSetState() {
  if(!server.hasArg("plain")){
    server.send(400, "application/json", "{\"error\":\"No body\"}");
    return;
  }
  
  String body = server.arg("plain");
  Serial.printf("API command: %s\n", body.c_str());
  
  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, body);
  
  if(err){
    server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
    return;
  }
  
  bool settingsChanged = false;
  
  // РћР±СЂРѕР±РєР° РєРѕРјР°РЅРґ API
  if(doc.containsKey("power")) {
    state.power = doc["power"].as<bool>();
    settingsChanged = true;
  }
  
  if(doc.containsKey("toggle")) {
    state.power = !state.power;
    settingsChanged = true;
  }
  
  if(doc.containsKey("mode")) {
    String modeStr = doc["mode"].as<String>();
    modeStr.toUpperCase();
    if(modeStr == "STATIC" || modeStr == "BLINK" || modeStr == "CROSSFADE") {
      state.mode = modeFromString(modeStr);
      state.lastAnimStart = millis();
      settingsChanged = true;
    }
  }
  
  if(doc.containsKey("brightness")) {
    int b = doc["brightness"].as<int>();
    if(b >= 0 && b <= 255) {
      state.brightness = b;
      settingsChanged = true;
    }
  }
  
  // РћР±СЂРѕР±РєР° РєРѕР»СЊРѕСЂСѓ 1
  if(doc.containsKey("color1")) {
    JsonObject color1 = doc["color1"];
    if(color1.containsKey("r")) state.c1.r = clamp8(color1["r"].as<int>());
    if(color1.containsKey("g")) state.c1.g = clamp8(color1["g"].as<int>());
    if(color1.containsKey("b")) state.c1.b = clamp8(color1["b"].as<int>());
    if(color1.containsKey("w")) state.c1.w = clamp8(color1["w"].as<int>());
    settingsChanged = true;
  }
  
  // РћР±СЂРѕР±РєР° РєРѕР»СЊРѕСЂСѓ 2
  if(doc.containsKey("color2")) {
    JsonObject color2 = doc["color2"];
    if(color2.containsKey("r")) state.c2.r = clamp8(color2["r"].as<int>());
    if(color2.containsKey("g")) state.c2.g = clamp8(color2["g"].as<int>());
    if(color2.containsKey("b")) state.c2.b = clamp8(color2["b"].as<int>());
    if(color2.containsKey("w")) state.c2.w = clamp8(color2["w"].as<int>());
    settingsChanged = true;
  }
  
  // РЁРІРёРґРєРѕСЃС‚С–
  if(doc.containsKey("blink_speed")) {
    state.blink_ms = doc["blink_speed"].as<uint16_t>();
    state.lastAnimStart = millis();
    settingsChanged = true;
  }
  
  if(doc.containsKey("fade_speed")) {
    state.fade_ms = doc["fade_speed"].as<uint16_t>();
    state.lastAnimStart = millis();
    settingsChanged = true;
  }
  
  // РџСЂРѕСЃС‚С– РєРѕРјР°РЅРґРё РґР»СЏ РґРѕРґР°С‚РєС–РІ
  if(doc.containsKey("command")) {
    String cmd = doc["command"].as<String>();
    cmd.toLowerCase();
    
    if(cmd == "on") {
      state.power = true;
      settingsChanged = true;
    } else if(cmd == "off") {
      state.power = false;
      settingsChanged = true;
    } else if(cmd == "toggle") {
      state.power = !state.power;
      settingsChanged = true;
    } else if(cmd == "brightness_up") {
      state.brightness = min(255, state.brightness + 25);
      settingsChanged = true;
    } else if(cmd == "brightness_down") {
      state.brightness = max(0, state.brightness - 25);
      settingsChanged = true;
    }
  }
  
  // Р’СЃС‚Р°РЅРѕРІР»РµРЅРЅСЏ RGB РєРѕР»СЊРѕСЂСѓ (РїСЂРѕСЃС‚РёР№ С„РѕСЂРјР°С‚)
  if(doc.containsKey("rgb")) {
    JsonArray rgb = doc["rgb"];
    if(rgb.size() >= 3) {
      state.c1.r = clamp8(rgb[0].as<int>());
      state.c1.g = clamp8(rgb[1].as<int>());
      state.c1.b = clamp8(rgb[2].as<int>());
      state.mode = MODE_STATIC;
      state.lastAnimStart = millis();
      settingsChanged = true;
    }
  }
  
  // Р’СЃС‚Р°РЅРѕРІР»РµРЅРЅСЏ RGBW РєРѕР»СЊРѕСЂСѓ
  if(doc.containsKey("rgbw")) {
    JsonArray rgbw = doc["rgbw"];
    if(rgbw.size() >= 4) {
      state.c1.r = clamp8(rgbw[0].as<int>());
      state.c1.g = clamp8(rgbw[1].as<int>());
      state.c1.b = clamp8(rgbw[2].as<int>());
      state.c1.w = clamp8(rgbw[3].as<int>());
      state.mode = MODE_STATIC;
      state.lastAnimStart = millis();
      settingsChanged = true;
    }
  }
  
  // Р’СЃС‚Р°РЅРѕРІР»РµРЅРЅСЏ РєРѕР»СЊРѕСЂСѓ С‡РµСЂРµР· HEX
  if(doc.containsKey("hex")) {
    String hex = doc["hex"].as<String>();
    hex.trim();
    if(hex.startsWith("#")) hex = hex.substring(1);
    
    if(hex.length() == 6) {
      long color = strtol(hex.c_str(), NULL, 16);
      state.c1.r = (color >> 16) & 0xFF;
      state.c1.g = (color >> 8) & 0xFF;
      state.c1.b = color & 0xFF;
      state.mode = MODE_STATIC;
      state.lastAnimStart = millis();
      settingsChanged = true;
    }
  }
  
  if(settingsChanged) {
    state.userChangedSettings = true;
    scheduleApplied = false;
    saveConfig();
    applyCurrentFrame();
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Settings applied\"}");
  } else {
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"No changes\"}");
  }
}

void handleApiGetSchedule() {
  StaticJsonDocument<2048> doc;
  JsonArray schedule = doc.to<JsonArray>();
  
  for(int i = 0; i < 8; i++) {
    if(scheduleTbl[i].enabled) {
      JsonObject entry = schedule.createNestedObject();
      entry["id"] = i;
      entry["enabled"] = scheduleTbl[i].enabled;
      
      if(scheduleTbl[i].year > 0) {
        entry["date"] = String(scheduleTbl[i].year) + "-" + 
                       String(scheduleTbl[i].month) + "-" + 
                       String(scheduleTbl[i].day);
      }
      
      entry["start"] = String(scheduleTbl[i].start_h) + ":" + 
                      String(scheduleTbl[i].start_m);
      entry["end"] = String(scheduleTbl[i].end_h) + ":" + 
                    String(scheduleTbl[i].end_m);
      entry["mode"] = modeName(scheduleTbl[i].mode);
      entry["brightness"] = scheduleTbl[i].brightness;
      entry["blink_speed"] = scheduleTbl[i].blink_ms;
      entry["fade_speed"] = scheduleTbl[i].fade_ms;
      
      JsonObject c1 = entry.createNestedObject("color1");
      c1["r"] = scheduleTbl[i].c1.r;
      c1["g"] = scheduleTbl[i].c1.g;
      c1["b"] = scheduleTbl[i].c1.b;
      c1["w"] = scheduleTbl[i].c1.w;
      
      JsonObject c2 = entry.createNestedObject("color2");
      c2["r"] = scheduleTbl[i].c2.r;
      c2["g"] = scheduleTbl[i].c2.g;
      c2["b"] = scheduleTbl[i].c2.b;
      c2["w"] = scheduleTbl[i].c2.w;
    }
  }
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleApiGetInfo() {
  StaticJsonDocument<512> doc;
  doc["device"] = "ESP32 LED Controller";
  doc["version"] = "1.0";
  doc["ip"] = WiFi.localIP().toString();
  doc["mac"] = WiFi.macAddress();
  doc["wifi_ssid"] = WiFi.SSID();
  doc["wifi_rssi"] = WiFi.RSSI();
  doc["free_heap"] = ESP.getFreeHeap();
  doc["uptime"] = millis() / 1000;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleApiNotFound() {
  StaticJsonDocument<256> doc;
  doc["error"] = "Endpoint not found";
  doc["available_endpoints"] = "/api/state, /api/set, /api/schedule, /api/info";
  
  String response;
  serializeJson(doc, response);
  server.send(404, "application/json", response);
}





// ===================== WEB =====================
const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="uk">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>ESP32 LED Controller</title>
  <style>
    :root { font-family: system-ui, sans-serif; }
    body { margin: 0; padding: 16px; background: #0b0f14; color: #e6edf3; }
    .card { background: #111827; border-radius: 16px; padding: 16px; margin-bottom: 16px; box-shadow: 0 10px 25px rgba(0,0,0,.3); }
    .row { display:flex; gap:12px; flex-wrap: wrap; }
    .col { flex:1; min-width: 240px; }
    input[type="range"] { width: 100%; }
    label { font-size: 12px; opacity: .8 }
    .pill { display:inline-block; padding:6px 10px; border-radius:999px; background:#1f2937; margin-right:8px; }
    button { padding:10px 14px; border-radius:12px; border:0; background:#2563eb; color:white; cursor:pointer; }
    button.secondary { background:#374151; }
    table { width:100%; border-collapse: collapse; }
    td, th { border-bottom: 1px solid #374151; padding:8px; text-align:left; }
    .small { font-size: 12px; opacity:.8 }
  </style>
</head>
<body>
  <h2>ESP32 LED Controller</h2>
  <div id="online" class="small">вЂ”</div>

  <div class="card">
    <div class="row">
      <div class="col"><label>Р–РёРІР»РµРЅРЅСЏ</label><br>
        <button id="powerBtn">Toggle</button>
        <span class="pill" id="modeTag">вЂ”</span>
        <label><input type="checkbox" id="autoschedule"> РђРІС‚РѕРїР»Р°РЅСѓРІР°РЅРЅСЏ</label>
      </div>
      <div class="col">
        <label>РЇСЃРєСЂР°РІС–СЃС‚СЊ: <span id="bVal">вЂ”</span></label>
        <input type="range" id="brightness" min="0" max="255">
      </div>
      <div class="col">
        <label>Р РµР¶РёРј</label><br>
        <select id="mode">
          <option>STATIC</option>
          <option>BLINK</option>
          <option>CROSSFADE</option>
        </select>
      </div>
    </div>
  </div>

  <div class="card">
    <div class="row">
      <div class="col">
        <h3>РљРѕР»С–СЂ 1</h3>
        <input type="color" id="c1pick" value="#ff0000"><br>
        <label>R <input type="range" id="c1r" min="0" max="255"></label>
        <label>G <input type="range" id="c1g" min="0" max="255"></label>
        <label>B <input type="range" id="c1b" min="0" max="255"></label>
        <label>W <input type="range" id="c1w" min="0" max="255"></label>
      </div>
      <div class="col">
        <h3>РљРѕР»С–СЂ 2</h3>
        <input type="color" id="c2pick" value="#0000ff"><br>
        <label>R <input type="range" id="c2r" min="0" max="255"></label>
        <label>G <input type="range" id="c2g" min="0" max="255"></label>
        <label>B <input type="range" id="c2b" min="0" max="255"></label>
        <label>W <input type="range" id="c2w" min="0" max="255"></label>
      </div>
      <div class="col">
        <h3>РЁРІРёРґРєРѕСЃС‚С–</h3>
        <label>BLINK (ms): <input type="number" id="blink" min="50" max="10000"></label><br>
        <label>FADE (ms): <input type="number" id="fade" min="200" max="60000"></label><br><br>
        <button id="apply">Р—Р°СЃС‚РѕСЃСѓРІР°С‚Рё</button>
      </div>
    </div>
  </div>

  <div class="card">
    <h3>РџР»Р°РЅСѓРІР°РЅРЅСЏ</h3>
    <p class="small">РџСЂРёРєР»Р°РґРё: 03:00вЂ“04:00 СЃС‚Р°С‚РёС‡РЅРёР№ РєРѕР»С–СЂ; 18:00вЂ“22:00 РїРµСЂРµР»РёРІР°РЅРЅСЏ РґРІРѕС… РєРѕР»СЊРѕСЂС–РІ. Р”Рѕ 8 С–РЅС‚РµСЂРІР°Р»С–РІ.</p>
    <table>
      <thead><tr><th>#</th><th>РЈРІС–РјРєРЅ.</th><th>Р”Р°С‚Р°</th><th>РџРѕС‡Р°С‚РѕРє</th><th>РљС–РЅРµС†СЊ</th><th>Р РµР¶РёРј</th><th>РљРѕР»С–СЂ1</th><th>РљРѕР»С–СЂ2</th><th>РЇСЃРєСЂ.</th><th>Blink</th><th>Fade</th></tr></thead>
      <tbody id="sbody"></tbody>
    </table>
    <br>
    <button id="saveSched">Р—Р±РµСЂРµРіС‚Рё СЂРѕР·РєР»Р°Рґ</button>
  </div>

<script>
const $ = (s)=>document.querySelector(s);
const bval = $('#bVal');

function rgbToHex(r,g,b){ return '#'+[r,g,b].map(v=>v.toString(16).padStart(2,'0')).join(''); }
function hexToRgb(hex){ const v = hex.replace('#',''); return {r:parseInt(v.slice(0,2),16), g:parseInt(v.slice(2,4),16), b:parseInt(v.slice(4,6),16)} }

async function fetchState(){
  const r = await fetch('/state');
  return await r.json();
}

function fill(state){
  $('#online').textContent = 'WiFi OK | '+state.ip+' | time '+state.time;
  $('#modeTag').textContent = state.mode;
  $('#mode').value = state.mode;
  $('#autoschedule').checked = state.autoschedule;
  $('#brightness').value = state.brightness; 
  bval.textContent = state.brightness;

  const c1 = state.c1, c2 = state.c2;
  $('#c1r').value=c1.r; $('#c1g').value=c1.g; $('#c1b').value=c1.b; $('#c1w').value=c1.w; 
  $('#c1pick').value=rgbToHex(c1.r,c1.g,c1.b);
  $('#c2r').value=c2.r; $('#c2g').value=c2.g; $('#c2b').value=c2.b; $('#c2w').value=c2.w;
  $('#c2pick').value=rgbToHex(c2.r,c2.g,c2.b);
  $('#blink').value = state.blink_ms; 
  $('#fade').value = state.fade_ms;
}

function fillSchedule(sched) {
  const body = document.getElementById("sbody");
  body.innerHTML = "";

  for (let i = 0; i < sched.length; i++) {
    const e = sched[i];
    const tr = document.createElement("tr");

    tr.innerHTML = `
      <td>${i+1}</td>
      <td><input type="checkbox" id="en${i}" ${e.enabled ? 'checked':''}></td>
      <td><input type="date" id="dt${i}"></td>
      <td><input type="time" id="sh${i}"></td>
      <td><input type="time" id="eh${i}"></td>
      <td>
        <select id="md${i}">
          <option>STATIC</option>
          <option>BLINK</option>
          <option>CROSSFADE</option>
        </select>
      </td>
      <td><input type="color" id="c1p${i}" value="#000000"></td>
      <td><input type="color" id="c2p${i}" value="#000000"></td>
      <td><input type="number" id="br${i}" min="0" max="255"></td>
      <td><input type="number" id="bl${i}" min="50" max="10000"></td>
      <td><input type="number" id="fd${i}" min="200" max="60000"></td>
    `;

    body.appendChild(tr);

    // --- Р’Р†Р”РќРћР’Р›Р®Р„РњРћ Р”РђРќР† ---

    // Р”Р°С‚Р°
    if (e.year && e.month && e.day) {
      document.getElementById(`dt${i}`).value =
        `${String(e.year).padStart(4,'0')}-${String(e.month).padStart(2,'0')}-${String(e.day).padStart(2,'0')}`;
    }

    // Р§Р°СЃ РїРѕС‡Р°С‚РєСѓ
    document.getElementById(`sh${i}`).value =
      `${String(e.sh).padStart(2,'0')}:${String(e.sm).padStart(2,'0')}`;

    // Р§Р°СЃ РєС–РЅС†СЏ
    document.getElementById(`eh${i}`).value =
      `${String(e.eh).padStart(2,'0')}:${String(e.em).padStart(2,'0')}`;

    // Р РµР¶РёРј
    document.getElementById(`md${i}`).value = e.mode;

    // РљРѕР»СЊРѕСЂРё
    document.getElementById(`c1p${i}`).value = rgbToHex(e.c1.r, e.c1.g, e.c1.b);
    document.getElementById(`c2p${i}`).value = rgbToHex(e.c2.r, e.c2.g, e.c2.b);

    // РЇСЃРєСЂР°РІС–СЃС‚СЊ + blink + fade
    document.getElementById(`br${i}`).value = e.brightness;
    document.getElementById(`bl${i}`).value = e.blink_ms;
    document.getElementById(`fd${i}`).value = e.fade_ms;
  }
}

async function apply(){
  const c1 = { 
    r: +$('#c1r').value, 
    g: +$('#c1g').value, 
    b: +$('#c1b').value, 
    w: +$('#c1w').value 
  };
  const c2 = { 
    r: +$('#c2r').value, 
    g: +$('#c2g').value, 
    b: +$('#c2b').value, 
    w: +$('#c2w').value 
  };

  const body = {
    power: true,
    mode: $('#mode').value,
    brightness: +$('#brightness').value,
    blink_ms: +$('#blink').value,
    fade_ms: +$('#fade').value,
    autoschedule: $('#autoschedule').checked,
    c1, c2
  };

  await fetch('/cmd', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)});
  alert('РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ Р·Р°СЃС‚РѕСЃРѕРІР°РЅС–');
}

async function saveSched() {
  const rows = 8;
  const sched = [];

  for (let i = 0; i < rows; i++) {

    // Р§РёС‚Р°РЅРЅСЏ РґР°С‚Рё
    let year = 0, month = 0, day = 0;
    const dv = document.getElementById(`dt${i}`).value;
    if (dv) {
      [year, month, day] = dv.split('-').map(Number);
    }

    // Р§РёС‚Р°РЅРЅСЏ С‡Р°СЃСѓ
    const [sh, sm] = document.getElementById(`sh${i}`).value.split(':').map(Number);
    const [eh, em] = document.getElementById(`eh${i}`).value.split(':').map(Number);

    // Р¤РѕСЂРјСѓС”РјРѕ РѕР±'С”РєС‚
    sched.push({
      enabled: document.getElementById(`en${i}`).checked,
      year, month, day,
      sh, sm, eh, em,
      mode: document.getElementById(`md${i}`).value,

      c1: hexToRgb(document.getElementById(`c1p${i}`).value),
      c2: hexToRgb(document.getElementById(`c2p${i}`).value),

      brightness: +document.getElementById(`br${i}`).value,
      blink_ms: +document.getElementById(`bl${i}`).value,
      fade_ms: +document.getElementById(`fd${i}`).value
    });
  }

  await fetch('/save_sched', {
    method:'POST',
    headers:{'Content-Type':'application/json'},
    body: JSON.stringify(sched)
  });

  alert("Р РѕР·РєР»Р°Рґ Р·Р±РµСЂРµР¶РµРЅРѕ");
}

document.getElementById("saveSched").onclick = saveSched;



$('#apply').onclick = apply;
$('#brightness').oninput = e=>bval.textContent = e.target.value;

window.onload = async ()=>{
  const s = await fetchState();
  fill(s);
  fillSchedule(s.schedule);
};
</script>
</body></html>
)HTML";

void handleRoot(){ server.setContentLength(CONTENT_LENGTH_UNKNOWN); server.send(200, "text/html; charset=utf-8", INDEX_HTML); }

void jsonState(JsonDocument &doc){
  doc["power"]=state.power;
  doc["mode"]=modeName(state.mode);
  doc["autoschedule"]=state.autoschedule;
  doc["brightness"]=state.brightness;
  doc["blink_ms"]=state.blink_ms;
  doc["fade_ms"]=state.fade_ms;
  JsonObject j1=doc.createNestedObject("c1"); j1["r"]=state.c1.r; j1["g"]=state.c1.g; j1["b"]=state.c1.b; j1["w"]=state.c1.w;
  JsonObject j2=doc.createNestedObject("c2"); j2["r"]=state.c2.r; j2["g"]=state.c2.g; j2["b"]=state.c2.b; j2["w"]=state.c2.w;
  JsonArray arr = doc.createNestedArray("schedule");
  for(size_t i=0;i<MAX_SCHEDULE;i++){
    JsonObject o = arr.createNestedObject();
    o["enabled"]=scheduleTbl[i].enabled;
    o["sh"]=scheduleTbl[i].start_h; o["sm"]=scheduleTbl[i].start_m;
    o["eh"]=scheduleTbl[i].end_h;   o["em"]=scheduleTbl[i].end_m;
    o["mode"]=modeName(scheduleTbl[i].mode);
    JsonObject oc1=o.createNestedObject("c1"); oc1["r"]=scheduleTbl[i].c1.r; oc1["g"]=scheduleTbl[i].c1.g; oc1["b"]=scheduleTbl[i].c1.b; oc1["w"]=scheduleTbl[i].c1.w;
    JsonObject oc2=o.createNestedObject("c2"); oc2["r"]=scheduleTbl[i].c2.r; oc2["g"]=scheduleTbl[i].c2.g; oc2["b"]=scheduleTbl[i].c2.b; oc2["w"]=scheduleTbl[i].c2.w;
    o["brightness"]=scheduleTbl[i].brightness;
    o["blink_ms"]=scheduleTbl[i].blink_ms;
    o["fade_ms"]=scheduleTbl[i].fade_ms;
    o["year"] = scheduleTbl[i].year;
    o["month"] = scheduleTbl[i].month;
    o["day"] = scheduleTbl[i].day;
  }
  doc["ip"]=WiFi.localIP().toString();
  time_t now=time(nullptr); struct tm t; localtime_r(&now,&t);
  char buf[32]; strftime(buf,sizeof(buf),"%H:%M",&t); doc["time"]=buf;
}

void handleState(){ StaticJsonDocument<4096> doc; jsonState(doc); String s; serializeJson(doc,s); server.send(200,"application/json",s); }

void handleControl(){
  if(server.hasArg("plain")){
    StaticJsonDocument<1024> doc; auto err = deserializeJson(doc, server.arg("plain"));
    if(err){ server.send(400,"text/plain","bad json"); return; }
    if(doc.containsKey("power")) state.power = doc["power"].as<bool>();
    if(doc.containsKey("autoschedule")) state.autoschedule = doc["autoschedule"].as<bool>();
    if(doc.containsKey("mode")){
      String m=doc["mode"].as<String>(); m.toUpperCase();
      if(m=="STATIC") state.mode=MODE_STATIC; else if(m=="BLINK") state.mode=MODE_BLINK; else if(m=="CROSSFADE") state.mode=MODE_CROSSFADE;
    }
    if(doc.containsKey("brightness")) state.brightness = clamp8(doc["brightness"].as<int>());
    if(doc.containsKey("blink_ms")) state.blink_ms = doc["blink_ms"].as<uint16_t>();
    if(doc.containsKey("fade_ms"))  state.fade_ms  = doc["fade_ms"].as<uint16_t>();
    auto setColor=[&](JsonObject o, RGBW &c){ if(o.containsKey("r")) c.r=clamp8(o["r"].as<int>()); if(o.containsKey("g")) c.g=clamp8(o["g"].as<int>()); if(o.containsKey("b")) c.b=clamp8(o["b"].as<int>()); if(o.containsKey("w")) c.w=clamp8(o["w"].as<int>()); };
    if(doc.containsKey("c1")) setColor(doc["c1"].as<JsonObject>(), state.c1);
    if(doc.containsKey("c2")) setColor(doc["c2"].as<JsonObject>(), state.c2);
    saveConfig();
    server.send(200,"text/plain","ok");
  } else server.send(400,"text/plain","no body");
}

void handleSchedulePost(){
  if(server.hasArg("plain")){
    StaticJsonDocument<4096> doc; auto err = deserializeJson(doc, server.arg("plain"));
    if(err){ server.send(400,"text/plain","bad json"); return; }
    JsonArray arr = doc["schedule"].as<JsonArray>();
    for(size_t i=0;i<MAX_SCHEDULE;i++) scheduleTbl[i]=ScheduleEntry();
    size_t n = min((size_t)arr.size(), MAX_SCHEDULE);
    for(size_t i=0;i<n;i++){
      JsonObject o = arr[i];
      ScheduleEntry e; e.enabled = o["enabled"].as<bool>(); e.start_h=o["sh"].as<uint8_t>(); e.start_m=o["sm"].as<uint8_t>(); e.end_h=o["eh"].as<uint8_t>(); e.end_m=o["em"].as<uint8_t>();
      String m=o["mode"].as<String>(); m.toUpperCase(); if(m=="STATIC") e.mode=MODE_STATIC; else if(m=="BLINK") e.mode=MODE_BLINK; else e.mode=MODE_CROSSFADE;
      auto sc=[&](JsonObject co, RGBW &c){ c.r=clamp8(co["r"].as<int>()); c.g=clamp8(co["g"].as<int>()); c.b=clamp8(co["b"].as<int>()); if(co.containsKey("w")) c.w=clamp8(co["w"].as<int>()); };
      sc(o["c1"].as<JsonObject>(), e.c1); sc(o["c2"].as<JsonObject>(), e.c2);
      e.brightness=clamp8(o["brightness"].as<int>()); e.blink_ms=o["blink_ms"].as<uint16_t>(); e.fade_ms=o["fade_ms"].as<uint16_t>();
      scheduleTbl[i]=e;
    }
    saveConfig();  server.send(200,"text/plain","ok");
  } else server.send(400,"text/plain","no body");
}

void handlePower(){ state.power = !state.power; saveConfig();  server.send(200,"text/plain","ok"); }



// ===================== ANIMATION =====================
float tri(float x){ // triangle wave 0..1 -> 0..1..0
  x = fmodf(x, 1.0f);
  return x < 0.5f ? (x*2.0f) : (2.0f - x*2.0f);
}



void applyCurrentFrame(){
  if(!state.power){ applyOutput({0,0,0,0}, 0); return; }
  unsigned long now = millis();
  switch(state.mode){
    case MODE_STATIC:
      applyOutput(state.c1, state.brightness);
      break;
    case MODE_BLINK: {
      unsigned long phase = (now / state.blink_ms) & 1; // 0/1
      applyOutput( phase? RGBW{0,0,0,0} : state.c1, state.brightness );
      } break;
    case MODE_CROSSFADE: {
      float t = (state.fade_ms==0)?0.0f : ( (now % state.fade_ms) / (float)state.fade_ms );
      float w = tri(t); // 0..1..0
      RGBW mix = lerp(state.c1, state.c2, 1.0f - w);
      applyOutput(mix, state.brightness);
      } break;
  }
}

void applyFromEntry(const ScheduleEntry &e){
  state.mode = e.mode; state.c1 = e.c1; state.c2 = e.c2; state.brightness = e.brightness; state.blink_ms = e.blink_ms; state.fade_ms = e.fade_ms; state.power = true;
}

void handleScheduler() {
  if(!state.autoschedule) return;
  bool needApply = false;

  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);

  uint16_t cy = t.tm_year + 1900;
  uint8_t  cm = t.tm_mon + 1;
  uint8_t  cd = t.tm_mday;
  uint8_t  ch = t.tm_hour;
  uint8_t  cmin = t.tm_min;

  for(size_t i=0;i<MAX_SCHEDULE;i++){
    auto &e = scheduleTbl[i];
    if(!e.enabled) continue;

    if(e.year != 0 && (
        e.year  != cy ||
        e.month != cm ||
        e.day   != cd
    )) continue;

    if(timeInRange(e.start_h, e.start_m, e.end_h, e.end_m, ch, cmin)){
      state.mode = e.mode;
      state.c1 = e.c1;
      state.c2 = e.c2;
      state.brightness = e.brightness;
      state.blink_ms = e.blink_ms;
      state.fade_ms  = e.fade_ms;
      state.power = true;
      needApply = true;
      return;
    }
  }
}
void printLocalTime() {
  time_t now = time(nullptr);
  if (now < 1000000000) { // РЇРєС‰Рѕ С‡Р°СЃ РЅРµ РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ (РјРµРЅС€Рµ 2001-09-09)
    Serial.println("Р§Р°СЃ РЅРµ РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ!");
  } else {
    struct tm tinfo;
    localtime_r(&now, &tinfo);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tinfo);
    Serial.printf("РџРѕС‚РѕС‡РЅРёР№ С‡Р°СЃ: %s\n", buf);
  }
}
void waitForTimeSync() {
  Serial.print("РћС‡С–РєСѓРІР°РЅРЅСЏ СЃРёРЅС…СЂРѕРЅС–Р·Р°С†С–С— С‡Р°СЃСѓ Р· NTP");
  int i = 0;
  while (time(nullptr) < 1000000000 && i < 30) { // Р§РµРєР°С”РјРѕ РґРѕ 15 СЃРµРєСѓРЅРґ (30 * 500РјСЃ)
    Serial.print(".");
    delay(500);
    i++;
  }
  Serial.println();
  
  time_t now = time(nullptr);
  if (now < 1000000000) {
    Serial.println("РџРѕРјРёР»РєР°: РЅРµ РІРґР°Р»РѕСЃСЏ СЃРёРЅС…СЂРѕРЅС–Р·СѓРІР°С‚Рё С‡Р°СЃ!");
  } else {
    Serial.println("РЎРёРЅС…СЂРѕРЅС–Р·Р°С†С–СЏ СѓСЃРїС–С€РЅР°!");
    printLocal("synced-time"); // Р’РёРІРµСЃС‚Рё СЃРёРЅС…СЂРѕРЅС–Р·РѕРІР°РЅРёР№ С‡Р°СЃ
  }
}
// ===================== SETUP/LOOP =====================
void setup(){
  Serial.begin(115200); delay(200);
  setupLEDC();
  loadConfig();
  connectWiFi();
  configTzTime(TZ_EUROPE_KYIV, NTP1, NTP2);
  waitForTimeSync();
  printLocalTime();
  printLocal("boot-time");


  // Web routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/state", HTTP_GET, handleState);
  server.on("/control", HTTP_POST, handleControl);
  server.on("/schedule", HTTP_POST, handleSchedulePost);
  server.on("/power", HTTP_POST, handlePower);
  server.on("/cmd", HTTP_POST, []() {
  if (!server.hasArg("plain")) {
    server.send(400, "text/plain", "No body");
    return;
  }

  StaticJsonDocument<1024> doc;
  deserializeJson(doc, server.arg("plain"));

  // СЂРѕР·Р±РёСЂР°С”РјРѕ JSON:
  if (doc.containsKey("power")) state.power = doc["power"];
  if (doc.containsKey("mode")) state.mode = doc["mode"];
  if (doc.containsKey("brightness")) state.brightness = doc["brightness"];

  if (doc.containsKey("blink_ms")) state.blink_ms = doc["blink_ms"];
  if (doc.containsKey("fade_ms")) state.fade_ms = doc["fade_ms"];

  if (doc.containsKey("autoschedule")) state.autoschedule = doc["autoschedule"];

  if (doc.containsKey("c1")) {
    state.c1.r = doc["c1"]["r"];
    state.c1.g = doc["c1"]["g"];
    state.c1.b = doc["c1"]["b"];
    state.c1.w = doc["c1"]["w"];
  }

  if (doc.containsKey("c2")) {
    state.c2.r = doc["c2"]["r"];
    state.c2.g = doc["c2"]["g"];
    state.c2.b = doc["c2"]["b"];
    state.c2.w = doc["c2"]["w"];
  }

  saveConfig();
  applyCurrentFrame();

  server.send(200, "text/plain", "OK");
});

server.on("/set", HTTP_POST, []() {
  if (server.hasArg("plain")) {
    StaticJsonDocument<512> doc;
    deserializeJson(doc, server.arg("plain"));

    if (doc.containsKey("power")) state.power = doc["power"];
    if (doc.containsKey("brightness")) state.brightness = doc["brightness"];
    if (doc.containsKey("mode")) state.mode = doc["mode"];
    if (doc.containsKey("c1")) {
      state.c1.r = doc["c1"]["r"];
      state.c1.g = doc["c1"]["g"];
      state.c1.b = doc["c1"]["b"];
    }
    if (doc.containsKey("c2")) {
      state.c2.r = doc["c2"]["r"];
      state.c2.g = doc["c2"]["g"];
      state.c2.b = doc["c2"]["b"];
    }

    saveConfig();
    applyCurrentFrame();

    server.send(200, "text/plain", "OK");
  }
});

server.begin();

}

void loop() {
  server.handleClient();   // РѕР±СЃР»СѓРіРѕРІСѓРІР°РЅРЅСЏ РІРµР±-Р·Р°РїРёС‚С–РІ
  unsigned long now = millis();

   if(state.power && (now - lastAnimMs > 20)) { 
    applyCurrentFrame();
    lastAnimMs = now;
  }

  // РїРµСЂРµРІС–СЂСЏС”РјРѕ СЂРѕР·РєР»Р°Рґ РєРѕР¶РЅС– 3 СЃРµРє
  if(now - lastScheduleCheck > 3000) {
    handleScheduler();
    lastScheduleCheck = now;
  }
}
