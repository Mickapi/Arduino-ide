#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <DHT.h>
#include <time.h>

// ---------------- Wi-Fi ----------------
#define WIFI_SSID "Mickey"
#define WIFI_PASS "123456789"

// ---------------- Firebase ----------------
#define API_KEY      "AIzaSyDT3c2KYTUB84sRxy6CRDtwvm0KYw3lyxk"
#define DATABASE_URL "https://iotsmartfarm-4df5e-default-rtdb.asia-southeast1.firebasedatabase.app/"
#define USER_EMAIL   "mickeyrider69@outlook.co.th"
#define USER_PASS    "123456"

// ---------------- DS18B20 ----------------
#define ONE_WIRE_BUS 4
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature ds18b20(&oneWire);

// ---------------- DHT22 ----------------
#define DHT_PIN  5
#define DHT_TYPE DHT22
DHT dht(DHT_PIN, DHT_TYPE);

// ---------------- Cow ID ----------------
#define COW_ID "cow_01"

// ---------------- Firebase Objects ----------------
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// ─── รอ WiFi ─────────────────────────────
void waitForWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting WiFi");
  
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
    
    if (millis() - start > 20000) {
      Serial.println("\nWiFi timeout → restart");
      ESP.restart();
    }
  }
  Serial.println("\nWiFi connected → " + WiFi.localIP().toString());
}

// ─── Sync เวลา ───────────────────────────
void syncTime() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("Sync time");

  time_t now = time(nullptr);
  while (now < 1700000000) {
    delay(300);
    Serial.print(".");
    now = time(nullptr);
  }
  Serial.println("\nTime synced");
}

// ─── ส่งค่าแบบรวม (เร็วกว่า) ─────────────
void sendJSON(const String& path, FirebaseJson &json) {
  if (Firebase.RTDB.setJSON(&fbdo, path.c_str(), &json)) {
    Serial.println("[Firebase] JSON OK");
  } else {
    Serial.println("[Firebase] ERROR → " + fbdo.errorReason());
  }
}

void setup() {
  Serial.begin(115200);

  waitForWiFi();
  syncTime();

  ds18b20.begin();
  dht.begin();

  config.api_key      = API_KEY;
  config.database_url = DATABASE_URL;

  auth.user.email     = USER_EMAIL;
  auth.user.password  = USER_PASS;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  Serial.println("System Ready → " COW_ID);
}

void loop() {

  String base = "/users/" + String(auth.token.uid.c_str()) + "/sensors/" COW_ID;

  // ---------------- DS18B20 ----------------
  ds18b20.requestTemperatures();
  float cowTemp = ds18b20.getTempCByIndex(0);

  // ---------------- DHT22 ----------------
  float envTemp = dht.readTemperature();
  float envHumi = dht.readHumidity();

  // ---------------- Validate ----------------
  bool dhtOK = true;

  if (isnan(envTemp) || isnan(envHumi) || envTemp < -20 || envTemp > 80) {
    Serial.println("[DHT22] invalid reading");
    dhtOK = false;
  }

  if (cowTemp == DEVICE_DISCONNECTED_C) {
    Serial.println("[DS18B20] disconnected");
  }

  // ---------------- Create JSON ----------------
  FirebaseJson json;

  if (cowTemp != DEVICE_DISCONNECTED_C) {
    json.set("ds18b20/tempC", cowTemp);
    Serial.printf("[DS18B20] %.2f°C\n", cowTemp);
  }

  if (dhtOK) {
    json.set("dht22/tempC", envTemp);
    json.set("dht22/humidity", envHumi);

    Serial.printf("[DHT22] %.1f°C  %.1f%%\n", envTemp, envHumi);
  }

  // timestamp
  json.set("timestamp", time(nullptr));

  // ---------------- Send ----------------
  sendJSON(base, json);

  delay(2500);  // เหมาะกับ DHT22
}
