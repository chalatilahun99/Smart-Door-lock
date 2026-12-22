// ESP32: receives messages from the Mega and sends a phone notification (ntfy app)
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

const char *WIFI_NAME = "YOUR_WIFI";
const char *WIFI_PASS = "YOUR_PASSWORD";
const char *URL = "https://ntfy.sh/change-this-to-a-secret-name-8472";

void sendAlert(const String &text) {
  for (int i = 0; i < 3; i++) {          // try three times
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
    else {
      WiFiClientSecure client;
      client.setInsecure();              // prototype only: server not verified
      HTTPClient http;
      http.begin(client, URL);
      http.addHeader("Title", "Door Lock");
      int code = http.POST(text);
      http.end();
      if (code == 200) { Serial.println("Sent"); return; }
    }
    delay(2000);
  }
  Serial.println("Alert failed");
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);   // RX = GPIO16
  WiFi.begin(WIFI_NAME, WIFI_PASS);
}

void loop() {
  if (!Serial2.available()) return;
  String msg = Serial2.readStringUntil('\n');
  msg.trim();
  if (msg == "ALARM") sendAlert("Door was forced open!");
  if (msg == "LOCKOUT") sendAlert("Three failed attempts at the door.");
}
