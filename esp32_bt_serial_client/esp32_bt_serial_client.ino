#include "BluetoothSerial.h"

BluetoothSerial SerialBT;

void setup() {
  Serial.begin(115200);

  // Ініціалізуємо Bluetooth
  if (!SerialBT.begin("ESP32_Client")) {
    Serial.println("Не вдалося запустити Bluetooth");
    while (1);
  }
  Serial.println("Bluetooth запущено");
delay(1000);
  // Підключаємося до сервера
  uint8_t serverAddress[] = {0x14, 0xAB, 0xC5, 0x3F, 0x6D, 0x11};  // MAC-адреса сервера
  if (SerialBT.connect(serverAddress)) {
    Serial.println("Підключено до сервера");
  } else {
    Serial.println(SerialBT.connect(serverAddress));
    Serial.println("Не вдалося підключитися до сервера");
    while (1);
  }
    if (!SerialBT.connect(serverAddress)) {
    Serial.print("Не вдалося підключитися до сервера. Код помилки: ");
    Serial.println(SerialBT.connect(serverAddress));
    while (1);
}
}

void loop() {
  // Відправка повідомлення серверу
  if (Serial.available()) {
    String message = Serial.readStringUntil('\n');
    SerialBT.print(message);  // Відправка повідомлення через Bluetooth
  }

  // Отримання даних від сервера
  if (SerialBT.available()) {
    String serverMessage = SerialBT.readStringUntil('\n');
    Serial.print("Повідомлення від сервера: ");
    Serial.println(serverMessage);
  }


  delay(100);  // Невелика затримка
}
