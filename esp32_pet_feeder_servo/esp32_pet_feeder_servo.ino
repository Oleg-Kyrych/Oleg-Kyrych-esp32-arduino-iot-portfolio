#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

#define second 1000
#define minute 60000
#define hour 3600000

Servo servo;
WebServer server(80);
int melody[] = {
  523, 587, 659, 698, 784, 880, 987, 1046, // C, D, E, F, G, A, B, C
  1046, 987, 880, 784, 698, 659, 587, 523
};
int noteDuration = 400;
// WiFi РЅР°Р»Р°С€С‚СѓРІР°РЅРЅСЏ
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// Р’РёР±С–СЂ GPIO, СЃСѓРјС–СЃРЅРёС… С–Р· ESP32
const int servoPin = 4;             // GPIO4 РґР»СЏ СЃРµСЂРІРѕ
const int ledPin = 2;               // Р’Р±СѓРґРѕРІР°РЅРёР№ LED РЅР° GPIO2
const int buzzerPin = 5;            // РџС–РЅ РґР»СЏ РїС–РґРєР»СЋС‡РµРЅРЅСЏ Р·СѓРјРјРµСЂР°

const int minMoveTime = 130;
const int minServing = 300;
int servingTime = 1400; // 1000 вЂ“ 9g, 2000 вЂ“ 18g, 3000 вЂ“27g
int servingDelta = 150;
int jerkPeriod = 700;

unsigned long lastFeeding = 0;

void setup() {
  Serial.begin(115200);
  Serial.println();

  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);
  pinMode(buzzerPin, OUTPUT);  // Р†РЅС–С†С–Р°Р»С–Р·Р°С†С–СЏ РїС–РЅСѓ РґР»СЏ Р·СѓРјРјРµСЂР°

  buzz(); // РўРµСЃС‚РѕРІРёР№ СЃРёРіРЅР°Р»

  // РџС–РґРєР»СЋС‡РµРЅРЅСЏ РґРѕ Wi-Fi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(100);
    Serial.println("Connecting to WiFi...");
  }

  Serial.println("Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  server.on("/", handleSave2); // Р”Р»СЏ РІС–РґРѕР±СЂР°Р¶РµРЅРЅСЏ С„РѕСЂРјРё
  server.on("/saveServer", HTTP_POST, handleSave2Post); // Р”Р»СЏ РѕР±СЂРѕР±РєРё С„РѕСЂРјРё
  server.begin();
}

void loop() {
  server.handleClient();

  // РђРІС‚РѕРјР°С‚РёС‡РЅР° РІРёРґР°С‡Р° РєРѕР¶РЅС– 12 РіРѕРґРёРЅ
  if (millis() - lastFeeding > 30 * second) {
    dispense(servingTime);
    playMusic();
  }

  delay(10);
  yield();
}

void dispense(int dispenseTime) {
  lastFeeding = millis();
  servo.attach(servoPin);

  while (dispenseTime > 0) {
    servo.write(0);
    delay(min(dispenseTime, jerkPeriod));
    jerk();
    dispenseTime -= jerkPeriod;
    yield(); // РЈРЅРёРєР°С”РјРѕ СЃРїСЂР°С†СЋРІР°РЅРЅСЏ WDT
  }

  stop();
}

void jerk() {
  servo.write(0);
  delay(minMoveTime);
  servo.write(200);
  delay(minMoveTime);
}
void playMusic() {
  for (int i = 0; i < sizeof(melody) / sizeof(melody[0]); i++) {
    tone(buzzerPin, melody[i], noteDuration);
    delay(noteDuration + 50); // РїР°СѓР·Р° РјС–Р¶ РЅРѕС‚Р°РјРё
  }
  noTone(buzzerPin);  // РІРёРјРєРЅСѓС‚Рё Р±СѓР·РµСЂ РїС–СЃР»СЏ РІРёРєРѕРЅР°РЅРЅСЏ
}

void stop() {
  servo.write(0);
  delay(100);
  servo.detach();
}

