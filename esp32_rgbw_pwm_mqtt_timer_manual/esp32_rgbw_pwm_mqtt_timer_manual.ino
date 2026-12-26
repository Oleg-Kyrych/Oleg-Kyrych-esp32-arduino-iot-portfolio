#include <WiFi.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "time.h"
// ==== РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ WiFi С‚Р° MQTT ====
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* mqtt_server = "YOUR_MQTT_HOST";
bool changed = false;
const char* mqtt_topic_set = "esp/pwm/set";
const char* mqtt_topic_status = "esp/pwm/status";
unsigned long lastMQTTCheck = 0;
bool timerState = false;
const unsigned long MQTT_RECONNECT_INTERVAL = 15UL * 60UL * 1000UL; // 15 С…РІ
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 3 * 3600;
const int   daylightOffset_sec = 0;
bool ledTimerEnabled = false;  // Р§Рё РїСЂР°С†СЋС” Р°РІС‚РѕРєРµСЂСѓРІР°РЅРЅСЏ Р·Р° С‡Р°СЃРѕРј
int hourOn = 20;  // Р§Р°СЃ СѓРІС–РјРєРЅРµРЅРЅСЏ LED (РіРѕРґРёРЅР°)
int minOn = 0;    // РҐРІРёР»РёРЅР° СѓРІС–РјРєРЅРµРЅРЅСЏ
int hourOff = 23; // Р§Р°СЃ РІРёРјРєРЅРµРЅРЅСЏ LED (РіРѕРґРёРЅР°)
int minOff = 0;   // РҐРІРёР»РёРЅР° РІРёРјРєРЅРµРЅРЅСЏ
WiFiClient espClient;
PubSubClient mqttClient(espClient);
WebServer server(80);


int savedR = 255, savedG = 255, savedB = 255, savedW = 0;
bool ledIsOn = false;       // Р·Р°СЂР°Р· СѓРІС–РјРєРЅРµРЅРѕ?
bool userChangedColor = false; // РєРѕСЂРёСЃС‚СѓРІР°С‡ Р·РјС–РЅСЋРІР°РІ РєРѕР»С–
// ==== PWM ====
bool shouldBeOn = false;
bool lastShouldBeOn = false;
bool manualOverride = false;
const int PWM_FREQ = 5000;
const int PWM_RES = 8;
const int RED_PIN = 18;
const int GREEN_PIN = 5;
const int BLUE_PIN = 19;
const int WHITE_PIN = 21;

int rVal = 0, gVal = 0, bVal = 0, wVal = 0;


void setupTime() {
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.print("Waiting for time");
  while (time(nullptr) < 100000) {
    Serial.print(".");
    delay(500);
  }
  Serial.println();
}

time_t getCurrentTime() {
  return time(nullptr);
}




