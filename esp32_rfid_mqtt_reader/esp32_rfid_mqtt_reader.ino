#include <SPI.h>
#include <MFRC522.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <Preferences.h>
#include <PubSubClient.h>

Preferences preferences;
const char* default_ssid = "YOUR_WIFI_SSID";
const char* default_password = "YOUR_WIFI_PASSWORD";
const char* default_server_ip = "YOUR_SERVER_IP";
const uint16_t server_port = 5000;
const int mqtt_port = 1883;
const char* mqtt_topic = "rfid/UID";
const char* ap_ssid = "ESP32_Config";
const char* ap_password = "12345678";

WebServer server;
WiFiClient client;
WiFiClient espClient;
PubSubClient mqttclient(espClient);

String IP_Server;
bool server_status = false;

#define RST_PIN 22
#define SS_PIN 21

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

void reconnectMQTT() {
  while (!mqttclient.connected()) {
    Serial.print("рџ”„ РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ MQTT-Р±СЂРѕРєРµСЂР°...");
    if (mqttclient.connect("ESP32Client")) {
      Serial.println("вњ… РџС–РґРєР»СЋС‡РµРЅРѕ!");
    } else {
      Serial.print("вќЊ РџРѕРјРёР»РєР° MQTT, rc=");
      Serial.print(mqttclient.state());
      Serial.println(" | РџРѕРІС‚РѕСЂРЅР° СЃРїСЂРѕР±Р° С‡РµСЂРµР· 5 СЃРµРєСѓРЅРґ");
      delay(5000);
    }
  }
}

void startAPMode() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password, 6);
  Serial.println("РўРѕС‡РєР° РґРѕСЃС‚СѓРїСѓ Р·Р°РїСѓС‰РµРЅР°. РџС–РґРєР»СЋС‡С–С‚СЊСЃСЏ РґРѕ SSID: " + String(ap_ssid));
  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
}



void handleCerver() {
  String html = "<html><head><meta charset='UTF-8'></head>"
                "<body><h1>Р’РІРµРґС–С‚СЊ РґР°РЅС– СЃРµСЂРІРµСЂР°</h1>"
                "<form action=\"/saveServer\" method=\"POST\">"
                "IP-Р°РґСЂРµСЃР°: <input type=\"text\" name=\"IP_Server\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\">"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

void handleRoot() {
  String html = "<html><head><meta charset='UTF-8'></head>"
                "<body><h1>Р’РІРµРґС–С‚СЊ РґР°РЅС– Wi-Fi</h1>"
                "<form action=\"/save\" method=\"POST\">"
                "SSID: <input type=\"text\" name=\"ssid\"><br>"
                "РџР°СЂРѕР»СЊ: <input type=\"password\" name=\"password\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\">"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

void handleSave2() {
  if (server_status) {
    server.send(403, "text/html", "<html><head><meta charset='UTF-8'></head><body><h1>вљ пёЏ Р—Р°Р±РѕСЂРѕРЅРµРЅРѕ Р·РјС–РЅСЋРІР°С‚Рё IP. РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР° Р°РєС‚РёРІРЅРµ.</h1></body></html>");
    return;
  }

  String ip = server.arg("IP_Server");
  preferences.putString("IP_Server", ip);
  IP_Server = ip;
  Serial.println("Р—Р±РµСЂРµР¶РµРЅРѕ IP СЃРµСЂРІРµСЂР°: " + IP_Server);
  server.send(200, "text/html", "<html><head><meta charset='UTF-8'></head><body><h1>IP СЃРµСЂРІРµСЂР° Р·Р±РµСЂРµР¶РµРЅРѕ!</h1></body></html>");
}

void handleSave() {
  String ssid = server.arg("ssid");
  String password = server.arg("password");

  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  WiFi.softAPdisconnect(true);
  WiFi.begin(ssid.c_str(), password.c_str());

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(1000);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi РїС–РґРєР»СЋС‡РµРЅРѕ!");
    server.close();
    server.send(200, "text/html", "<html><head><meta charset='UTF-8'></head><body><h1>РЈСЃРїС–С€РЅРѕ РїС–РґРєР»СЋС‡РµРЅРѕ!</h1></body></html>");
  } else {
    server.send(200, "text/html", "<html><head><meta charset='UTF-8'></head><body><h1>РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ. РЎРїСЂРѕР±СѓР№С‚Рµ Р·РЅРѕРІСѓ.</h1></body></html>");
  }
}

void setup() {
  Serial.begin(115200);
  SPI.begin(18, 19, 23, SS_PIN);
  rfid.PCD_Init();
  rfid.PCD_SetAntennaGain(rfid.RxGain_max);
  rfid.PCD_AntennaOn();

  for (byte i = 0; i < 6; i++) key.keyByte[i] = 0xFF;

  preferences.begin("wifi-creds", false);
  String ssid = preferences.getString("ssid", default_ssid);
  String password = preferences.getString("password", default_password);
  IP_Server = preferences.getString("IP_Server", default_server_ip);

  WiFi.begin(ssid.c_str(), password.c_str());

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(3000);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi РїС–РґРєР»СЋС‡РµРЅРѕ!");

    mqttclient.setServer(IP_Server.c_str(), mqtt_port);

    if (client.connect(IP_Server.c_str(), server_port)) {
      Serial.println("РЎРµСЂРІРµСЂ РґРѕСЃС‚СѓРїРЅРёР№.");
      client.stop();
      server_status = true;
    } else {
      server_status = false;
    }

    if (server_status) {
      server.on("/", []() {
        server.send(200, "text/html", "<html><head><meta charset='UTF-8'></head><body><h1>РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР° Р°РєС‚РёРІРЅРµ. Р РµРґР°РіСѓРІР°РЅРЅСЏ IP РІРёРјРєРЅРµРЅРѕ.</h1></body></html>");
      });
    } else {
      server.on("/", handleCerver);
      server.on("/saveServer", HTTP_POST, handleSave2);
    }

    server.begin();
  } else {
    startAPMode();
  }
}

void loop() {
  server.handleClient();

  if (!mqttclient.connected()) {
    reconnectMQTT();
  }
  mqttclient.loop();

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  String uidString = "";
  for (uint8_t i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uidString += "0";
    uidString += String(rfid.uid.uidByte[i], HEX);
  }
  uidString.toUpperCase();

  Serial.println(" UID Р·С‡РёС‚Р°РЅРѕ: " + uidString);

  mqttclient.publish(mqtt_topic, uidString.c_str());
  Serial.println(" РћРїСѓР±Р»С–РєРѕРІР°РЅРѕ РІ MQTT: " + uidString);

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(1000);
}

