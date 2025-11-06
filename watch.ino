#include <Wire.h>

#define Accel_I2C 0x53
#define POWER_CTL 0x2D
#define DATA_FORMAT 0x31
#define X_axis 0x32
#define Y_axis 0x34
#define Z_axis 0x36

#define Range_2g 0
#define Range_4g 1
#define Range_8g 2
#define Range_16g 3

#include "MAX30105.h"

#include "heartRate.h"

MAX30105 particleSensor;

const byte RATE_SIZE = 4; //Increase this for more averaging. 4 is good.
byte rates[RATE_SIZE]; //Array of heart rates
byte rateSpot = 0;
long lastBeat = 0; //Time at which the last beat occurred

float beatsPerMinute;
int beatAvg;


void setup() {
  Serial.begin(115200);

  //i2c
  Wire.begin();
  Init_ADXL345(Range_2g);

  // Initialize sensor
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) //Use default I2C port, 400kHz speed
  {
    Serial.println("MAX30105 was not found. Please check wiring/power. ");
    while (1);
  }
  Serial.println("Place your index finger on the sensor with steady pressure.");

  particleSensor.setup(); //Configure sensor with default settings
  particleSensor.setPulseAmplitudeRed(0x0A); //Turn Red LED to low to indicate sensor is running
  particleSensor.setPulseAmplitudeGreen(0); //Turn off Green LED
}

double prev_accel = 0;

double avg_bpm = 0;
double accumulated_bpm = 0;
double bpm_count = 0;

double avg_acc = 0;
double accumulated_acc = 0;
double acc_count = 0;

bool measuring = false;

void loop() {
  if(measuring)
  {
    int16_t x = Read_Axis(X_axis);
    int16_t y = Read_Axis(Y_axis);
    int16_t z = Read_Axis(Z_axis);

    long irValue = particleSensor.getIR();

    if (checkForBeat(irValue) == true)
    {
      //We sensed a beat!
      long delta = millis() - lastBeat;
      lastBeat = millis();

      beatsPerMinute = 60 / (delta / 1000.0);

      if (beatsPerMinute < 255 && beatsPerMinute > 20)
      {
        rates[rateSpot++] = (byte)beatsPerMinute; //Store this reading in the array
        rateSpot %= RATE_SIZE; //Wrap variable

        //Take average of readings
        beatAvg = 0;
        for (byte x = 0 ; x < RATE_SIZE ; x++)
          beatAvg += rates[x];
        beatAvg /= RATE_SIZE;
      }
    }

    if (irValue > 50000) 
    {
      accumulated_bpm += beatsPerMinute;
      bpm_count++;
      Serial.print(beatsPerMinute);
    }
    else Serial.print(0);

    

    Serial.print(",");
    Serial.println(abs(sqrt(x*x + y*y + z*z) - prev_accel));

    accumulated_acc += abs(sqrt(x*x + y*y + z*z) - prev_accel);
    acc_count++;

    prev_accel = sqrt(x*x + y*y + z*z);

    delay(1);
  }

  if(Serial.read() == '0')
  {
    measuring = !measuring;

    if(!measuring)
    {
      Serial.println("Measure Complete");
      Serial.print("Average BPM : ");
      Serial.println(accumulated_bpm / bpm_count);
      Serial.print("Average Accel : ");
      Serial.println(accumulated_acc / acc_count);
    }
    else
    {
      avg_bpm = avg_acc = accumulated_bpm = accumulated_acc = bpm_count = acc_count = 0;
    }
  }
}

// 안전한 축 읽기: 부호 포함 16비트 반환
int16_t Read_Axis(uint8_t reg) {
  // 먼저 읽을 레지스터 주소 전송
  Wire.beginTransmission(Accel_I2C);
  Wire.write(reg);
  Wire.endTransmission(); // STOP

  // 레지스터에서 2바이트 읽기
  Wire.requestFrom(Accel_I2C, (uint8_t)2);
  if (Wire.available() < 2) {
    // 읽기 실패 시 안전한 기본값 반환(예: 0)
    // 필요하면 이전값을 캐시해서 반환하도록 확장 가능
    return 0;
  }

  uint8_t low = Wire.read();   // LSB
  uint8_t high = Wire.read();  // MSB

  // 부호 포함 16비트로 결합 (HIGH<<8 | LOW), 그리고 int16_t로 해석
  int16_t value = (int16_t)((high << 8) | low);
  return value;
}

void Init_ADXL345(uint8_t range) {
  // DATA_FORMAT: range(하위2비트) + FULL_RES(3번비트)를 켜서 일관된 해상도 사용 권장
  uint8_t format = (range & 0x03) | (1 << 3); // FULL_RES = 1<<3
  Wire.beginTransmission(Accel_I2C);
  Wire.write(DATA_FORMAT);
  Wire.write(format);
  Wire.endTransmission();

  // 측정 모드로 전환
  Wire.beginTransmission(Accel_I2C);
  Wire.write(POWER_CTL);
  Wire.write(0x08);
  Wire.endTransmission();
}