// ==== MQTT CALLBACK ====
void mqttCallback(char* topic, byte* payload, unsigned int length) {
   String msg = "";
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  if (strcmp(topic, mqtt_topic_set) == 0) {
  StaticJsonDocument<200> doc;
  DeserializationError error = deserializeJson(doc, payload, length);
  if (error) {
    Serial.println("MQTT: JSON parse failed");
    return;
  }

  if (doc.containsKey("r")) rVal = constrain(doc["r"], 0, 255);
  if (doc.containsKey("g")) gVal = constrain(doc["g"], 0, 255);
  if (doc.containsKey("b")) bVal = constrain(doc["b"], 0, 255);
  if (doc.containsKey("w")) wVal = constrain(doc["w"], 0, 255);

  ledcWrite(RED_PIN, rVal);
  ledcWrite(GREEN_PIN, gVal);
  ledcWrite(BLUE_PIN, bVal);
  ledcWrite(WHITE_PIN, wVal);
  // РїС–СЃР»СЏ РѕРЅРѕРІР»РµРЅРЅСЏ rVal, gVal, bVal, wVal:
userChangedColor = true;

if (rVal > 0 || gVal > 0 || bVal > 0 || wVal > 0) {
  ledIsOn = true;
  savedR = rVal;
  savedG = gVal;
  savedB = bVal;
  savedW = wVal;
  ledcWrite(RED_PIN, rVal);
  ledcWrite(GREEN_PIN, gVal);
  ledcWrite(BLUE_PIN, bVal);
  ledcWrite(WHITE_PIN, wVal);
} else {
  ledIsOn = false;
  ledcWrite(RED_PIN, 0);
  ledcWrite(GREEN_PIN, 0);
  ledcWrite(BLUE_PIN, 0);
  ledcWrite(WHITE_PIN, 0);
}


  StaticJsonDocument<128> outDoc;
  outDoc["r"] = rVal;
  outDoc["g"] = gVal;
  outDoc["b"] = bVal;
  outDoc["w"] = wVal;

  char buffer[128];
  serializeJson(outDoc, buffer);
  mqttClient.publish(mqtt_topic_status, buffer, true);

  Serial.printf("[MQTT] R:%d G:%d B:%d W:%d\n", rVal, gVal, bVal, wVal);
    if(rVal==0 && gVal==0 && bVal==0 && wVal==0){
        ledIsOn = false;
    }
    else{
      ledIsOn = true;
    }
  }
   else if (strcmp(topic, "esp/pwm/timer_enable") == 0) {
    ledTimerEnabled = (msg == "true");
    Serial.printf("LED timer enabled: %d\n", ledTimerEnabled);
  }
  else if (strcmp(topic, "esp/pwm/time_on") == 0) {
    // Р¤РѕСЂРјР°С‚ payload: "HH:MM"
    int h = msg.substring(0, 2).toInt();
    int m = msg.substring(3, 5).toInt();
    if (h >= 0 && h < 24 && m >= 0 && m < 60) {
      hourOn = h;
      minOn = m;
      Serial.printf("Time ON set to %02d:%02d\n", hourOn, minOn);
    }
  }
  else if (strcmp(topic, "esp/pwm/time_off") == 0) {
    int h = msg.substring(0, 2).toInt();
    int m = msg.substring(3, 5).toInt();
    if (h >= 0 && h < 24 && m >= 0 && m < 60) {
      hourOff = h;
      minOff = m;
      Serial.printf("Time OFF set to %02d:%02d\n", hourOff, minOff);
    }
  }
}

// ==== WiFi РџС–РґРєР»СЋС‡РµРЅРЅСЏ ====
void setupWiFi() {
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected. IP: " + WiFi.localIP().toString());
 
}

// ==== MQTT РџС–РґРєР»СЋС‡РµРЅРЅСЏ ====


void reconnectMQTT() {
  if (mqttClient.connected()) return;

  Serial.print("[MQTT] Connecting...");
  if (mqttClient.connect("ESP32Client")) {
    Serial.println("connected");
    mqttClient.subscribe(mqtt_topic_set);
    mqttClient.subscribe("esp/pwm/timer_enable");
    mqttClient.subscribe("esp/pwm/time_on");
    mqttClient.subscribe("esp/pwm/time_off");
    changed = true;
  } else {
    changed = false;
    Serial.print("failed, rc=");
    Serial.print(mqttClient.state());
    Serial.println(" (Р±СѓРґРµ СЃРїСЂРѕР±Р° С‡РµСЂРµР· 15 С…РІ)");
  }
}


// ==== Web Handlers ====

