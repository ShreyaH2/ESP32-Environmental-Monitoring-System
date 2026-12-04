
#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- WIFI ----------
const char* WIFI_SSID = "WIFI NAME";
const char* WIFI_PASSWORD = "PASSWORD";

// ---------- THINGSPEAK ----------
const char* THINGSPEAK_API_KEY =
  "PASTE API KEY";

const char* THINGSPEAK_URL =
  "http://api.thingspeak.com/update";

// Upload interval: 20 seconds
const unsigned long UPLOAD_INTERVAL = 20000;
unsigned long lastUploadTime = 0;

// ---------- OLED ----------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET
);

// ---------- DHT11 ----------
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ---------- SOUND SENSOR ----------
#define SOUND_AO 34
#define SOUND_DO 27

// ---------- LDR ----------
#define LDR_PIN 35

// ---------- LED ----------
#define LED_PIN 18
#define LED_THRESHOLD 2000

bool ledState = false;

// Latest sensor readings
float temperature = NAN;
float humidity = NAN;
int soundAnalog = 0;
int soundDigital = 0;
int lightValue = 0;

// ---------- READ LDR ----------
int readLDR() {
  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(LDR_PIN);
    delay(5);
  }

  return total / 10;
}

// ---------- WIFI CONNECTION ----------
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  unsigned long startTime = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startTime < 20000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi connection failed.");
  }
}

// ---------- UPLOAD TO THINGSPEAK ----------
void uploadToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected. Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    return;
  }

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Invalid DHT reading. Upload skipped.");
    return;
  }

  WiFiClient client;
  HTTPClient http;

  String url = String(THINGSPEAK_URL);
  url += "?api_key=" + String(THINGSPEAK_API_KEY);
  url += "&field1=" + String(temperature, 1);
  url += "&field2=" + String(humidity, 1);
  url += "&field3=" + String(soundAnalog);
  url += "&field4=" + String(lightValue);
  url += "&field5=" + String(soundDigital);
  url += "&field6=" + String(ledState ? 1 : 0);

  http.setTimeout(5000);

  if (http.begin(client, url)) {
    int httpCode = http.GET();

    if (httpCode == HTTP_CODE_OK) {
      String response = http.getString();

      // ThingSpeak returns a positive entry number on success
      long entryNumber = response.toInt();

      if (entryNumber > 0) {
        Serial.print("ThingSpeak upload successful. Entry: ");
        Serial.println(entryNumber);
      } else {
        Serial.println("ThingSpeak rejected the update.");
      }
    } else {
      Serial.print("HTTP error: ");
      Serial.println(httpCode);
    }

    http.end();
  } else {
    Serial.println("Could not start HTTP connection.");
  }
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);

  analogReadResolution(12);

  pinMode(SOUND_DO, INPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  dht.begin();

  Wire.begin(21, 22);

  if (!display.begin(
        SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED initialization failed!");

    while (true) {
      delay(100);
    }
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("ENVIRONMENT MONITOR");
  display.println("-------------------");
  display.println("Connecting WiFi...");
  display.display();

  connectWiFi();

  // Allow first cloud upload after the initial readings
  lastUploadTime = millis() - UPLOAD_INTERVAL;
}

// ---------- MAIN LOOP ----------
void loop() {
  // Read temperature and humidity
  temperature = dht.readTemperature();
  humidity = dht.readHumidity();

  // Read sound sensor
  soundAnalog = analogRead(SOUND_AO);
  soundDigital = digitalRead(SOUND_DO);

  // Read LDR
  lightValue = readLDR();

  // LED remains ON above the threshold
  ledState = (lightValue > LED_THRESHOLD);
  digitalWrite(LED_PIN, ledState ? HIGH : LOW);

  // ---------- SERIAL MONITOR ----------
  Serial.println("\n----- SENSOR READINGS -----");

  if (!isnan(temperature) && !isnan(humidity)) {
    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" C");

    Serial.print("Humidity: ");
    Serial.print(humidity);
    Serial.println(" %");
  } else {
    Serial.println("DHT sensor reading failed!");
  }

  Serial.print("Sound Analog: ");
  Serial.println(soundAnalog);

  Serial.print("Sound Digital: ");
  Serial.println(soundDigital);

  Serial.print("LDR Reading: ");
  Serial.println(lightValue);

  Serial.print("LED Status: ");
  Serial.println(ledState ? "ON" : "OFF");

  // ---------- OLED DISPLAY ----------
  display.clearDisplay();
  display.setCursor(0, 0);

  display.println("ENVIRONMENT MONITOR");
  display.println("-------------------");

  if (!isnan(temperature) && !isnan(humidity)) {
    display.print("Temp: ");
    display.print(temperature, 1);
    display.println(" C");

    display.print("Humidity: ");
    display.print(humidity, 1);
    display.println(" %");
  } else {
    display.println("DHT: Read error");
  }

  display.print("Sound: ");
  display.println(soundAnalog);

  display.print("Light: ");
  display.println(lightValue);

  display.print("LED: ");
  display.println(ledState ? "ON" : "OFF");

  display.display();

  // ---------- THINGSPEAK UPLOAD ----------
  if (millis() - lastUploadTime >= UPLOAD_INTERVAL) {
    lastUploadTime = millis();
    uploadToThingSpeak();
  }

  delay(100);
}
