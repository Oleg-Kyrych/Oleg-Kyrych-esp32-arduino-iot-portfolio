#include <Servo.h>
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x3F, 16, 2);
Servo myservo;
const int Ish= 8;// Пін для датчика перешкод
const uint8_t pinZum=A0;
int cignal=0;
const int buttonPin1 = 3; // Пін для першої кнопки
const int buttonPin2 = 4; // Пін для другої кнопки
const int buttonPin3 = 5; // Пін для третьої кнопки
const int buttonPin4 = 6; // Пін для четверта кнопки
const int buttonPin5 = 7; // Пін для четверта кнопки
int password[2]={1,3};//пароль
int password_cin[2]={0,0};//пароль який користувач повинен вести
int potVal = 0,posVal = 0;// серво
int element_mas=1;
bool sonmodd=false;// трекер режим сну
bool newpassword=false;// трекер моду
byte v;
void setup() {
  lcd.init();
lcd.backlight(); // Включення підсвітки екрану
  pinMode(buttonPin1, INPUT_PULLUP);
 pinMode(buttonPin2, INPUT_PULLUP);
pinMode(buttonPin3, INPUT_PULLUP);
 pinMode(buttonPin4, INPUT_PULLUP);
 pinMode(buttonPin5, INPUT_PULLUP);
pinMode(Ish,INPUT);
myservo.attach(9);
myservo.write(10);
  Serial.begin(9600);
}

void loop() {
  int buttonSon = digitalRead(buttonPin5);
  if(buttonSon == LOW){
  sonmodd=!sonmodd;
      Serial.println("5");
if(sonmodd){
  lcd.setBacklight(LOW);
  lcd.noDisplay();
}else{
lcd.setBacklight(HIGH);
lcd.display();
}
  }

int buttonState1 = digitalRead(buttonPin1);
int buttonState2 = digitalRead(buttonPin2);
int buttonState3 = digitalRead(buttonPin3);
int buttonState4 = digitalRead(buttonPin4);
  if (buttonState4 == LOW) {
      Serial.println("4");
      newpassword=!newpassword;
    delay(500);
    }
      v=digitalRead(Ish);
    if(newpassword){
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("new password ");
  lcd.setCursor(1,1);
  lcd.print(password[1]);
  lcd.setCursor(0,1);
  lcd.print(password[0]);
  if(v==LOW){
      password[element_mas]=password[element_mas]+1;
      Serial.print(password[0]);
            Serial.print(" ");
       Serial.println(password[1]);
      if(password[0]==10){
        password[1]=password[1]+1;
        password[0]=0;
        
      }
      if(password[1]==10){
        password[0]=password[0]+1;
        password[1]=0;
      }
delay(300);
  }
    }else{
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("password ");
  lcd.setCursor(1,1);
  lcd.print(password_cin[1]);
  lcd.setCursor(0,1);
  lcd.print(password_cin[0]);
  if(v==LOW){
      password_cin[element_mas]=password_cin[element_mas]+1;
      Serial.print(password_cin[0]);
            Serial.print(" ");
       Serial.println(password_cin[1]);
      if(password_cin[0]==10){
        password_cin[1]=password_cin[1]+1;
        password_cin[0]=0;
        
      }
      if(password_cin[1]==10){
        password_cin[0]=password_cin[0]+1;
        password_cin[1]=0;
      }
delay(300);
  }
    }


  if (buttonState1 == 0) {
    int pas_setup=(password[0]*10)+password[1];
    int pas_clieant=(password_cin[0]*10)+password_cin[1];
    Serial.println(pas_setup);
    Serial.println(pas_clieant);
    if(pas_clieant==pas_setup){
    password_cin[0]=0;
    password_cin[1]=0;
      myservo.write(170);
      Serial.println("open");
      alarmSound();
      cignal=0;
    }else{
    password_cin[0]=0;
    password_cin[1]=0;
      myservo.write(10);
      Serial.println("close");
      cignal=cignal+1;
      Serial.println(cignal);
      if(cignal==3){
          Music();
          cignal=0;
      }
    }
    Serial.println("1");
    delay(500);
  } 
  if (buttonState2 == 0) {
   if(element_mas==0){
      element_mas=1;
   }else{
    element_mas=0;
   }
    Serial.println("2");
    delay(500);
   
  }
  
  if (buttonState3 == 0) {
    password_cin[0]=0;
    password_cin[1]=0;
    myservo.write(10);
    Serial.println("3");
    delay(500);
  }


  delay(100);
}
void Music() {
  int notes[] = {2048, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048};

  int duration = 500;
  for (int i = 0; i < sizeof(notes) / sizeof(notes[0]); i++) {
    tone(pinZum, notes[i], duration);
    delay(200);
  }
}

void alarmSound() {
  int frequencies[] = {1000, 1500, 2000}; 
  int duration = 200; 

  for (int i = 0; i < 3; i++) { 
    tone(pinZum, frequencies[i]);
    delay(duration);
    noTone(pinZum); 
    delay(50); 
  }

  delay(1000); 
}
