#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <Stepper.h>
#include <Preferences.h>
#include <PubSubClient.h>
Preferences preferences;
const int stepsPerRevolution = 4096;
const char* default_ssid = "YOUR_WIFI_SSID";  
const char* default_password = "YOUR_WIFI_PASSWORD";  
const char* default_server_ip = "YOUR_SERVER_IP";    
const uint16_t server_port = 12345;         
const char* ap_ssid = "ESP32_Config";       
const char* ap_password = "12345678"; 
const int mqtt_port = 1883;
const char* mqtt_topic = "esp32/control"; 
bool local_server = false; 
WebServer server;
WiFiClient client;
String IP_Server;
WiFiClient espClient;

// РљС–Р»СЊРєС–СЃС‚СЊ РєСЂРѕРєС–РІ РґР»СЏ РїРѕРІРЅРѕРіРѕ РѕР±РµСЂС‚Сѓ (64 РєСЂРѕРєРё * 64 СЂРµРґСѓРєС†С–СЏ = 4096)
int speedMotor = 1200;
int countNull = 0;   //Рє-РІРѕ С€Р°РіРѕРІ
int countStep = 512; //Рє-РІРѕ С€Р°РіРѕРІ РґР»СЏ РѕРґРЅРѕРіРѕ РѕР±РѕСЂРѕС‚Р° (360 РіСЂР°РґСѓСЃРѕРІ)
int myArray[8] = {B01000, B01100, B00100, B00110, B00010, B00011, B00001, B01001};
PubSubClient mqttclient(espClient);
int LED_BUILTIN = 4;
bool goal_status = false;
bool server_status= false;

void forward_rotate(){          // РїРѕРІРѕСЂРѕС‚ Р·Р° С‡Р°СЃРѕРІРѕР№
  for (int i = 7; i >=0; i--) {
    progressRotate(i);
    delayMicroseconds(speedMotor);
  }
}
void back_rotate(){              // РїРѕРІРѕСЂРѕС‚ РїСЂРѕС‚РёРІ С‡Р°СЃРѕРІРѕР№
  for (int i = 0; i < 8; i++) {
    progressRotate(i);
    delayMicroseconds(speedMotor);
  }
}
void progressRotate(int outScore) {
  digitalWrite(16, bitRead(myArray[outScore], 0));
  digitalWrite(17, bitRead(myArray[outScore], 1));
  digitalWrite(5, bitRead(myArray[outScore], 2));
  digitalWrite(18, bitRead(myArray[outScore], 3));
}
void startAPMode() {
  // Р—Р°РїСѓСЃРєР°С” С‚РѕС‡РєСѓ РґРѕСЃС‚СѓРїСѓ ESP32_Config РґР»СЏ РІРІРµРґРµРЅРЅСЏ РЅР°Р»Р°С€С‚СѓРІР°РЅСЊ Wi-Fi
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password, 6);
  Serial.println("РўРѕС‡РєР° РґРѕСЃС‚СѓРїСѓ Р·Р°РїСѓС‰РµРЅР°. РџС–РґРєР»СЋС‡С–С‚СЊСЃСЏ РґРѕ SSID: " + String(ap_ssid));

  // Р РµС”СЃС‚СЂСѓС”РјРѕ РѕР±СЂРѕР±РЅРёРєРё РґР»СЏ AP СЂРµР¶РёРјСѓ
  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
}

