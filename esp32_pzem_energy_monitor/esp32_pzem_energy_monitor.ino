#include <PZEM004Tv30.h> 
#include <WiFi.h>        
#include <WebServer.h>   


#define RX_PIN 16 
#define TX_PIN 17 
#define RELAY_PIN 4 
HardwareSerial PZEMSerial(2);
PZEM004Tv30 pzem(PZEMSerial,16, 17);

const char* ssid = "YOUR_WIFI_SSID"; 
const char* password = "YOUR_WIFI_PASSWORD"; 
const char* ap_ssid = "ESP32_Config";       
const char* ap_password = "12345678";      

WebServer server(80);

float totalEnergy = 0; 
unsigned long lastUpdateTime = 0; 
const unsigned long interval = 1000; 
const float ENERGY_THRESHOLD = 100; 


void handleRoot() {
  server.send(200, "text/plain", "РЎРµСЂРІРµСЂ РїСЂР°С†СЋС”!");
}


void handleTotalEnergy() {
  String response = "{\"totalEnergy\": " + String(totalEnergy, 2) + "}";
  server.send(200, "application/json", response); 
}


void handleResetEnergy() {
  totalEnergy = 0;
  server.send(200, "text/plain", "Р•РЅРµСЂРіС–СЏ СЃРєРёРЅСѓС‚Р° РґРѕ 0.");
}


void handleSave() {
  String newSSID = server.arg("ssid");
  String newPassword = server.arg("password");
  server.send(200, "text/plain", "Р”Р°РЅС– Wi-Fi Р·Р±РµСЂРµР¶РµРЅС–: SSID = " + newSSID);
}


void startAPMode() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password, 6);

  Serial.println("РўРѕС‡РєР° РґРѕСЃС‚СѓРїСѓ Р·Р°РїСѓС‰РµРЅР°. SSID: " + String(ap_ssid));


  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
}

void setup() {
  Serial.begin(115200);
  PZEMSerial.begin(9600, SERIAL_8N1, 16, 17);
  Serial.println("Р†РЅС–С†С–Р°Р»С–Р·Р°С†С–СЏ PZEM-004T v3.0");
  

  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(3000);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi РїС–РґРєР»СЋС‡РµРЅРѕ!");
    Serial.print("IP Р°РґСЂРµСЃР°: ");
    Serial.println(WiFi.localIP());


    server.on("/", HTTP_GET, handleRoot);
    server.on("/totalEnergy", HTTP_GET, handleTotalEnergy);
    server.on("/reset", HTTP_GET, handleResetEnergy);

    server.begin();
    Serial.println("Р’РµР±-СЃРµСЂРІРµСЂ Р·Р°РїСѓС‰РµРЅРѕ!");
  } else {
    startAPMode(); 
  }

  pinMode(RELAY_PIN, OUTPUT); 
  digitalWrite(RELAY_PIN, LOW);
}

void loop() {
  unsigned long currentTime = millis();


  if (currentTime - lastUpdateTime >= interval) {
    lastUpdateTime = currentTime;

 
    float power = pzem.power();

    if (isnan(power)) {
      Serial.println("РќРµ РІРґР°Р»РѕСЃСЏ РѕС‚СЂРёРјР°С‚Рё РґР°РЅС– Р· PZEM-004T!");
    } else {
      totalEnergy += power * (interval / 3600000.0); 

      Serial.print("РџРѕС‚СѓР¶РЅС–СЃС‚СЊ: ");
      Serial.print(power);
      Serial.println(" W");

      Serial.print("РЎРїРѕР¶РёС‚Р° РµРЅРµСЂРіС–СЏ: ");
      Serial.print(totalEnergy);
      Serial.println(" Р’С‚В·РіРѕРґ");


      if (totalEnergy >= ENERGY_THRESHOLD) {
        digitalWrite(RELAY_PIN, HIGH);
      } else {
        digitalWrite(RELAY_PIN, LOW);
      }
    }
  }

  server.handleClient(); 
}

