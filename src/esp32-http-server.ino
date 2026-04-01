#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <DHT.h>

// ===== DHT22 =====
#define DHTPIN 14
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// ===== Relay + LED =====
#define RELAY 2
#define LED_DEN 21

// ===== OLED =====
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

// ===== WiFi =====
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ===== MQTT =====
const char* mqtt_server = "9b8b61667f324990ba282a6111e2543d.s1.eu.hivemq.cloud";
const int mqtt_port = 8883;
const char* mqtt_username = "luongha";
const char* mqtt_password = "Luongha203204";

// ===== Client =====
WiFiClientSecure espClient;
PubSubClient client(espClient);

// ===== Biến =====
bool tuoiState = false;
bool ledState = false;

int tuoiCount = 0;

float temp = 0;
float humi = 0;

unsigned long lastRead = 0;
const long interval = 30000;

// ================= CALLBACK =================
void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (int i = 0; i < length; i++) msg += (char)payload[i];

  // ===== ĐÈN =====
  if (String(topic) == "iot/den") {
    if (msg == "on") {
      ledState = true;
      digitalWrite(LED_DEN, HIGH);
      client.publish("iot/den/status", "ON");
    } else {
      ledState = false;
      digitalWrite(LED_DEN, LOW);
      client.publish("iot/den/status", "OFF");
    }
  }

  // ===== MÁY BƠM =====
  if (String(topic) == "iot/tuoi") {
    if (msg == "on") {
      tuoiState = true;
      digitalWrite(RELAY, HIGH);
      tuoiCount++;
      client.publish("iot/tuoi/status", "ON");
    } else {
      tuoiState = false;
      digitalWrite(RELAY, LOW);
      client.publish("iot/tuoi/status", "OFF");
    }
  }
}

// ================= MQTT =================
void reconnect() {
  while (!client.connected()) {
    String clientId = "ESP32-" + String(random(1000, 9999));

    if (client.connect(clientId.c_str(), mqtt_username, mqtt_password)) {
      client.subscribe("iot/den");
      client.subscribe("iot/tuoi");

      // gửi trạng thái hiện tại ngay khi reconnect
      client.publish("iot/den/status", ledState ? "ON" : "OFF");
      client.publish("iot/tuoi/status", tuoiState ? "ON" : "OFF");

    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  dht.begin();
  delay(2000);

  pinMode(RELAY, OUTPUT);
  pinMode(LED_DEN, OUTPUT);

  digitalWrite(RELAY, LOW);
  digitalWrite(LED_DEN, LOW);

  Wire.begin(22, 23);
  u8g2.begin();

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  espClient.setInsecure();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

// ================= LOOP =================
void loop() {

  if (!client.connected()) reconnect();
  client.loop();

  unsigned long now = millis();

  // ===== ĐỌC DHT =====
  if (now - lastRead >= interval) {
    lastRead = now;

    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (!isnan(t) && !isnan(h)) {

      temp = t;
      humi = h;

      // ===== AUTO TƯỚI =====
      if (!tuoiState) {
        if (humi < 60) {
          digitalWrite(RELAY, HIGH);
          client.publish("iot/tuoi/status", "AUTO ON");
        } else {
          digitalWrite(RELAY, LOW);
          client.publish("iot/tuoi/status", "AUTO OFF");
        }
      }

      // ===== GỬI DATA =====
      String payload = "{";
      payload += "\"temp\":" + String(temp,1) + ",";
      payload += "\"hum\":" + String(humi,1);
      payload += "}";

      client.publish("iot/data", payload.c_str());

      Serial.println(payload);
    }
  }

  // ===== OLED =====
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB08_tr);

  u8g2.drawStr(0, 12, "Nhiet do:");
  u8g2.setCursor(80, 12);
  u8g2.print(temp,1);

  u8g2.drawStr(0, 28, "Do am:");
  u8g2.setCursor(80, 28);
  u8g2.print(humi,1);

  u8g2.drawStr(0, 44, "Tuoi:");
  u8g2.setCursor(80, 44);
  u8g2.print(tuoiState ? "ON" : "OFF");

  u8g2.drawStr(0, 60, "Den:");
  u8g2.setCursor(80, 60);
  u8g2.print(ledState ? "ON" : "OFF");

  u8g2.sendBuffer();
}