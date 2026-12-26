#include <WiFi.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <WebServer.h>

Preferences preferences;

const char* default_ssid = "YOUR_WIFI_SSID";
const char* default_password = "YOUR_WIFI_PASSWORD";
const char* default_mqtt_ip = "YOUR_MQTT_HOST";
const int mqtt_port = 1883;
const char* mqtt_topic_control = "esp/gate/control";
const char* mqtt_topic_status = "esp/gate/status";
const char* ap_password = "12345678";

WebServer server(80);
WiFiClient espClient;
PubSubClient client(espClient);

const int IN1 = 16, IN2 = 17, IN3 = 5, IN4 = 18;
const int stepSequence[8] = {B01000, B01100, B00100, B00110, B00010, B00011, B00001, B01001};
int speedMotor = 1200, stepIndex = 0, stepsRemaining = 0, currentPosition = 0;
const int fullTravel = 2048;
bool motorRunning = false;
bool apStarted = false;
bool webStarted = false;

enum State {STOPPED, OPENING, CLOSING, OPENED, CLOSED};
State currentState = STOPPED;

void handleMainMenu() {
  String html = "<html><head><meta charset='utf-8'></head><body><h1>РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ ESP32</h1>"
                "<ul><li><a href=\"/wifi\">Wi-Fi</a></li><li><a href=\"/server\">MQTT IP</a></li></ul></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleWiFiForm() {
  String html = "<html><head><meta charset='utf-8'></head><body><h1>Р’РІРµРґС–С‚СЊ РґР°РЅС– Wi-Fi</h1>"
                "<form action=\"/save\" method=\"POST\">SSID: <input name=\"ssid\"><br>"
                "РџР°СЂРѕР»СЊ: <input name=\"password\" type=\"password\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\"></form></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleSaveWiFi() {
  preferences.putString("ssid", server.arg("ssid"));
  preferences.putString("password", server.arg("password"));
  server.send(200, "text/html; charset=utf-8", "<html><body><h1>Wi-Fi Р·Р±РµСЂРµР¶РµРЅРѕ! РџРµСЂРµР·Р°РІР°РЅС‚Р°Р¶РµРЅРЅСЏ...</h1></body></html>");
  delay(1000);
  ESP.restart();
}

void handleCerver() {
  String html = "<html><head><meta charset='utf-8'></head><body><h1>Р’РІРµРґС–С‚СЊ IP MQTT СЃРµСЂРІРµСЂР°</h1>"
                "<form action=\"/saveServer\" method=\"POST\">IP СЃРµСЂРІРµСЂР°: <input name=\"IP_Server\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\"></form></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleSave2() {
  preferences.putString("IP_Server", server.arg("IP_Server"));
  server.send(200, "text/html; charset=utf-8", "<html><body><h1>IP Р·Р±РµСЂРµР¶РµРЅРѕ! РџРµСЂРµР·Р°РІР°РЅС‚Р°Р¶РµРЅРЅСЏ...</h1></body></html>");
  delay(1000);
  ESP.restart();
}

void startWebInterface() {
  if (!webStarted) {
    server.on("/", handleMainMenu);
    server.on("/wifi", handleWiFiForm);
    server.on("/save", HTTP_POST, handleSaveWiFi);
    server.on("/server", handleCerver);
    server.on("/saveServer", HTTP_POST, handleSave2);
    server.begin();
    webStarted = true;
    Serial.println("рџЊђ Р’РµР±СЃРµСЂРІРµСЂ Р·Р°РїСѓС‰РµРЅРѕ");
  }
}

void stopWebInterface() {
  if (webStarted) {
    server.close();
    webStarted = false;
    Serial.println("рџЊђ Р’РµР±СЃРµСЂРІРµСЂ РІРёРјРєРЅРµРЅРѕ");
  }
}

void startAP() {
  if (!apStarted) {
    String chipID = String((uint32_t)ESP.getEfuseMac(), HEX);
    String apSSID = "ESP32_Config_" + chipID;
    WiFi.softAP(apSSID.c_str(), ap_password);
    Serial.println("рџ“¶ Р—Р°РїСѓС‰РµРЅРѕ AP: " + apSSID);
    Serial.println("Р”РѕСЃС‚СѓРї: http://" + WiFi.softAPIP().toString());
    apStarted = true;
  }
}

