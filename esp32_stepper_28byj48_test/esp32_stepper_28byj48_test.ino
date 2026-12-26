// Оголошення пінів для крокового двигуна
const int IN1_PIN = 1;  // Підключіть IN1 до цифрового піну 8
const int IN2_PIN = 2;  // Підключіть IN2 до цифрового піну 9
const int IN3_PIN = 3; // Підключіть IN3 до цифрового піну 10
const int IN4_PIN = 4; // Підключіть IN4 до цифрового піну 11

// Функція для руху крокового двигуна
// Функція для руху крокового двигуна
void stepCV(int steps, uint16_t delayMicros) {
  for (int x = 0; x < steps; x++) {
    // Крок 1
    digitalWrite(IN1_PIN, HIGH);
    digitalWrite(IN2_PIN, LOW);
    digitalWrite(IN3_PIN, LOW);
    digitalWrite(IN4_PIN, HIGH);
    delayMicroseconds(delayMicros);

    // Крок 2
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, LOW);
    digitalWrite(IN3_PIN, LOW);
    digitalWrite(IN4_PIN, HIGH);
    delayMicroseconds(delayMicros);

    // Крок 3
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, LOW);
    digitalWrite(IN3_PIN, HIGH);
    digitalWrite(IN4_PIN, HIGH);
    delayMicroseconds(delayMicros);

    // Крок 4
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, LOW);
    digitalWrite(IN3_PIN, HIGH);
    digitalWrite(IN4_PIN, LOW);
    delayMicroseconds(delayMicros);

    // Крок 5
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, HIGH);
    digitalWrite(IN3_PIN, HIGH);
    digitalWrite(IN4_PIN, LOW);
    delayMicroseconds(delayMicros);

    // Крок 6
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, HIGH);
    digitalWrite(IN3_PIN, LOW);
    digitalWrite(IN4_PIN, LOW);
    delayMicroseconds(delayMicros);

    // Крок 7
    digitalWrite(IN1_PIN, HIGH);
    digitalWrite(IN2_PIN, HIGH);
    digitalWrite(IN3_PIN, LOW);
    digitalWrite(IN4_PIN, LOW);
    delayMicroseconds(delayMicros);

    // Крок 8
    digitalWrite(IN1_PIN, HIGH);
    digitalWrite(IN2_PIN, LOW);
    digitalWrite(IN3_PIN, LOW);
    digitalWrite(IN4_PIN, LOW);
    delayMicroseconds(delayMicros);
  }
}


void setup() {
  // Ініціалізація пінів
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(IN3_PIN, OUTPUT);
  pinMode(IN4_PIN, OUTPUT);

  Serial.begin(9600);
  Serial.println("Кроковий двигун готовий до роботи!");
}

void loop() {
  // Рух двигуна вперед
  Serial.println("Рух вперед...");
  stepCV(4000, 1000000); // 512 кроків (приблизно 1 оберт для 28BYJ-48)

  delay(1000); // Пауза

  // Рух двигуна назад
  Serial.println("Рух назад...");
  stepCV(512, 100000); // -512 кроків для зворотного напрямку

  delay(1000); // Пауза
}