void handleGetTimer() {
  StaticJsonDocument<200> doc;
  doc["enabled"] = ledTimerEnabled;
  doc["hourOn"] = hourOn;
  doc["minOn"] = minOn;
  doc["hourOff"] = hourOff;
  doc["minOff"] = minOff;
  String json;
  serializeJson(doc, json);
  server.send(200, "application/json", json);
}
void handleSetTimer() {
  if (server.hasArg("enabled") && server.hasArg("hourOn") && server.hasArg("minOn") && server.hasArg("hourOff") && server.hasArg("minOff")) {
    String enabledStr = server.arg("enabled");
    ledTimerEnabled = (enabledStr == "true" || enabledStr == "1");

    hourOn = constrain(server.arg("hourOn").toInt(), 0, 23);
    minOn = constrain(server.arg("minOn").toInt(), 0, 59);
    hourOff = constrain(server.arg("hourOff").toInt(), 0, 23);
    minOff = constrain(server.arg("minOff").toInt(), 0, 59);

    // Р’С–РґРїСЂР°РІРёС‚Рё MQTT СЃС‚Р°С‚СѓСЃ Р·РјС–РЅ, СЏРєС‰Рѕ РїС–РґРєР»СЋС‡РµРЅРёР№
    if (mqttClient.connected()) {
      String enabledStrOut = ledTimerEnabled ? "true" : "false";
      mqttClient.publish("esp/pwm/timer_enable", enabledStrOut.c_str(), true);

      char buffer[16];
      snprintf(buffer, sizeof(buffer), "%02d:%02d", hourOn, minOn);
      mqttClient.publish("esp/pwm/time_on", buffer, true);

      snprintf(buffer, sizeof(buffer), "%02d:%02d", hourOff, minOff);
      mqttClient.publish("esp/pwm/time_off", buffer, true);
    }

    server.send(200, "text/plain", "Timer updated");
  } else {
    server.send(400, "text/plain", "Missing parameters");
  }
}


void handleRoot() {
  String html = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
      <meta charset="UTF-8">
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <title>PWM Control</title>
      <link rel="stylesheet" href="/style.css">
    </head>
    <body>
      <div class="container">
        <h2>РљРµСЂСѓРІР°РЅРЅСЏ PWM (RGBW)</h2>
        <div><label>Р§РµСЂРІРѕРЅРёР№: <span id="rVal">0</span></label><input type="range" id="rSlider" min="0" max="255"></div>
        <div><label>Р—РµР»РµРЅРёР№: <span id="gVal">0</span></label><input type="range" id="gSlider" min="0" max="255"></div>
        <div><label>РЎРёРЅС–Р№: <span id="bVal">0</span></label><input type="range" id="bSlider" min="0" max="255"></div>
        <div><label>Р‘С–Р»РёР№: <span id="wVal">0</span></label><input type="range" id="wSlider" min="0" max="255"></div>
      </div>
      <div>
  <label>РўР°Р№РјРµСЂ СѓРІС–РјРєРЅРµРЅРёР№: <input type="checkbox" id="timerEnable"></label>
</div>
<div>
  <label>Р§Р°СЃ СѓРІС–РјРєРЅРµРЅРЅСЏ: <input type="time" id="timeOn" step="60"></label>
</div>
<div>
  <label>Р§Р°СЃ РІРёРјРєРЅРµРЅРЅСЏ: <input type="time" id="timeOff" step="60"></label>
</div>
<button id="saveTimer">Р—Р±РµСЂРµРіС‚Рё</button>

<script>
  async function loadTimer() {
    let res = await fetch('/get_timer');
    let data = await res.json();

    document.getElementById('timerEnable').checked = data.enabled;
    document.getElementById('timeOn').value = ("0" + data.hourOn).slice(-2) + ":" + ("0" + data.minOn).slice(-2);
    document.getElementById('timeOff').value = ("0" + data.hourOff).slice(-2) + ":" + ("0" + data.minOff).slice(-2);
  }

  document.getElementById('saveTimer').onclick = async () => {
    let enabled = document.getElementById('timerEnable').checked ? "true" : "false";
    let timeOn = document.getElementById('timeOn').value.split(':');
    let timeOff = document.getElementById('timeOff').value.split(':');

    let params = `enabled=${enabled}&hourOn=${timeOn[0]}&minOn=${timeOn[1]}&hourOff=${timeOff[0]}&minOff=${timeOff[1]}`;
    await fetch('/set_timer?' + params);
    alert("РўР°Р№РјРµСЂ Р·Р±РµСЂРµР¶РµРЅРѕ");
  };

  loadTimer();
</script>
      <script>
        const sliders = {
          r: document.getElementById("rSlider"),
          g: document.getElementById("gSlider"),
          b: document.getElementById("bSlider"),
          w: document.getElementById("wSlider")
        };
        const labels = {
          r: document.getElementById("rVal"),
          g: document.getElementById("gVal"),
          b: document.getElementById("bVal"),
          w: document.getElementById("wVal")
        };

        function updateSliders() {
          fetch('/get_pwm')
            .then(res => res.json())
            .then(data => {
              sliders.r.value = labels.r.textContent = data.r;
              sliders.g.value = labels.g.textContent = data.g;
              sliders.b.value = labels.b.textContent = data.b;
              sliders.w.value = labels.w.textContent = data.w;
            });
        }

        for (let k in sliders) {
          sliders[k].oninput = function () {
            labels[k].textContent = this.value;
            fetch(`/set_pwm?color=${k}&value=${this.value}`);
          };
        }

        updateSliders();
        setInterval(updateSliders, 2000);
      </script>
    </body>
    </html>
  )rawliteral";

  server.send(200, "text/html", html);
}

