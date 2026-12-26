#include "BluetoothSerial.h"

BluetoothSerial ESP_BT;  // Ініціалізуємо об'єкт для роботи з Bluetooth

// Задаємо MAC-адресу сервера, до якого хочемо підключитися
const char* serverAddress = "14:ab:c5:3f:6d:11";

void setup() {
  Serial.begin(115200);
  
  // Запускаємо Bluetooth у режимі клієнта
  if (!ESP_BT.begin("ESP32_Client")) {
    Serial.println("Не вдалося ініціалізувати Bluetooth!");
    return;
  }

  Serial.print("Підключення до сервера з адресою: ");
  Serial.println(serverAddress);
  
  // Підключаємося до сервера
  if (ESP_BT.connect(serverAddress)) {
    Serial.println("Підключення успішне!");
  } else {
    Serial.println("Не вдалося підключитися до сервера!");
  }
}

void loop() {
  // Якщо ESP32 підключено до сервера, можна надсилати та отримувати дані
  if (ESP_BT.connected()) {
    ESP_BT.println("Привіт, сервер!");  // Надсилаємо повідомлення на сервер
    delay(2000);  // Затримка для зручності

    // Перевіряємо, чи є нові дані
    if (ESP_BT.available()) {
      String data = ESP_BT.readString();
      Serial.print("Отримано від сервера: ");
      Serial.println(data);
    }
  } else {
    Serial.println("Втрачено з'єднання. Спроба перепідключення...");
    ESP_BT.connect(serverAddress);  // Спробуємо перепідключитися
    delay(5000);  // Затримка перед повторною спробою
  }
}
