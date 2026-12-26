#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <Preferences.h>

Preferences preferences;

const char* default_ssid = "YOUR_WIFI_SSID";  
const char* default_password = "YOUR_WIFI_PASSWORD";  
const char* server_ip = "YOUR_SERVER_IP";    
const uint16_t server_port = 12345;         
const char* ap_ssid = "ESP32_Config";       
const char* ap_password = "12345678";      
WebServer server;
WiFiClient client;
int LED_BUILTIN = 2;
void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  preferences.begin("wifi-creds", false);

  // Р§РёС‚Р°С”РјРѕ Р·Р±РµСЂРµР¶РµРЅС– РґР°РЅС– Wi-Fi
  String ssid = preferences.getString("ssid", default_ssid);
  String password = preferences.getString("password", default_password);

  // РџС–РґРєР»СЋС‡Р°С”РјРѕСЃСЏ РґРѕ Р·Р±РµСЂРµР¶РµРЅРѕС— Wi-Fi РјРµСЂРµР¶С–
  WiFi.begin(ssid.c_str(), password.c_str());

  // РћС‡С–РєСѓС”РјРѕ Р·'С”РґРЅР°РЅРЅСЏ Р· Wi-Fi РјРµСЂРµР¶РµСЋ
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(1000);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nРџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ!");
  } else {
    // РЇРєС‰Рѕ РЅРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ, Р·Р°РїСѓСЃРєР°С”РјРѕ С‚РѕС‡РєСѓ РґРѕСЃС‚СѓРїСѓ
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ap_ssid, ap_password, 6);
    Serial.println("РўРѕС‡РєР° РґРѕСЃС‚СѓРїСѓ Р·Р°РїСѓС‰РµРЅР°. РџС–РґРєР»СЋС‡С–С‚СЊСЃСЏ РґРѕ SSID: " + String(ap_ssid));

    // РќР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ РІРµР±-СЃРµСЂРІРµСЂР°
    server.on("/", handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.begin();

    // Р§РµРєР°С”РјРѕ РїС–РґРєР»СЋС‡РµРЅРЅСЏ Р°Р±Рѕ РІРІРµРґРµРЅРЅСЏ РЅРѕРІРёС… РґР°РЅРёС…
    while (WiFi.status() != WL_CONNECTED) {
      server.handleClient();
      delay(1000);
    }
  }
  digitalWrite(LED_BUILTIN, LOW);
}

unsigned long previousMillis = 0;  // Р·РјС–РЅРЅР° РґР»СЏ Р·Р±РµСЂРµР¶РµРЅРЅСЏ С‡Р°СЃСѓ РѕСЃС‚Р°РЅРЅСЊРѕРіРѕ РІРёРєР»РёРєСѓ
const long interval = 30000;       // С–РЅС‚РµСЂРІР°Р» С‡Р°СЃСѓ РјС–Р¶ РІРёРєР»РёРєР°РјРё (30 СЃРµРєСѓРЅРґ)

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    unsigned long currentMillis = millis();
    
    // РџРµСЂРµРІС–СЂСЏС”РјРѕ, С‡Рё РїСЂРѕР№С€РѕРІ РґРѕСЃС‚Р°С‚РЅС–Р№ С–РЅС‚РµСЂРІР°Р» С‡Р°СЃСѓ
    if (currentMillis - previousMillis >= interval) {
      previousMillis = currentMillis;  // РћРЅРѕРІР»СЋС”РјРѕ Р·РјС–РЅРЅСѓ С‡Р°СЃСѓ
      connectToServer();               // Р’РёРєР»РёРєР°С”РјРѕ С„СѓРЅРєС†С–СЋ РґР»СЏ РїС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР°
    }
  } else {
    digitalWrite(LED_BUILTIN, LOW);  // РЎРІС–С‚Р»РѕРґС–РѕРґ РІРёРјРєРЅРµРЅРёР№, СЏРєС‰Рѕ РЅРµРјР°С” РїС–РґРєР»СЋС‡РµРЅРЅСЏ
  }
}


