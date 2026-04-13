#include <SoftwareSerial.h>
#include "DFRobotDFPlayerMini.h"
#include <DHT.h>

#define DOOR_PIN 8
#define BUZZER_PIN 9
#define DHT_PIN 4
#define DF_RX 10
#define DF_TX 11
#define DHTTYPE DHT22

DHT dht(DHT_PIN, DHTTYPE);
SoftwareSerial mySerial(DF_RX, DF_TX);
DFRobotDFPlayerMini player;

// الحالات
enum State {IDLE, WEATHER_PLAYING, WAIT_WELCOME, WELCOME_PLAYING, WARNING_LOOP};
State state = IDLE;

bool doorOpen = false, lastDoor = false;
bool sequenceActive = false;
bool welcomePending = false;
bool doorWasClosed = false; // الباب أغلق قبل الترحيب

unsigned long timerStart = 0;
const unsigned long WELCOME_DELAY = 5000;  // 5 ثواني قبل الترحيب
const unsigned long WARNING_DELAY = 7000;  // 7 ثواني قبل التحذير وتكراره

void playFile(int n){
  player.play(n);
}

void buzzShort(){
  digitalWrite(BUZZER_PIN, HIGH);
  delay(50);
  digitalWrite(BUZZER_PIN, LOW);
}

void setup(){
  Serial.begin(9600);
  pinMode(DOOR_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  dht.begin();
  mySerial.begin(9600);
  if(!player.begin(mySerial)) while(true);
  player.volume(25);
}

void loop(){

  doorOpen = (digitalRead(DOOR_PIN)==HIGH);

  // ===== فتح الباب =====
  if(doorOpen && !lastDoor){
    buzzShort();  // صفارة عند فتح الباب
    float t = dht.readTemperature();
    if(!isnan(t)){
      playFile(t>25?1:2);  // الجو حار أو بارد
      state = WEATHER_PLAYING;
      sequenceActive = true;
      welcomePending = true;
      timerStart = millis();
      doorWasClosed = false; // إعادة ضبط
    }
  }

  // ===== إغلاق الباب =====
  if(!doorOpen && lastDoor){
    buzzShort();  // صفارة عند إغلاق الباب
    if(state == WARNING_LOOP){
      player.stop();
    }
    if(welcomePending){
      doorWasClosed = true;
      state = WAIT_WELCOME;
    }
  }

  lastDoor = doorOpen;

  // ===== متابعة انتهاء الملفات =====
  if(player.available()){
    uint8_t type = player.readType();
    int file = player.read();
    if(type == DFPlayerPlayFinished){
      if(state == WEATHER_PLAYING && (file==1 || file==2)){
        timerStart = millis();
        state = WAIT_WELCOME;
      }
      else if(state == WARNING_LOOP && file==4){
        if(doorOpen){
          playFile(4); // تكرار التحذير فقط إذا الباب مفتوح
        }
      }
    }
  }

  // ===== انتظار 5 ثواني للترحيب =====
  if(welcomePending){
    if(millis() - timerStart >= WELCOME_DELAY){
      playFile(3); // الترحيب
      state = WELCOME_PLAYING;
      welcomePending = false;
      timerStart = millis();
    }
  }

  // ===== بعد الترحيب =====
  if(state == WELCOME_PLAYING){
    // إذا الباب مفتوح، نبدأ التحذير
    if(doorOpen && (millis() - timerStart >= WARNING_DELAY)){
      playFile(4);
      state = WARNING_LOOP;
      timerStart = millis();
    }
  }

  // ===== تكرار التحذير إذا الباب مازال مفتوح =====
  if(state == WARNING_LOOP && doorOpen){
    if(millis() - timerStart >= WARNING_DELAY){
      playFile(4);
      timerStart = millis();
    }
  }

  // ===== إعادة السماح بعد إغلاق الباب والتحذير انتهى =====
  if(!doorOpen && state != WELCOME_PLAYING && state != WEATHER_PLAYING){
    state = IDLE;
    sequenceActive = false;
  }
}
