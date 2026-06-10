#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SENSOR_PIN A0
#define SAMPLE_WINDOW_MS 5000

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* MQTT_BROKER = "192.168.1.50";
const int MQTT_PORT = 1883;
const char* MQTT_TOPIC = "cardiopulseguard/heart_rate";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long lastSampleTime = 0;
unsigned long beatCount = 0;
float smoothedBpm = 0.0f;

void connectWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
}

void connectMqtt() {
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  while (!mqttClient.connected()) {
    mqttClient.connect("cardiopulseguard-arduino");
    delay(500);
  }
}

int readPulseValue() {
  return analogRead(SENSOR_PIN);
}

float calculateBpmFromWindow(unsigned long elapsedMs, unsigned long beats) {
  if (elapsedMs == 0) {
    return 0.0f;
  }
  return (beats * 60000.0f) / elapsedMs;
}

void updateDisplay(float bpm, bool connected) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("CardioPulseGuard");
  display.setCursor(0, 18);
  display.print("BPM: ");
  display.println(bpm, 1);
  display.setCursor(0, 30);
  display.print("WiFi: ");
  display.println(connected ? "OK" : "OFFLINE");
  display.setCursor(0, 42);
  display.println("Status: streaming to Pi");
  display.display();
}

void publishHeartRate(float bpm, int rawSignal) {
  char payload[128];
  snprintf(payload, sizeof(payload), "{\"bpm\":%.2f,\"raw_signal\":%d,\"device\":\"arduino\"}", bpm, rawSignal);
  mqttClient.publish(MQTT_TOPIC, payload);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.display();
  connectWiFi();
  connectMqtt();
  lastSampleTime = millis();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }
  if (!mqttClient.connected()) {
    connectMqtt();
  }
  mqttClient.loop();

  int pulseValue = readPulseValue();
  if (pulseValue > 540) {
    beatCount++;
  }

  unsigned long now = millis();
  unsigned long elapsed = now - lastSampleTime;

  if (elapsed >= SAMPLE_WINDOW_MS) {
    float bpm = calculateBpmFromWindow(elapsed, beatCount);
    smoothedBpm = (smoothedBpm == 0.0f) ? bpm : (0.75f * smoothedBpm + 0.25f * bpm);
    updateDisplay(smoothedBpm, true);
    publishHeartRate(smoothedBpm, pulseValue);
    Serial.print("BPM: ");
    Serial.println(smoothedBpm, 1);
    lastSampleTime = now;
    beatCount = 0;
  }

  delay(20);
}