void stopAP() {
  if (apStarted) {
    WiFi.softAPdisconnect(true);
    Serial.println("рџ“ґ AP РІРёРјРєРЅРµРЅРѕ");
    apStarted = false;
  }
}

void connectToWiFi() {
  String ssid = preferences.getString("ssid", default_ssid);
  String pass = preferences.getString("password", default_password);
  WiFi.begin(ssid.c_str(), pass.c_str());
  Serial.println("рџ”Њ РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi: " + ssid);
}

void stepMotor(bool forward) {
  if (stepsRemaining > 0) {
    stepIndex = (stepIndex + (forward ? 1 : 7)) % 8;
    digitalWrite(IN1, bitRead(stepSequence[stepIndex], 0));
    digitalWrite(IN2, bitRead(stepSequence[stepIndex], 1));
    digitalWrite(IN3, bitRead(stepSequence[stepIndex], 2));
    digitalWrite(IN4, bitRead(stepSequence[stepIndex], 3));
    delayMicroseconds(speedMotor);
    stepsRemaining--;
    currentPosition += (forward ? 1 : -1);

    if (stepsRemaining == 0) {
      motorRunning = false;
      currentState = (currentPosition <= 0) ? CLOSED : (currentPosition >= fullTravel) ? OPENED : STOPPED;
      const char* status = (currentState == OPENED) ? "opened" : (currentState == CLOSED) ? "closed" : "stopped";
      client.publish(mqtt_topic_status, status);
    }
  }
}

void callback(char* topic, byte* payload, unsigned int length) {
  String cmd;
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  cmd.trim();
  Serial.println("рџ“Ґ РљРѕРјР°РЅРґР°: " + cmd);

  if (motorRunning && (cmd == "open" || cmd == "close")) return;

  if (cmd == "open" && currentPosition < fullTravel) {
    stepsRemaining = fullTravel - currentPosition;
    currentState = OPENING;
    motorRunning = true;
    client.publish(mqtt_topic_status, "opening");
  } else if (cmd == "close" && currentPosition > 0) {
    stepsRemaining = currentPosition;
    currentState = CLOSING;
    motorRunning = true;
    client.publish(mqtt_topic_status, "closing");
  } else if (cmd == "stop") {
    stepsRemaining = 0;
    motorRunning = false;
    currentState = STOPPED;
    client.publish(mqtt_topic_status, "stopped");
  }
}

void reconnectMQTT() {
  if (!client.connected()) {
    String mqtt_ip = preferences.getString("IP_Server", default_mqtt_ip);
    client.setServer(mqtt_ip.c_str(), mqtt_port);
    if (client.connect("ESP32_Gate")) {
      Serial.println("вњ… MQTT РїС–РґРєР»СЋС‡РµРЅРѕ");
      client.subscribe(mqtt_topic_control);
      client.publish(mqtt_topic_status, "ready");
    } else {
      Serial.println("вќЊ MQTT РЅРµРґРѕСЃС‚СѓРїРЅРёР№");
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  preferences.begin("wifi-creds", false);
    preferences.putString("ssid", default_ssid);
  preferences.putString("password", default_password);
  WiFi.mode(WIFI_AP_STA);
  connectToWiFi();

  if (WiFi.waitForConnectResult() != WL_CONNECTED) {
    startAP();
    startWebInterface();
  }

  client.setCallback(callback);
  currentState = CLOSED;
}

void loop() {
  if (webStarted) server.handleClient();

  bool wifiConnected = WiFi.status() == WL_CONNECTED;
  bool mqttConnected = client.connected();

  if (!wifiConnected) {
    if (!apStarted) startAP();
    if (!webStarted) startWebInterface();
  } else {
    if (apStarted) stopAP();
    if (mqttConnected && webStarted) stopWebInterface();
  }

  if (wifiConnected) {
    if (!mqttConnected) reconnectMQTT();
    else client.loop();
  }

  if (motorRunning) stepMotor(currentState == OPENING);
}

