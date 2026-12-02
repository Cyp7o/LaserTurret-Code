
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>

/* ===== WIFI ===== */
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

ESP8266WebServer server(80);

/* ===== SERVOS ===== */
Servo servo1;  // Horizontal
Servo servo2;  // Vertical

const int servo1Pin = D6;
const int servo2Pin = D5;

/* ===== LASER ===== */
const int laserPin = D7;

/* ===== STATUS LED ===== */
// NodeMCU built-in LED (D4 / GPIO2)
// Active LOW: LOW = ON, HIGH = OFF
const int statusLED = LED_BUILTIN;

unsigned long previousMillis = 0;
bool ledState = false;

const unsigned long errorBlinkInterval = 150;

/* ===== HTML PAGE ===== */
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <title>Laser Turret Control</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">

<style>
body {
  margin:0;
  padding:0;
  font-family:Arial,sans-serif;
  color:#e0f7ff;
  text-align:center;
  background:radial-gradient(circle at top,#0b1d3a,#000000);
  overflow-x:hidden;
  position:relative;
}

body::before {
  content:"";
  position:absolute;
  top:0;left:0;right:0;bottom:0;
  background:
    radial-gradient(white,rgba(255,255,255,0) 1px) 0 0 / 3px 3px repeat,
    radial-gradient(white,rgba(255,255,255,0) 1px) 1px 2px / 4px 4px repeat;
  opacity:0.2;
  pointer-events:none;
}

h1 {
  padding:20px;
  background:linear-gradient(90deg,#001f3f,#003366);
  box-shadow:0 0 25px rgba(0,255,255,0.7);
  border-radius:0 0 15px 15px;
  margin-bottom:20px;
}

.info {
  padding:15px;
  margin:10px auto;
  width:90%;
  background:rgba(0,0,0,0.5);
  border-radius:12px;
  box-shadow:0 0 20px rgba(0,255,255,0.3);
  font-size:18px;
}

.slider-container {
  padding:20px;
}

.slider {
  -webkit-appearance:none;
  appearance:none;
  width:80%;
  height:15px;
  background:linear-gradient(to right,#ff0000,#ffff00,#00ff00);
  outline:none;
  border-radius:10px;
  box-shadow:0 0 15px rgba(0,255,255,0.7);
}

.slider:hover {
  box-shadow:0 0 25px rgba(0,255,255,1);
}

.slider::-webkit-slider-thumb {
  -webkit-appearance:none;
  width:25px;
  height:25px;
  background:#4CAF50;
  border-radius:50%;
  box-shadow:0 0 15px rgba(255,255,255,0.8);
  cursor:pointer;
}

.slider::-moz-range-thumb {
  width:25px;
  height:25px;
  background:#4CAF50;
  border-radius:50%;
  cursor:pointer;
  box-shadow:0 0 15px rgba(255,255,255,0.8);
}

.button {
  background:linear-gradient(90deg,#00ffff,#00aaee);
  border:none;
  color:black;
  padding:12px 25px;
  margin:10px;
  font-size:16px;
  border-radius:8px;
  cursor:pointer;
  box-shadow:0 0 20px rgba(0,255,255,0.6);
}

.button:hover {
  box-shadow:0 0 35px rgba(0,255,255,1);
}
</style>
</head>

<body>

<h1>Laser Turret Control</h1>

<div class="info">
  <p>Horizontal: <span id="servo1Value">0</span>°</p>
  <p>Vertical: <span id="servo2Value">0</span>°</p>
</div>

<div class="slider-container">
  <label>Horizontal (Servo 1)</label><br>
  <input type="range" min="0" max="180" value="90"
    class="slider" id="servo1"
    oninput="updateServo1(this.value)">
</div>

<div class="slider-container">
  <label>Vertical (Servo 2)</label><br>
  <input type="range" min="30" max="150" value="90"
    class="slider" id="servo2"
    oninput="updateServo2(this.value)">
</div>

<button class="button" onclick="toggleLaser()">Toggle Laser</button>
<button class="button" onclick="homeTurret()">Home</button>

<script>
function updateServo1(val) {
  let angle = val - 90;
  document.getElementById("servo1Value").textContent = angle + "°";
  fetch("/slider1?value=" + val);
}

function updateServo2(val) {
  let servoVal = 180 - val;
  let displayAngle = 90 - servoVal;

  document.getElementById("servo2Value").textContent =
    displayAngle + "°";

  fetch("/slider2?value=" + servoVal);
}

function toggleLaser() {
  fetch("/toggleLaser");
}

function homeTurret() {
  fetch("/home");

  document.getElementById("servo1").value = 90;
  document.getElementById("servo2").value = 90;

  document.getElementById("servo1Value").textContent = "0°";
  document.getElementById("servo2Value").textContent = "0°";
}
</script>

</body>
</html>
)rawliteral";


/* ===== SETUP ===== */
void setup() {

  Serial.begin(115200);

  /* STATUS LED */
  pinMode(statusLED, OUTPUT);
  digitalWrite(statusLED, HIGH);

  // Startup flashes
  for (int i = 0; i < 3; i++) {
    digitalWrite(statusLED, LOW);
    delay(100);
    digitalWrite(statusLED, HIGH);
    delay(100);
  }

  Serial.println();
  Serial.println("================================");
  Serial.println("      LASER TURRET STARTING");
  Serial.println("================================");

  /* WIFI CONNECTION */
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {

    digitalWrite(statusLED, LOW);
    delay(250);

    digitalWrite(statusLED, HIGH);
    delay(250);

    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected!");

  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  Serial.print("Signal Strength: ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm");

  /* SERVOS */
  servo1.attach(servo1Pin, 500, 2400);
  servo2.attach(servo2Pin, 500, 2400);

  servo1.write(90);
  servo2.write(90);

  /* LASER */
  pinMode(laserPin, OUTPUT);
  digitalWrite(laserPin, LOW);

  /* WEB SERVER */

  server.on("/", []() {
    server.send_P(200, "text/html", index_html);
  });

  server.on("/slider1", []() {
    int value = constrain(server.arg("value").toInt(), 0, 180);
    servo1.write(value);
    server.send(200, "text/plain", "OK");
  });

  server.on("/slider2", []() {
    int value = constrain(server.arg("value").toInt(), 30, 150);
    servo2.write(value);
    server.send(200, "text/plain", "OK");
  });

  server.on("/toggleLaser", []() {
    static bool state = false;

    state = !state;

    digitalWrite(laserPin, state ? HIGH : LOW);

    server.send(200, "text/plain", "OK");
  });

  server.on("/home", []() {
    servo1.write(90);
    servo2.write(90);

    server.send(200, "text/plain", "OK");
  });

  server.begin();

  Serial.println();
  Serial.println("Web server started!");

  Serial.print("Open your browser at: http://");
  Serial.println(WiFi.localIP());

  digitalWrite(statusLED, HIGH);
}


/* ===== MAIN LOOP ===== */
void loop() {

  server.handleClient();

  // Check WiFi connection
  if (WiFi.status() != WL_CONNECTED) {

    unsigned long currentMillis = millis();

    if (currentMillis - previousMillis >= errorBlinkInterval) {

      previousMillis = currentMillis;

      ledState = !ledState;

      digitalWrite(statusLED, ledState ? LOW : HIGH);
    }

  } else {

    // Connected: LED OFF
    digitalWrite(statusLED, HIGH);
    ledState = false;
  }
}
