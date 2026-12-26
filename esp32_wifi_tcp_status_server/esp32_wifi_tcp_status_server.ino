#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <Preferences.h>

Preferences preferences;

const char* default_ssid = "YOUR_WIFI_SSID";  
const char* default_password = "YOUR_WIFI_PASSWORD";  
const char* default_server_ip = "YOUR_SERVER_IP";    
const uint16_t server_port = 12345;         
const char* ap_ssid = "ESP32_Config";       
const char* ap_password = "12345678";    
bool local_server = false; 
WebServer server;
WiFiClient client;
String IP_Server;
int LED_BUILTIN = 2;

void startAPMode() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password, 6);
  Serial.println("РўРѕС‡РєР° РґРѕСЃС‚СѓРїСѓ Р·Р°РїСѓС‰РµРЅР°. РџС–РґРєР»СЋС‡С–С‚СЊСЃСЏ РґРѕ SSID: " + String(ap_ssid));

  // Р РµС”СЃС‚СЂСѓС”РјРѕ РѕР±СЂРѕР±РЅРёРєРё РґР»СЏ AP СЂРµР¶РёРјСѓ
  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
}

void connectToServer() {
  if (client.connect(IP_Server.c_str(), server_port)) {
    local_server = true;
    Serial.println("РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР° РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ!");
    client.println("Р СѓС…");

    unsigned long startTime = millis();
    String response = "";

    while ((millis() - startTime) < 30000) {
      if (client.available()) {
        response = client.readStringUntil('\n');
        Serial.println("Р’С–РґРїРѕРІС–РґСЊ СЃРµСЂРІРµСЂР°: " + response);
        break;
      }
      delay(10);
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
    local_server = false;
    Serial.println("РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ РґРѕ СЃРµСЂРІРµСЂР°");
    Serial.println("Р’РєР»СЋС‡С–С‚СЊ СЃРµСЂРІРµСЂ Р°Р±Рѕ Р·РјС–РЅС–С‚СЊ IP-РђРґСЂРµСЃ СЃРµСЂРІРµСЂР°");
    Serial.println("Р’РІРµРґС–С‚СЊ РІ Р±СЂР°СѓР·РµСЂ " + WiFi.localIP().toString() + " Р©РѕР± Р·РјС–РЅРёС‚Рё РїР°СЂР°РјРµС‚СЂРё СЃРµСЂРІРµСЂР°");
  }
}

void handleCerver() {
  String html = "<html><body><h1>Р’РІРµРґС–С‚СЊ РґР°РЅС– Serwera</h1>"
                "<form action=\"/saveServer\" method=\"POST\">"
                "IP-adre: <input type=\"text\" name=\"IP_Server\"><br>"
                "<input type=\"submit\" value=\"Р—Р±РµСЂРµРіС‚Рё\">"
                "</form></body></html>";
  server.send(200, "text/html", html);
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

void handleSave2() {
  String IP_Server = server.arg("IP_Server");
  preferences.putString("IP_Server", IP_Server);
  Serial.println("РћС‚СЂРёРјР°РЅРѕ РґР°РЅС– Servera:");
  Serial.println("IP Server: " + IP_Server);
  server.send(200, "text/html", "<html><body><h1>IP СЃРµСЂРІРµСЂР° Р·Р±РµСЂРµР¶РµРЅРѕ!</h1></body></html>");
}

void handleSave() {
  String ssid = server.arg("ssid");
  String password = server.arg("password");

  Serial.println("РћС‚СЂРёРјР°РЅРѕ РґР°РЅС– Wi-Fi:");
  Serial.println("SSID: " + ssid);
  Serial.println("РџР°СЂРѕР»СЊ: " + password);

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
    Serial.println("\nРџС–РґРєР»СЋС‡РµРЅРѕ РґРѕ Wi-Fi!");
    server.send(200, "text/html", "<html><body><h1>РЈСЃРїС–С€РЅРѕ РїС–РґРєР»СЋС‡РµРЅРѕ!</h1></body></html>");
  } else {
    Serial.println("\nРќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ РґРѕ Wi-Fi!");
    server.send(200, "text/html", "<html><body><h1>РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ. РЎРїСЂРѕР±СѓР№С‚Рµ Р·РЅРѕРІСѓ.</h1></body></html>");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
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
    Serial.println("\nРџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ!");
    server.on("/", handleCerver);
    server.on("/saveServer", HTTP_POST, handleSave2);
    server.begin();
  } else {
    startAPMode();
  }
}

void loop() {
  server.handleClient();
  if (WiFi.status() == WL_CONNECTED) {
    static unsigned long previousMillis = 0;
    const long interval = 30000;
    unsigned long currentMillis = millis();

    if (currentMillis - previousMillis >= interval) {
      previousMillis = currentMillis;
      connectToServer();  
    }
  }
}

