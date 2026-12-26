#include <SPI.h>
#include <MFRC522.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <PubSubClient.h>

#define RST_PIN 22
#define SS_PIN 21

Preferences preferences;
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

const char* default_ssid = "YOUR_WIFI_SSID";
const char* default_password = "YOUR_WIFI_PASSWORD";
const char* default_mqtt_ip = "YOUR_MQTT_HOST";
const int mqtt_port = 1883;
const char* mqtt_topic = "rfid/UID";
const char* ap_password = "12345678";

WebServer server(80);
WiFiClient espClient;
PubSubClient mqtt(espClient);

String lastUID = "";
unsigned long lastScanTime = 0;
const unsigned long debounceDelay = 5000;

bool apStarted = false;
bool webStarted = false;
bool mqttStatus = false;
bool wifiConnected = false;

String currentSSID = "";
String currentIP = "";
String currentMQTT = "";

void handleMainMenu() {
  String html = "<html><head><meta charset='utf-8'></head><body><h1>ESP32: РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ</h1><ul>";
  html += "<li><a href=\"/wifi\">Wi-Fi</a></li>";
  html += "<li><a href=\"/server\">MQTT IP</a></li></ul>";
  html += "<h3>РЎС‚Р°РЅ:</h3><ul>";
  html += "<li>Wi-Fi SSID: " + currentSSID + "</li>";
  html += "<li>ESP IP: " + currentIP + "</li>";
  html += "<li>MQTT СЃРµСЂРІРµСЂ: " + currentMQTT + "</li>";
  html += "<li>MQTT СЃС‚Р°С‚СѓСЃ: " + String(mqttStatus ? "РџС–РґРєР»СЋС‡РµРЅРѕ вњ…" : "РќРµ РїС–РґРєР»СЋС‡РµРЅРѕ вќЊ") + "</li>";
  html += "</ul></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleWiFiForm() {
  String html = "<html><head><meta charset='utf-8'></head><body><h1>Wi-Fi</h1>"
                "<form action=\"/save\" method=\"POST\">SSID: <input name=\"ssid\"><br>"
                "РџР°СЂРѕР»СЊ: <input name=\"password\" type=\"password\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\"></form></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleSaveWiFi() {
  preferences.putString("ssid", server.arg("ssid"));
  preferences.putString("password", server.arg("password"));
  server.send(200, "text/html", "<html><body><h1>Wi-Fi Р·Р±РµСЂРµР¶РµРЅРѕ. РџРµСЂРµР·Р°РїСѓСЃРє...</h1></body></html>");
  delay(1000);
  ESP.restart();
}

void handleServerForm() {
  String html = "<html><head><meta charset='utf-8'></head><body><h1>MQTT СЃРµСЂРІРµСЂ</h1>"
                "<form action=\"/saveServer\" method=\"POST\">IP: <input name=\"IP_Server\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\"></form></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleSaveServer() {
  preferences.putString("IP_Server", server.arg("IP_Server"));
  server.send(200, "text/html", "<html><body><h1>IP Р·Р±РµСЂРµР¶РµРЅРѕ. РџРµСЂРµР·Р°РїСѓСЃРє...</h1></body></html>");
  delay(1000);
  ESP.restart();
}

void startWebInterface() {
  if (!webStarted) {
    server.on("/", handleMainMenu);
    server.on("/wifi", handleWiFiForm);
    server.on("/save", HTTP_POST, handleSaveWiFi);
    server.on("/server", handleServerForm);
    server.on("/saveServer", HTTP_POST, handleSaveServer);
    server.begin();
    webStarted = true;
    Serial.println("рџЊђ Р’РµР±СЃРµСЂРІРµСЂ Р·Р°РїСѓС‰РµРЅРѕ: http://" + currentIP);
  }
}

void stopWebInterface() {
  if (webStarted) {
    server.stop();
    webStarted = false;
    Serial.println("вќЊ Р’РµР±СЃРµСЂРІРµСЂ РІРёРјРєРЅРµРЅРѕ");
  }
}

void startAP() {
  if (!apStarted) {
    String chipID = String((uint32_t)ESP.getEfuseMac(), HEX);
    String apSSID = "ESP32_Config_" + chipID;
    WiFi.softAP(apSSID.c_str(), ap_password);
    apStarted = true;
    currentIP = WiFi.softAPIP().toString();
    Serial.println("рџ“¶ РўРѕС‡РєР° РґРѕСЃС‚СѓРїСѓ: " + apSSID);
    Serial.println("рџЊђ http://" + currentIP);
    startWebInterface();
  }
}

void stopAP() {
  if (apStarted) {
    WiFi.softAPdisconnect(true);
    apStarted = false;
    Serial.println("рџ“ґ AP СЂРµР¶РёРј РІРёРјРєРЅРµРЅРѕ");
  }
}

void connectToWiFi() {
  String ssid = preferences.getString("ssid", default_ssid);
  String pass = preferences.getString("password", default_password);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  currentSSID = ssid;
  Serial.println("рџ”Њ РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi: " + ssid);

  unsigned long startAttemptTime = millis();
  const unsigned long timeout = 10000;

  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < timeout) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    currentIP = WiFi.localIP().toString();
    Serial.println("\nвњ… РџС–РґРєР»СЋС‡РµРЅРѕ РґРѕ Wi-Fi: " + currentIP);
    stopAP();
    startWebInterface(); // Р·Р°РїСѓСЃРєР°С”РјРѕ РІРµР±СЃРµСЂРІРµСЂ РЅР° IP
  } else {
    wifiConnected = false;
    Serial.println("\nвќЊ Wi-Fi РЅРµ РїС–РґРєР»СЋС‡РµРЅРѕ");
    startAP();
  }
}

void reconnectMQTT() {
  if (!mqtt.connected()) {
    currentMQTT = preferences.getString("IP_Server", default_mqtt_ip);
    mqtt.setServer(currentMQTT.c_str(), mqtt_port);
    if (mqtt.connect("ESP32_RFID")) {
      mqttStatus = true;
      Serial.println("вњ… РџС–РґРєР»СЋС‡РµРЅРѕ РґРѕ MQTT: " + currentMQTT);
      stopWebInterface(); // Р’РёРјРёРєР°С”РјРѕ РІРµР±С–РЅС‚РµСЂС„РµР№СЃ РїС–СЃР»СЏ MQTT
    } else {
      mqttStatus = false;
      Serial.println("вќЊ РџРѕРјРёР»РєР° РїС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ MQTT");
    }
  }
}

void setup() {
  Serial.begin(115200);
  SPI.begin(18, 19, 23, SS_PIN);
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) key.keyByte[i] = 0xFF;

  preferences.begin("wifi-creds", false);

  connectToWiFi();

  if (wifiConnected) {
    reconnectMQTT();
  }
}

void loop() {
  if (webStarted) server.handleClient();

  if (wifiConnected && WiFi.status() == WL_CONNECTED) {
    mqtt.loop();
    if (!mqtt.connected()) reconnectMQTT();
  }

  // RFID
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  String uidString = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uidString += "0";
    uidString += String(rfid.uid.uidByte[i], HEX);
  }
  uidString.toUpperCase();

  unsigned long now = millis();
  if (uidString == lastUID && now - lastScanTime < debounceDelay) return;

  lastUID = uidString;
  lastScanTime = now;

  Serial.println("рџЋ« UID: " + uidString);
  mqtt.publish(mqtt_topic, uidString.c_str());

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(500);
}