void connectToServer() {
  if (client.connect(server_ip, server_port)) {
    Serial.println("РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР° РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ!");
    client.println("Р СѓС…");
    
    unsigned long startTime = millis();  // Р—Р°РїРёСЃСѓС”РјРѕ С‡Р°СЃ РІС–РґРїСЂР°РІРєРё Р·Р°РїРёС‚Сѓ
    String response = "";

    while ((millis() - startTime) < 30000) {  // Р§РµРєР°С”РјРѕ РјР°РєСЃРёРјСѓРј 3 СЃРµРєСѓРЅРґРё
        if (client.available()) {
            response = client.readStringUntil('\n');
            Serial.println("Р’С–РґРїРѕРІС–РґСЊ СЃРµСЂРІРµСЂР°: " + response);
            break;
        }
        delay(10);  // РќРµРІРµР»РёРєР° Р·Р°С‚СЂРёРјРєР° РґР»СЏ Р·Р°РїРѕР±С–РіР°РЅРЅСЏ Р·Р°Р№РІРѕРіРѕ РЅР°РІР°РЅС‚Р°Р¶РµРЅРЅСЏ РЅР° РїСЂРѕС†РµСЃРѕСЂ
    }

    if (response == "РЅРѕРјРµСЂ РЅРµ Р·РЅР°Р№РґРµРЅРѕ") {
        digitalWrite(LED_BUILTIN, LOW);
    } else if (response.length() > 0) {
        digitalWrite(LED_BUILTIN, HIGH);
    } else {
        Serial.println("Р’С–РґРїРѕРІС–РґСЊ РІС–Рґ СЃРµСЂРІРµСЂР° РЅРµ РѕС‚СЂРёРјР°РЅР°");
    }

    client.stop();
} else {
    Serial.println("РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ РґРѕ СЃРµСЂРІРµСЂР°");
}
  delay(5000);
}

void handleRoot() {
  String html = "<html><body><h1>Р’РІРµРґС–С‚СЊ РґР°РЅС– Wi-Fi</h1>"
                "<form action=\"/save\" method=\"POST\">"
                "SSID: <input type=\"text\" name=\"ssid\"><br>"
                "РџР°СЂРѕР»СЊ: <input type=\"password\" name=\"password\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\">"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

void handleSave() {
  String ssid = server.arg("ssid");
  String password = server.arg("password");

  Serial.println("РћС‚СЂРёРјР°РЅРѕ РґР°РЅС– Wi-Fi:");
  Serial.println("SSID: " + ssid);
  Serial.println("РџР°СЂРѕР»СЊ: " + password);

  // Р—Р±РµСЂС–РіР°С”РјРѕ РЅРѕРІС– РґР°РЅС– Wi-Fi
  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  // Р’РёРјРёРєР°С”РјРѕ С‚РѕС‡РєСѓ РґРѕСЃС‚СѓРїСѓ С‚Р° РїС–РґРєР»СЋС‡Р°С”РјРѕСЃСЏ РґРѕ РЅРѕРІРѕС— РјРµСЂРµР¶С–
  WiFi.softAPdisconnect(true);
  WiFi.begin(ssid.c_str(), password.c_str());

  // Р§РµРєР°С”РјРѕ РїС–РґРєР»СЋС‡РµРЅРЅСЏ
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(1000);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nРџС–РґРєР»СЋС‡РµРЅРѕ РґРѕ Wi-Fi!");
    server.send(200, "text/html", "<html><body><h1>РЈСЃРїС–С€РЅРѕ РїС–РґРєР»СЋС‡РµРЅРѕ!</h1></body></html>");
  } else {
    Serial.println("\nРќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ РґРѕ Wi-Fi!");
    server.send(200, "text/html", "<html><body><h1>РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ. РЎРїСЂРѕР±СѓР№С‚Рµ Р·РЅРѕРІСѓ.</h1></body></html>");
  }
}

