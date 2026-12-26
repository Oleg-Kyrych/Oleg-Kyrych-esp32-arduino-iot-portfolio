int speedMotor = 1200;
int countNull = 0;   //к-во шагов
int countStep = 512; //к-во шагов для одного оборота (360 градусов)
int myArray[8] = {B01000, B01100, B00100, B00110, B00010, B00011, B00001, B01001};
int val=0;
int val1=0;
void setup() {
  pinMode(16, OUTPUT);
  pinMode(17, OUTPUT);
  pinMode(5, OUTPUT);
  pinMode(18, OUTPUT);
  Serial.begin(9600); 

}
void loop(){

for (int i = 512; i >=0; i--) {
forward_rotate();
}
Serial.println("512 операцій пройдено");
delay(2000);
  //  if (countNull < countStep){ forward_rotate(); }
  //    else if (countNull ==countStep*2){ countNull = 0; }
  //     else { back_rotate(); }
  //  countNull++;
   
}
void forward_rotate(){          // поворот за часовой
  for (int i = 7; i >=0; i--) {
    progressRotate(i);
    delayMicroseconds(speedMotor);
  }
}
void back_rotate(){              // поворот против часовой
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