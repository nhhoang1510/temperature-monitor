#define BLYNK_TEMPLATE_ID "TMPL6cOawW29L"
#define BLYNK_TEMPLATE_NAME "Temperature Monitor"
#define BLYNK_AUTH_TOKEN "i2yg1nvwYJ9pQsCXkOGhofk2xacCCm1p"

#include "wifiConfig.h"
#include <DHT.h>
#include <BlynkSimpleEsp32.h>

#define DHTPIN 4          
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

unsigned long lastReadTime = 0;
const unsigned long readInterval = 200;

#define MAX_TEMPS 10
float temps[MAX_TEMPS];
int count = 0;

void addTemperature(float newTemp) {
  if (count < MAX_TEMPS) {
    temps[count] = newTemp;
    count++;
  } else {
    // Dịch toàn bộ mảng sang trái để bỏ phần tử cũ nhất
    for (int i = 0; i < MAX_TEMPS - 1; i++) {
      temps[i] = temps[i + 1];
    }
    temps[MAX_TEMPS - 1] = newTemp;
  }
}

void printTemperatures() {
  Serial.println("\n--- Lịch sử nhiệt độ (cũ → mới) ---");
  for (int i = 0; i < count; i++) {
    Serial.print("Nhiệt độ: ");
    Serial.print(temps[i], 2);
    Serial.println(" °C");
  }
  Serial.println("------------------------------------\n");
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  wifiConfig.begin();

  Blynk.config(BLYNK_AUTH_TOKEN);
  Blynk.connect();
}

void loop() {
  wifiConfig.run();
  Blynk.run();

  if (wifiMode == 1 && millis() - lastReadTime > readInterval) {
    lastReadTime = millis();
    float t = dht.readTemperature();
    if (isnan(t)) {
      Serial.println("Lỗi đọc cảm biến DHT22!");
    } else {
      addTemperature(t);
      printTemperatures();

      Blynk.virtualWrite(V0, t); // gửi lên Blynk nếu có widget V0
    }
  }
}
