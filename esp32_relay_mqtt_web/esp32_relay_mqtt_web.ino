#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>

// --- РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ Wi-Fi ---
const char* ssid = "YOUR_WIFI_SSID";          // РќР°Р·РІР° РІР°С€РѕС— Wi-Fi РјРµСЂРµР¶С–
const char* password = "YOUR_WIFI_PASSWORD";  // РџР°СЂРѕР»СЊ РІР°С€РѕС— Wi-Fi РјРµСЂРµР¶С–

// --- РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ MQTT ---
const char* mqtt_server = "YOUR_MQTT_HOST"; // IP-Р°РґСЂРµСЃР° MQTT Р±СЂРѕРєРµСЂР°
const char* mqtt_topic = "relay/control"; // РўРµРјР° РґР»СЏ MQTT
const int mqtt_port = 1883;               // РџРѕСЂС‚ MQTT

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// --- РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ СЂРµР»Рµ ---
const int relayPin = 4; // GPIO РґР»СЏ СЂРµР»Рµ
bool relayState = false; // РџРѕС‡Р°С‚РєРѕРІРёР№ СЃС‚Р°РЅ СЂРµР»Рµ

// --- РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ РІРµР±-СЃРµСЂРІРµСЂР° ---
WebServer server(80);

// Р¤СѓРЅРєС†С–СЏ РґР»СЏ Р·РјС–РЅРё СЃС‚Р°РЅСѓ СЂРµР»Рµ
void toggleRelay() {
  relayState = !relayState;
  digitalWrite(relayPin, relayState ? HIGH : LOW);
}

// Р’С–РґРїСЂР°РІРєР° HTML СЃС‚РѕСЂС–РЅРєРё РґР»СЏ РІРµР±-СѓРїСЂР°РІР»С–РЅРЅСЏ
void handleRoot() {
  String html = "<!DOCTYPE html>"
                "<html>"
                "<head>"
                "<meta charset=\"UTF-8\">"
                "<title>РљРµСЂСѓРІР°РЅРЅСЏ СЂРµР»Рµ</title>"
                "<style>"
                "body { font-family: Arial, sans-serif; text-align: center; background-color: #f4f4f9; color: #333; }"
                "h1 { color: #555; }"
                ".button { display: inline-block; margin: 20px; padding: 15px 30px; font-size: 18px; color: #fff; background-color: #007BFF; border: none; border-radius: 5px; cursor: pointer; text-decoration: none; }"
                ".button:hover { background-color: #0056b3; }"
                ".status { font-size: 20px; margin: 20px 0; }"
                "</style>"
                "</head>"
                "<body>"
                "<h1>РљРµСЂСѓРІР°РЅРЅСЏ СЂРµР»Рµ</h1>"
                "<p class=\"status\">РЎС‚Р°РЅ СЂРµР»Рµ: <strong>" + String(relayState ? "РЈРІС–РјРєРЅРµРЅРѕ" : "Р’РёРјРєРЅРµРЅРѕ") + "</strong></p>"
                "<a href=\"/toggle\" class=\"button\">РџРµСЂРµРјРєРЅСѓС‚Рё СЂРµР»Рµ</a>"
                "</body>"
                "</html>";

  // Р’РєР°Р·С–РІРєР° РєРѕРґСѓРІР°РЅРЅСЏ РІ Р·Р°РіРѕР»РѕРІРєСѓ РІС–РґРїРѕРІС–РґС–
  server.send(200, "text/html; charset=UTF-8", html);
}

// РћР±СЂРѕР±РєР° Р·Р°РїРёС‚Сѓ РґР»СЏ РїРµСЂРµРјРёРєР°РЅРЅСЏ СЂРµР»Рµ С‡РµСЂРµР· РІРµР±
void handleToggle() {
  toggleRelay();
  handleRoot();
}

// Р¤СѓРЅРєС†С–СЏ РґР»СЏ РїС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi
void connectToWiFi() {
  Serial.print("РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("РџС–РґРєР»СЋС‡РµРЅРѕ!");
  Serial.print("IP-Р°РґСЂРµСЃР°: ");
  Serial.println(WiFi.localIP());
}

// Р¤СѓРЅРєС†С–СЏ РґР»СЏ РїС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ MQTT Р±СЂРѕРєРµСЂР°
void connectToMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ MQTT...");
    if (mqttClient.connect("ESP32Client")) {
      Serial.println("РџС–РґРєР»СЋС‡РµРЅРѕ!");
      mqttClient.subscribe(mqtt_topic); // РџС–РґРїРёСЃРєР° РЅР° С‚РµРјСѓ
    } else {
      Serial.print("РџРѕРјРёР»РєР°. РљРѕРґ: ");
      Serial.println(mqttClient.state());
      delay(2000);
    }
  }
}

// РћР±СЂРѕР±РєР° РїРѕРІС–РґРѕРјР»РµРЅСЊ MQTT
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  Serial.print("РћС‚СЂРёРјР°РЅРѕ РїРѕРІС–РґРѕРјР»РµРЅРЅСЏ: ");
  Serial.println(message);

  if (message == "ON") {
    relayState = true;
  } else if (message == "OFF") {
    relayState = false;
  }
  digitalWrite(relayPin, relayState ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);

  // Р†РЅС–С†С–Р°Р»С–Р·Р°С†С–СЏ СЂРµР»Рµ
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, LOW);

  // РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi
  connectToWiFi();

  // РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ MQTT
  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setCallback(mqttCallback);

  // РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ РІРµР±-СЃРµСЂРІРµСЂР°
  server.on("/", handleRoot);
  server.on("/toggle", handleToggle);
  server.begin();
  Serial.println("Р’РµР±-СЃРµСЂРІРµСЂ Р·Р°РїСѓС‰РµРЅРѕ");
}

void loop() {
  // РћР±СЂРѕР±РєР° РІРµР±-СЃРµСЂРІРµСЂР°
  server.handleClient();

  // РћР±СЂРѕР±РєР° MQTT
  if (!mqttClient.connected()) {
    connectToMQTT();
  }
  mqttClient.loop();
}