void handleStyle() {
  String css = R"rawliteral(
    * {
      box-sizing: border-box;
    }
    body {
      font-family: Arial, sans-serif;
      background: #222;
      color: white;
      margin: 0;
      padding: 0;
    }
    .container {
      max-width: 500px;
      margin: 0 auto;
      padding: 20px;
      background: #333;
      border-radius: 10px;
      box-shadow: 0 0 15px #00000088;
    }
    label {
      display: block;
      margin-bottom: 5px;
    }
    input[type=range], input[type=time], input[type=checkbox] {
      width: 100%;
      margin-bottom: 15px;
    }
    button {
      width: 100%;
      padding: 10px;
      background-color: #444;
      color: white;
      border: none;
      border-radius: 5px;
      font-size: 16px;
    }
    h2 {
      text-align: center;
    }
  )rawliteral";

  server.send(200, "text/css", css);
}


void handleSetPWM() {
   
  if (server.hasArg("color") && server.hasArg("value")) {
    String c = server.arg("color");
    int val = constrain(server.arg("value").toInt(), 0, 255);
    if (c == "r") { rVal = val; ledcWrite(RED_PIN, val); }
    else if (c == "g") { gVal = val; ledcWrite(GREEN_PIN, val); }
    else if (c == "b") { bVal = val; ledcWrite(BLUE_PIN, val); }
    else if (c == "w") { wVal = val; ledcWrite(WHITE_PIN, val); }
    manualOverride = true;
    // РїС–СЃР»СЏ РѕРЅРѕРІР»РµРЅРЅСЏ rVal, gVal, bVal, wVal:
userChangedColor = true;

if (rVal > 0 || gVal > 0 || bVal > 0 || wVal > 0) {
  ledIsOn = true;
  savedR = rVal;
  savedG = gVal;
  savedB = bVal;
  savedW = wVal;
  ledcWrite(RED_PIN, rVal);
  ledcWrite(GREEN_PIN, gVal);
  ledcWrite(BLUE_PIN, bVal);
  ledcWrite(WHITE_PIN, wVal);
} else {
  ledIsOn = false;
  ledcWrite(RED_PIN, 0);
  ledcWrite(GREEN_PIN, 0);
  ledcWrite(BLUE_PIN, 0);
  ledcWrite(WHITE_PIN, 0);
}


        if (changed && mqttClient.connected()) {
      StaticJsonDocument<128> doc;
      doc["r"] = rVal;
      doc["g"] = gVal;
      doc["b"] = bVal;
      doc["w"] = wVal;
      
      char buffer[128];
      serializeJson(doc, buffer);
      mqttClient.publish(mqtt_topic_status, buffer, true);
      }

    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Missing params");
  }
}

