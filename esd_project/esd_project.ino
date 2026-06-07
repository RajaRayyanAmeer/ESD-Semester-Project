#include <ESP8266WiFi.h>
#include <Wire.h>
#include <MPU6050_tockn.h>
#include <math.h>
#include <FirebaseESP8266.h>

// ─── WiFi ────────────────────────────────────────────────
const char* ssid     = "Read me 10 A";
const char* password = "umehanif2004";

// ─── Firebase ────────────────────────────────────────────
#define FIREBASE_HOST "smart-care-b9ed3-default-rtdb.asia-southeast1.firebasedatabase.app"
#define FIREBASE_AUTH "AIzaSyDGEDC52PT69mnmGQ1DyszfKGf6fabF3yI"

FirebaseData fbData;
FirebaseConfig config;
FirebaseAuth auth;

// ─── Pins ─────────────────────────────────────────────────
const int pulsePin  = A0;
const int RED_LED   = 12;   // D6
const int GREEN_LED = 13;   // D7
const int BUZZER    = 15;   // D8

// ─── MPU6050 ─────────────────────────────────────────────
MPU6050 mpu6050(Wire);
float ax_offset = 0, ay_offset = 0, az_offset = 0;

// ─── Fall Detection Thresholds ───────────────────────────
const float FREEFALL_THRESHOLD = 0.8;
const float IMPACT_THRESHOLD   = 2.0;
const float AZ_THRESHOLD       = 0.3;
const float GYRO_THRESHOLD     = 25.0;

bool freefallDetected = false;
bool impactDetected   = false;
bool alarmActive      = false;
unsigned long freefallStart = 0;
unsigned long impactTime    = 0;

// ─── Moving Average (AccMag) ─────────────────────────────
float accBuffer[5] = {0,0,0,0,0};
int   bufferIndex  = 0;

float movingAverage(float value) {
  accBuffer[bufferIndex++] = value;
  if (bufferIndex >= 5) bufferIndex = 0;
  float sum = 0;
  for (int i = 0; i < 5; i++) sum += accBuffer[i];
  return sum / 5.0;
}

// ─── BPM Calculation ─────────────────────────────────────
// Peak detection on raw A0 signal
const int   BPM_SAMPLES     = 10;         // intervals to average
const int   PULSE_THRESHOLD = 550;        // tune to your sensor
const long  MIN_BEAT_MS     = 300;        // 200 BPM max
const long  MAX_BEAT_MS     = 2000;       // 30 BPM min

unsigned long lastBeatTime  = 0;
float   bpmHistory[BPM_SAMPLES];
int     bpmHistIdx  = 0;
bool    bpmReady    = false;
int     bpm         = 0;
bool    aboveThresh = false;

void processPulse(int raw) {
  bool crossed = (raw > PULSE_THRESHOLD);
  if (crossed && !aboveThresh) {           // rising edge = beat
    unsigned long now = millis();
    unsigned long interval = now - lastBeatTime;
    if (lastBeatTime != 0 && interval >= MIN_BEAT_MS && interval <= MAX_BEAT_MS) {
      bpmHistory[bpmHistIdx % BPM_SAMPLES] = 60000.0 / interval;
      bpmHistIdx++;
      if (bpmHistIdx >= BPM_SAMPLES) bpmReady = true;
      if (bpmReady) {
        float sum = 0;
        for (int i = 0; i < BPM_SAMPLES; i++) sum += bpmHistory[i];
        bpm = (int)(sum / BPM_SAMPLES);
      }
    }
    lastBeatTime = now;
  }
  aboveThresh = crossed;
}

// ─── Calibration ─────────────────────────────────────────
void calibrateAccel() {
  float sx = 0, sy = 0, sz = 0;
  for (int i = 0; i < 100; i++) {
    mpu6050.update();
    sx += mpu6050.getAccX();
    sy += mpu6050.getAccY();
    sz += mpu6050.getAccZ();
    delay(10);
  }
  ax_offset = sx / 100.0;
  ay_offset = sy / 100.0;
  az_offset = sz / 100.0 - 1.0;
  Serial.println("Calibration done.");
}

// ─── Firebase Upload ──────────────────────────────────────
unsigned long lastFirebaseUpload = 0;
const long    FIREBASE_INTERVAL  = 2000;  // upload every 2 s

void uploadToFirebase(bool fall) {
  if (bpmReady)
    Firebase.setInt(fbData, "/smartcare/heartrate", bpm);

  Firebase.setBool(fbData, "/smartcare/fall", fall);
}

// ─── LED Remote Control from Dashboard ───────────────────
void checkRemoteLED() {
  if (Firebase.getBool(fbData, "/smartcare/led")) {
    bool ledOn = fbData.boolData();
    if (!alarmActive) {                    // don't override alarm state
      digitalWrite(RED_LED, ledOn ? HIGH : LOW);
    }
  }
}

// ─── Setup ────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(RED_LED,   OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER,    OUTPUT);
  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED,   LOW);
  digitalWrite(BUZZER,    LOW);

  // WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi OK  IP: " + WiFi.localIP().toString());

  // Firebase
  config.host           = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
  Serial.println("Firebase connected.");

  // MPU6050
  Wire.begin(4, 5);
  mpu6050.begin();
  delay(1000);
  mpu6050.calcGyroOffsets(true);
  calibrateAccel();

  // Init BPM history
  for (int i = 0; i < BPM_SAMPLES; i++) bpmHistory[i] = 0;

  Serial.println("SmartCare Ready.\n");
}

// ─── Loop ─────────────────────────────────────────────────
void loop() {
  mpu6050.update();

  // Accel
  float ax = mpu6050.getAccX() - ax_offset;
  float ay = mpu6050.getAccY() - ay_offset;
  float az = mpu6050.getAccZ() - az_offset;
  float gx = mpu6050.getGyroX();
  float gy = mpu6050.getGyroY();
  float gz = mpu6050.getGyroZ();
  float accMag  = movingAverage(sqrt(ax*ax + ay*ay + az*az));
  float gyroSum = abs(gx) + abs(gy) + abs(gz);

  // Pulse
  int pulseRaw = analogRead(pulsePin);
  processPulse(pulseRaw);

  // ── Fall Detection ──
  unsigned long now = millis();

  if (accMag < FREEFALL_THRESHOLD) {
    if (freefallStart == 0) freefallStart = now;
    if (now - freefallStart > 150) freefallDetected = true;
  } else {
    freefallStart = 0;
  }

  if (freefallDetected && accMag > IMPACT_THRESHOLD) {
    impactDetected = true;
    impactTime = now;
  }

  if (impactDetected && (now - impactTime > 3000)) {
    if (abs(az) < AZ_THRESHOLD && gyroSum < GYRO_THRESHOLD) {
      alarmActive = true;
      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED,   HIGH);
      digitalWrite(BUZZER,    HIGH);
      Serial.println("*** FALL DETECTED ***");
    }
    impactDetected = freefallDetected = false;
    freefallStart = 0;
  }

  if (!alarmActive) {
    digitalWrite(GREEN_LED, HIGH);
    digitalWrite(RED_LED,   LOW);
    digitalWrite(BUZZER,    LOW);
  }

  // ── Firebase ──
  if (now - lastFirebaseUpload >= FIREBASE_INTERVAL) {
    lastFirebaseUpload = now;
    uploadToFirebase(alarmActive);
    checkRemoteLED();
  }

  // Serial debug
  Serial.printf("AccMag=%.2f  BPM=%d  Fall=%s  Pulse=%d\n",
                accMag, bpm, alarmActive ? "YES" : "no", pulseRaw);

  delay(50);
}