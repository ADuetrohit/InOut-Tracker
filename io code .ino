#include <WiFi.h>
#include <WebServer.h>
#include <NTPClient.h>
#include <WiFiUdp.h>

// ==== WiFi Credentials ====
const char* ssid = "NOKIA 3310";
const char* password = "123456987";

// ==== Pins ====
#define SENSOR_A 25
#define SENSOR_B 26

// ==== Globals ====
volatile int peopleCount = 0;
int lastStateA = 1, lastStateB = 1;
bool deviceActive = false;

// ==== Time & 7-day storage ====
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 19800, 60000); // IST offset 19800s
int dailyCounts[7] = {0};
int currentDay = -1;

// ==== Web Server ====
WebServer server(80);

// ==== HTML with JS & Chart ====
String webpage() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <title>People Counter Dashboard</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    body { font-family: Arial, sans-serif; background:#f5f7fa; text-align:center; }
    .card { background:white; padding:20px; margin:15px; border-radius:15px; box-shadow:0 4px 10px rgba(0,0,0,0.1);}
    h1 { color:#333; }
    .count { font-size:3em; color:#007bff; }
    .status { font-size:1.2em; margin-top:10px; }
    canvas { max-width:100%; }
  </style>
</head>
<body>
  <h1> People Counter</h1>
  <div class="card">
    <div>Current Count</div>
    <div id="count" class="count">0</div>
    <div id="status" class="status">Checking...</div>
  </div>
  <div class="card">
    <h2>Last 7 Days</h2>
    <canvas id="chart"></canvas>
  </div>

  <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
  <script>
    async function fetchData() {
      const res = await fetch('/data');
      const data = await res.json();
      document.getElementById("count").innerText = data.count;
      document.getElementById("status").innerText = data.active ? " Active" : " Inactive";

      chart.data.datasets[0].data = data.week;
      chart.update();
    }

    const ctx = document.getElementById('chart').getContext('2d');
    const chart = new Chart(ctx, {
      type: 'bar',
      data: {
        labels: ["Day -6","Day -5","Day -4","Day -3","Day -2","Yesterday","Today"],
        datasets: [{
          label: 'Entries',
          data: [0,0,0,0,0,0,0],
          backgroundColor: 'rgba(0,123,255,0.6)'
        }]
      }
    });

    setInterval(fetchData, 2000);
    fetchData();
  </script>
</body>
</html>
)rawliteral";
  return html;
}

// ==== Routes ====
void handleRoot() {
  server.send(200, "text/html", webpage());
}

void handleData() {
  String json = "{";
  json += "\"count\":" + String(peopleCount) + ",";
  json += "\"active\":" + String(deviceActive ? "true" : "false") + ",";
  json += "\"week\":[";
  for (int i = 0; i < 7; i++) {
    json += String(dailyCounts[i]);
    if (i < 6) json += ",";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

// ==== Setup ====
void setup() {
  Serial.begin(115200);
  pinMode(SENSOR_A, INPUT_PULLUP);
  pinMode(SENSOR_B, INPUT_PULLUP);

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi...");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nConnected! IP: " + WiFi.localIP().toString());

  timeClient.begin();
  timeClient.update();
  currentDay = timeClient.getDay();

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
}

// ==== Loop ====
void loop() {
  server.handleClient();
  timeClient.update();

  // Sensor reading
  int stateA = digitalRead(SENSOR_A);
  int stateB = digitalRead(SENSOR_B);

  if (lastStateA == 1 && stateA == 0) { // Entry A triggered
    if (stateB == 1) { peopleCount++; deviceActive = true; }
  }
  if (lastStateB == 1 && stateB == 0) { // Exit B triggered
    if (stateA == 1 && peopleCount > 0) { peopleCount--; deviceActive = true; }
  }

  lastStateA = stateA;
  lastStateB = stateB;

  // Reset device status after 5s of no activity
  static unsigned long lastActivity = millis();
  if (deviceActive) lastActivity = millis();
  if (millis() - lastActivity > 5000) deviceActive = false;

  // Daily rollover
  int today = timeClient.getDay();
  if (today != currentDay) {
    for (int i = 0; i < 6; i++) dailyCounts[i] = dailyCounts[i+1];
    dailyCounts[6] = peopleCount;
    currentDay = today;
  }
}