void handleGetPWM() {
  StaticJsonDocument<100> doc;
  doc["r"] = rVal;
  doc["g"] = gVal;
  doc["b"] = bVal;
  doc["w"] = wVal;

  String json;
  serializeJson(doc, json);
  server.send(200, "application/json", json);
}

// ==== SETUP ====
void setup() {
  Serial.begin(115200);
  setupWiFi();
  setupTime();
  mqttClient.setServer(mqtt_server, 1883);
  mqttClient.setCallback(mqttCallback);
  // PWM (РЅРѕРІРёР№ СЃРёРЅС‚Р°РєСЃРёСЃ)
  ledcAttach(RED_PIN, PWM_FREQ, PWM_RES);
  ledcAttach(GREEN_PIN, PWM_FREQ, PWM_RES);
  ledcAttach(BLUE_PIN, PWM_FREQ, PWM_RES);
  ledcAttach(WHITE_PIN, PWM_FREQ, PWM_RES);

  ledcWrite(RED_PIN, rVal);
  ledcWrite(GREEN_PIN, gVal);
  ledcWrite(BLUE_PIN, bVal);
  ledcWrite(WHITE_PIN, wVal);

  // Р’РµР±
  server.on("/", handleRoot);
  server.on("/style.css", HTTP_GET, handleStyle);
  server.on("/set_pwm", handleSetPWM);
  server.on("/get_pwm", handleGetPWM);
  server.on("/get_timer", HTTP_GET, handleGetTimer);
  server.on("/set_timer", HTTP_GET, handleSetTimer); 

  server.begin();
  Serial.println("Web server started");
}

// ==== LOOP ====
void loop() {
  server.handleClient();

unsigned long now = millis();

if (!mqttClient.connected()) {
  if (now - lastMQTTCheck > MQTT_RECONNECT_INTERVAL) {
    lastMQTTCheck = now;
    reconnectMQTT();
  }
} else {
  mqttClient.loop();  // С‚С–Р»СЊРєРё СЏРєС‰Рѕ РїС–РґРєР»СЋС‡РµРЅРёР№
}


  if (ledTimerEnabled) {
    static int lastCheckedMinute = -1;

    time_t now2 = getCurrentTime();
    struct tm* timeinfo = localtime(&now2);
    int hour = timeinfo->tm_hour;
    int minute = timeinfo->tm_min;
    if (minute != lastCheckedMinute) {
      lastCheckedMinute = minute;

      if (hour == hourOn && minute == minOn) {
        Serial.println("вЏ° РўР°Р№РјРµСЂ: РЈРІС–РјРєРЅРµРЅРЅСЏ СЃРІС–С‚Р»Р°");
        ledcWrite(RED_PIN, savedR);
        ledcWrite(GREEN_PIN, savedG);
        ledcWrite(BLUE_PIN, savedB);
        ledcWrite(WHITE_PIN, savedW);
        ledIsOn = true;
        timerState = true;
        manualOverride = false;
        userChangedColor = false;
      }
      else if (hour == hourOff && minute == minOff) {
        Serial.println("вЏ° РўР°Р№РјРµСЂ: Р’РёРјРєРЅРµРЅРЅСЏ СЃРІС–С‚Р»Р°");
        ledcWrite(RED_PIN, 0);
        ledcWrite(GREEN_PIN, 0);
        ledcWrite(BLUE_PIN, 0);
        ledcWrite(WHITE_PIN, 0);
        ledIsOn = false;
        timerState = false;
        manualOverride = false;  // <<< Р”РѕРґР°РЅРѕ вЂ” СЃРєРёРґР°С”РјРѕ СЂСѓС‡РЅРµ РєРµСЂСѓРІР°РЅРЅСЏ
      }
    }
  }
}





