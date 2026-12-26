const int buzzerPin = 23; // Пін для підключення п'єзо-бузера

// Частота для звуку пі-і (в Гц)
const int beepFrequency = 1500;  // 1.5 кГц для більш високого тону
const int beepDuration = 200;    // Тривалість кожного піку (мілісекунди)
const int beepInterval = 400;    // Інтервал між піками (мілісекунди)

void setup() {
  pinMode(buzzerPin, OUTPUT);  // Встановлюємо пін для бузера як вихід
}

void loop() {
  // Генеруємо звук "пі-і пі-і пі-і"
  for (int i = 0; i < 3; i++) {
    tone(buzzerPin, beepFrequency);  // Генеруємо звук
    delay(beepDuration);             // Тривалість піку
    noTone(buzzerPin);               // Прибираємо звук
    delay(beepInterval);             // Інтервал між піками
  }

  delay(2000);  // Затримка між циклами
}
