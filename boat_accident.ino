#include <WiFi.h>
#include <DHT.h>
#include <Wire.h>
#include <MPU6050.h>

const char *ssid = "AP";
IPAddress local_IP(192,168,71,22);
IPAddress gateway(192,168,4,9);
IPAddress subnet(255,255,255,0);

#define DHTPIN 5
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

#define RAIN_SENSOR_PIN 36
#define WATER_LEVEL_PIN 34
#define BUZZER_PIN 25
int16_t ax, ay, az;
MPU6050 mpu;

WiFiServer server(80);
const int WATER_LEVEL_THRESHOLD = 2000;  // Threshold for high water level
const float ROLL_THRESHOLD = 85;
unsigned long waterHighStartTime = 0;
bool waterAlertActive = false;
bool manualBuzzer = false;

void setup() {
  Serial.begin(115200);
  dht.begin();
  Wire.begin();
  mpu.initialize();
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  WiFi.softAPConfig(local_IP, gateway, subnet);
  WiFi.softAP(ssid);
  server.begin();
}

String interpretWaterLevel(int level) {
  if (level < 500) return "No water";
  else if (level < 1000) return "Little water (not a threat)";
  else if (level < WATER_LEVEL_THRESHOLD) return "More water";
  else return "High water level";
}

String interpretRainfall(int rainfall) {
  if (rainfall == 4095) return "No rainfall";
  else if (rainfall > 3000) return "No rainfall";
  else if (rainfall > 2000) return "Drizzling";
  else if (rainfall > 1000) return "Moderate rain";
  else return "Heavy rain";
}

String interpretBoatStatus(float roll) {
  if (abs(roll) < 10) return "Boat is upright";
  else if (abs(roll) < ROLL_THRESHOLD) return "Boat is about to sink";
  else return "Boat is not upright";
}

void loop() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();
  int rainfall = analogRead(RAIN_SENSOR_PIN);
  int waterLevel = analogRead(WATER_LEVEL_PIN);
  mpu.getAcceleration(&ax, &ay, &az);
  float roll = atan2(ax, az) * 180.0 / PI;

  String waterLevelStatus = interpretWaterLevel(waterLevel);
  String rainfallStatus = interpretRainfall(rainfall);
  String boatStatus = interpretBoatStatus(roll);

  Serial.println("----------------------------");
  Serial.print("Temperature: "); Serial.print(temperature); Serial.println(" °C");
  Serial.print("Humidity: "); Serial.print(humidity); Serial.println(" %");
  Serial.print("Rainfall: "); Serial.println(rainfallStatus);
  Serial.print("Water Level: "); Serial.println(waterLevelStatus);
  Serial.print("Boat Status: "); Serial.println(boatStatus);

  if (waterLevel >= WATER_LEVEL_THRESHOLD) {
    if (!waterAlertActive) {
      waterHighStartTime = millis();
      waterAlertActive = true;
    } else if (millis() - waterHighStartTime >= 120000) {
      Serial.println("Warning: High water level sustained for 2 minutes, activating buzzer.");
      digitalWrite(BUZZER_PIN, HIGH);
    }
  } else {
    waterAlertActive = false;
    digitalWrite(BUZZER_PIN, LOW);
  }

  if (rainfall < 1000) {
    Serial.println("Warning: Heavy rain detected, activating buzzer.");
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
  }

  if (abs(roll) >= ROLL_THRESHOLD) {
    Serial.println("Warning: Boat is not upright, activating buzzer.");
    digitalWrite(BUZZER_PIN, HIGH);
  }

  if (manualBuzzer) {
    Serial.println("Manual alert activated, buzzer ON.");
    digitalWrite(BUZZER_PIN, HIGH);
  }

  WiFiClient client = server.available();
  if (client) {
    String request = client.readStringUntil('\r');
    client.flush();

    if (request.indexOf("/ALERT=ON") != -1) {
      manualBuzzer = true;
    } else if (request.indexOf("/ALERT=OFF") != -1) {
      manualBuzzer = false;
      digitalWrite(BUZZER_PIN, LOW);
    }

    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/html");
    client.println();
    client.println("<html>");
    client.println("<head>");
    client.println("<style>");
    client.println("body { font-family: Arial, sans-serif; background-color: #e3f2fd; color: #333; display: flex; flex-direction: column; align-items: center; justify-content: center; height: 100vh; text-align: center; }");
    client.println("h1 { color: #0277bd; }");
    client.println("p { font-weight: bold; font-size: 1.7em; text-align: center; }");
    client.println(".alert1, .alert { margin: 20px; padding: 10px 20px; font-size: 1.7em; color: white; border: none; border-radius: 5px; cursor: pointer; }");
    client.println(".alert1 { background-color: green; }");
    client.println(".alert { background-color: red; }");
    client.println(".alert1:hover, .alert:hover { background-color: darkred; }");
    client.println("</style>");
    client.println("</head>");
    client.println("<body>");
    client.println("<h1>Boat Safety & Environment Monitor</h1>");
    client.println("<p>Temperature: " + String(temperature) + " °C</p>");
    client.println("<p>Humidity: " + String(humidity) + " %</p>");
    client.println("<p>Rainfall: " + rainfallStatus + "</p>");
    client.println("<p>Water Level: " + waterLevelStatus + "</p>");
    client.println("<p>Boat Status: " + boatStatus + "</p>");
    client.println("<button class='alert1' onclick=\"window.location='/ALERT=ON'\">Turn ON Buzzer</button>");
    client.println("<button class='alert' onclick=\"window.location='/ALERT=OFF'\">Turn OFF Buzzer</button>");
    client.println("</body>");
    client.println("</html>");
    client.stop();
  }
  delay(1000);
}