void connectToServer(bool goal_status) {
  // РџС–РґРєР»СЋС‡Р°С”С‚СЊСЃСЏ РґРѕ СЃРµСЂРІРµСЂР° С‚Р° РїРµСЂРµРґР°С” СЃС‚Р°РЅ РІРѕСЂС–С‚
  if (client.connect(IP_Server.c_str(), server_port)) {
    local_server = true;
    server_status= true;
    Serial.println("РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР° РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ!");
    client.println(goal_status);
    // Р’РёРєРѕСЂРёСЃС‚РѕРІСѓС”С‚СЊСЃСЏ HTTP-Р·Р°РїРёС‚ РґРѕ РІС–РґРґР°Р»РµРЅРѕРіРѕ СЃРµСЂРІРµСЂР°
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

    if (response == "РЎС‚Р°С‚СѓСЃ LED Р·РјС–РЅРµРЅРѕ!") {
      

      Serial.println("Р’С–РґРїРѕРІС–РґСЊ РІС–Рґ СЃРµСЂРІРµСЂР° РѕС‚СЂРёРјР°РЅР° СЃС‚Р°РЅ РїСЂРёСЃС‚СЂРѕСЏ РІ Р±Рґ Р·РјС–РЅРёРІСЃСЏ");
    } 
     else {
      Serial.println("Р’С–РґРїРѕРІС–РґСЊ РІС–Рґ СЃРµСЂРІРµСЂР° РЅРµ РѕС‚СЂРёРјР°РЅР° Р°Р±Рѕ РЅРµ РІС–СЂРЅР°");
    }
    client.stop();
  } else {
    local_server = false;
    Serial.println("РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ РґРѕ СЃРµСЂРІРµСЂР°");
    Serial.println("Р’РєР»СЋС‡С–С‚СЊ СЃРµСЂРІРµСЂ Р°Р±Рѕ Р·РјС–РЅС–С‚СЊ IP-РђРґСЂРµСЃ СЃРµСЂРІРµСЂР°");
    Serial.println("Р’РІРµРґС–С‚СЊ РІ Р±СЂР°СѓР·РµСЂ " + WiFi.localIP().toString() + " Р©РѕР± Р·РјС–РЅРёС‚Рё РїР°СЂР°РјРµС‚СЂРё СЃРµСЂРІРµСЂР°");
    server_status= false;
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
    server.close();
    server.send(200, "text/html", "<html><body><h1>РЈСЃРїС–С€РЅРѕ РїС–РґРєР»СЋС‡РµРЅРѕ!</h1></body></html>");
  } else {
    Serial.println("\nРќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ РґРѕ Wi-Fi!");
    server.send(200, "text/html", "<html><body><h1>РќРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ. РЎРїСЂРѕР±СѓР№С‚Рµ Р·РЅРѕРІСѓ.</h1></body></html>");
  }
}
void connectToMqtt() {
  // РџС–РґРєР»СЋС‡Р°С”С‚СЊСЃСЏ РґРѕ MQTT-Р±СЂРѕРєРµСЂР° РґР»СЏ РѕС‚СЂРёРјР°РЅРЅСЏ РєРѕРјР°РЅРґ
  while (!mqttclient.connected()) {
    Serial.print("Connecting to MQTT...");
    if (mqttclient.connect("ESP32Client")) {
      Serial.println("connected");
      mqttclient.subscribe(mqtt_topic); // РџС–РґРїРёСЃСѓС”РјРѕСЃСЊ РЅР° С‚РµРјСѓ
    } else {
      // РЇРєС‰Рѕ РїС–РґРєР»СЋС‡РµРЅРЅСЏ РЅРµ РІРґР°С”С‚СЊСЃСЏ, РїРѕРІС‚РѕСЂСЋС” СЃРїСЂРѕР±Сѓ
      Serial.print("failed, rc=");
      Serial.print(mqttclient.state());
      Serial.println("Р’РєР»СЋС‡С–С‚СЊ СЃРµСЂРІРµСЂ Р°Р±Рѕ Р·РјС–РЅС–С‚СЊ IP-РђРґСЂРµСЃ СЃРµСЂРІРµСЂР°");
      Serial.println("Р’РІРµРґС–С‚СЊ РІ Р±СЂР°СѓР·РµСЂ " + WiFi.localIP().toString() + " Р©РѕР± Р·РјС–РЅРёС‚Рё РїР°СЂР°РјРµС‚СЂРё СЃРµСЂРІРµСЂР°");
      delay(2000);
    }
  }
}
void callback(char* topic, byte* message, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  String messageTemp;
  for (int i = 0; i < length; i++) {
    messageTemp += (char)message[i];
  }
  Serial.println(messageTemp);

  if (messageTemp == "open" && !goal_status) {  // Р’С–РґРєСЂРёС‚Рё, СЏРєС‰Рѕ РІРѕСЂРѕС‚Р° Р·Р°РєСЂРёС‚С–
    digitalWrite(LED_BUILTIN, HIGH);
    for (int i = 512; i >= 0; i--) {
      forward_rotate();
      if (i % 100 == 0) {
        digitalWrite(LED_BUILTIN, HIGH);
      } else {
        digitalWrite(LED_BUILTIN, LOW);
      }
    }
    digitalWrite(LED_BUILTIN, LOW);
    goal_status = true;  // Р—РјС–РЅСЋС”РјРѕ СЃС‚Р°РЅ РІРѕСЂС–С‚
    preferences.putBool("goal_status", goal_status); // Р—Р±РµСЂС–РіР°С”РјРѕ Сѓ РїР°Рј'СЏС‚СЊ
    Serial.println("Р’РѕСЂРѕС‚Р° РІС–РґРєСЂРёС‚С–. РЎС‚Р°РЅ Р·Р±РµСЂРµР¶РµРЅРѕ.");
    connectToServer(goal_status);
  } else if (messageTemp == "close" && goal_status) {  // Р—Р°РєСЂРёС‚Рё, СЏРєС‰Рѕ РІРѕСЂРѕС‚Р° РІС–РґРєСЂРёС‚С–
    digitalWrite(LED_BUILTIN, LOW);
    for (int i = 512; i >= 0; i--) {
      back_rotate();
      if (i % 100 == 0) {
        digitalWrite(LED_BUILTIN, HIGH);
      } else {
        digitalWrite(LED_BUILTIN, LOW);
      }
    }
    digitalWrite(LED_BUILTIN, LOW);
    goal_status = false;  // Р—РјС–РЅСЋС”РјРѕ СЃС‚Р°РЅ РІРѕСЂС–С‚
    preferences.putBool("goal_status", goal_status); // Р—Р±РµСЂС–РіР°С”РјРѕ Сѓ РїР°Рј'СЏС‚СЊ
    Serial.println("Р’РѕСЂРѕС‚Р° Р·Р°РєСЂРёС‚С–. РЎС‚Р°РЅ Р·Р±РµСЂРµР¶РµРЅРѕ.");
    connectToServer(goal_status);
  } else {
    Serial.println("РљРѕРјР°РЅРґР° С–РіРЅРѕСЂСѓС”С‚СЊСЃСЏ: РЎС‚Р°РЅ РІРѕСЂС–С‚ РЅРµ Р·РјС–РЅРµРЅРѕ.");
  }
}
void setup() {
    // Р†РЅС–С†С–Р°Р»С–Р·Р°С†С–СЏ Wi-Fi С‚Р° MQTT
    // РЇРєС‰Рѕ РЅРµ РІРґР°Р»РѕСЃСЏ РїС–РґРєР»СЋС‡РёС‚РёСЃСЏ, Р·Р°РїСѓСЃРєР°С”С‚СЊСЃСЏ СЂРµР¶РёРј С‚РѕС‡РєРё РґРѕСЃС‚СѓРїСѓ
    // Р—Р°РІР°РЅС‚Р°Р¶РµРЅРЅСЏ Р·Р±РµСЂРµР¶РµРЅРёС… РЅР°Р»Р°С€С‚СѓРІР°РЅСЊ
  Serial.begin(115200);
  pinMode(16, OUTPUT);
  pinMode(17, OUTPUT);
  pinMode(5, OUTPUT);
  pinMode(18, OUTPUT);
  Serial.println("РљСЂРѕРєРѕРІРёР№ РґРІРёРіСѓРЅ РїС–РґРєР»СЋС‡РµРЅРёР№!");
  pinMode(LED_BUILTIN, OUTPUT);
  preferences.begin("wifi-creds", false);
  goal_status = preferences.getBool("goal_status", false);
  Serial.println("Р—Р°РІР°РЅС‚Р°Р¶РµРЅРѕ СЃС‚Р°РЅ РІРѕСЂС–С‚: " + String(goal_status ? "Р’С–РґРєСЂРёС‚С–" : "Р—Р°РєСЂРёС‚С–"));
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
    if (client.connect(IP_Server.c_str(), server_port)) {
      Serial.println("РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ СЃРµСЂРІРµСЂР° РІСЃС‚Р°РЅРѕРІР»РµРЅРѕ");
      client.stop();
      connectToServer(goal_status);
      client.stop();
      mqttclient.setServer(IP_Server.c_str(), mqtt_port);
      mqttclient.setCallback(callback);
      connectToMqtt();
      server_status=true;
    }else{
    server_status= false;
    server.on("/", handleCerver);
    server.on("/saveServer", HTTP_POST, handleSave2);
    server.begin();}
  } else {
    startAPMode();
  }
}

void loop() {
  server.handleClient();
  if (server_status== true){
    if (!mqttclient.connected()) {
    connectToMqtt();
  }
  mqttclient.loop();
  }
  else{
    
    static unsigned long previousMillis = 0;
    const long interval = 3000;
    unsigned long currentMillis = millis();
    if (currentMillis - previousMillis >= interval) {
      previousMillis = currentMillis;
      Serial.print(mqttclient.state());
      if (client.connect(IP_Server.c_str(), server_port)) {
        server_status=true;
        client.stop();
    }else{
    server_status= false;
      Serial.println("Р’РєР»СЋС‡С–С‚СЊ СЃРµСЂРІРµСЂ Р°Р±Рѕ Р·РјС–РЅС–С‚СЊ IP-РђРґСЂРµСЃ СЃРµСЂРІРµСЂР°");
      Serial.println("Р’РІРµРґС–С‚СЊ РІ Р±СЂР°СѓР·РµСЂ " + WiFi.localIP().toString() + " Р©РѕР± Р·РјС–РЅРёС‚Рё РїР°СЂР°РјРµС‚СЂРё СЃРµСЂРІРµСЂР°");
    }
      }  
    }
      delay(1000);
}