void buzz() {
  digitalWrite(buzzerPin, HIGH);  // Р’РєР»СЋС‡РёС‚Рё Р·СѓРјРјРµСЂ
  delay(100);                     // РџРёС‰РёС‚СЊ 100 РјСЃ
  digitalWrite(buzzerPin, LOW);   // Р’РёРјРєРЅСѓС‚Рё Р·СѓРјРјРµСЂ
  delay(100);                     // РџР°СѓР·Рё РјС–Р¶ РїРёСЃРєР°РјРё
}

void handleSave2Post() {
  if (server.hasArg("servingTime") && server.hasArg("servingDelta") && server.hasArg("jerkPeriod")) {
    // РћРЅРѕРІР»РµРЅРЅСЏ Р·РЅР°С‡РµРЅСЊ С–Р· С„РѕСЂРјРё
    servingTime = server.arg("servingTime").toInt();
    servingDelta = server.arg("servingDelta").toInt();
    jerkPeriod = server.arg("jerkPeriod").toInt();

    // РџРµСЂРµРІС–СЂРєР° РјС–РЅС–РјР°Р»СЊРЅРёС… Р·РЅР°С‡РµРЅСЊ
    servingTime = max(servingTime, minServing);
    jerkPeriod = max(jerkPeriod, minMoveTime);

    // Р’С–РґРїРѕРІС–РґСЊ РїС–СЃР»СЏ Р·Р±РµСЂРµР¶РµРЅРЅСЏ
    server.send(200, "text/html", "<h3>Parameters updated successfully!</h3><a href=\"/\">Go Back</a>");
    
    buzz();  // Р’РёРєР»РёРє Р·РІСѓРєРѕРІРѕРіРѕ СЃРёРіРЅР°Р»Сѓ РїС–СЃР»СЏ Р·Р±РµСЂРµР¶РµРЅРЅСЏ
  } else {
    server.send(400, "text/html", "<h3>Missing parameters!</h3>");
  }
}

void handleSave2() {
  // Р’С–РґРѕР±СЂР°Р¶РµРЅРЅСЏ С„РѕСЂРјРё РґР»СЏ РІРІРµРґРµРЅРЅСЏ РїР°СЂР°РјРµС‚СЂС–РІ
  String form = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
        <title>Update Parameters</title>
        <style>
            body {
                font-family: Arial, sans-serif;
                margin: 0;
                padding: 0;
                background-color: #f4f4f9;
                display: flex;
                justify-content: center;
                align-items: center;
                height: 100vh;
            }
            h2 {
                text-align: center;
                color: #333;
            }
            form {
                background-color: #fff;
                padding: 20px;
                border-radius: 8px;
                box-shadow: 0 4px 8px rgba(0, 0, 0, 0.1);
                width: 300px;
                margin-top: 20px;
            }
            label {
                font-size: 16px;
                margin-bottom: 8px;
                color: #555;
            }
            input[type="number"] {
                width: 100%;
                padding: 8px;
                margin: 8px 0;
                border-radius: 4px;
                border: 1px solid #ddd;
                font-size: 16px;
            }
            button {
                width: 100%;
                padding: 10px;
                background-color: #4CAF50;
                color: white;
                border: none;
                border-radius: 4px;
                font-size: 16px;
                cursor: pointer;
            }
            button:hover {
                background-color: #45a049;
            }
            a {
                display: block;
                text-align: center;
                margin-top: 10px;
                color: #007bff;
                text-decoration: none;
            }
            a:hover {
                text-decoration: underline;
            }
        </style>
    </head>
    <body>
        <div>
            <h2>Update Feeding Parameters</h2>
            <form method="POST" action="/saveServer">
                <label for="servingTime">Serving Time (ms):</label><br>
                <input type="number" id="servingTime" name="servingTime" value=")rawliteral" + String(servingTime) + R"rawliteral("><br><br>
                <label for="servingDelta">Serving Delta (ms):</label><br>
                <input type="number" id="servingDelta" name="servingDelta" value=")rawliteral" + String(servingDelta) + R"rawliteral("><br><br>
                <label for="jerkPeriod">Jerk Period (ms):</label><br>
                <input type="number" id="jerkPeriod" name="jerkPeriod" value=")rawliteral" + String(jerkPeriod) + R"rawliteral("><br><br>
                <button type="submit">Save</button>
            </form>
            <br>
            <a href="/">Back to Main</a>
        </div>
    </body>
    </html>
  )rawliteral";

  server.send(200, "text/html", form);
}

