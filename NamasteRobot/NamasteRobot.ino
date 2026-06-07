/*
 * ============================================================
 *  NAMASTE ROBOT — ESP8266 Wi-Fi AP + Web Control Panel
 * ============================================================
 *  Hardware : NodeMCU ESP8266
 *  Servo 1  : D1 (GPIO5) — Left arm
 *  Servo 2  : D2 (GPIO4) — Right arm
 *
 *  Instructions:
 *  1. Install ESP8266 board in Arduino IDE
 *  2. Select: Tools > Board > NodeMCU 1.0 (ESP-12E Module)
 *  3. Upload this sketch
 *  4. Connect to Wi-Fi: "NamasteRobot" / "namaste123"
 *  5. Open browser → http://192.168.4.1
 * ============================================================
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>

// ── Wi-Fi Access Point Credentials ───────────────────────────
const char* AP_SSID     = "NamasteRobot";
const char* AP_PASSWORD = "namaste123";    // Minimum 8 characters

// ── Servo GPIO Pins ───────────────────────────────────────────
#define SERVO1_PIN  5    // D1 on NodeMCU = GPIO5  (Left arm)
#define SERVO2_PIN  4    // D2 on NodeMCU = GPIO4  (Right arm)

// ── Gesture Configuration ─────────────────────────────────────
#define HOME_ANGLE      0     // Resting/home position (degrees)
#define NAMASTE_ANGLE   45    // Namaste gesture angle (degrees)
#define HOLD_MS         2000  // How long to hold Namaste position (ms)
#define STEP_DELAY_MS   15    // Delay per degree step — controls speed/smoothness

// ── Global Objects ────────────────────────────────────────────
Servo servo1;
Servo servo2;
ESP8266WebServer server(80);

bool gestureRunning = false;  // Prevents overlapping gestures

// ─────────────────────────────────────────────────────────────
//  HTML Web Interface (stored in Flash/PROGMEM to save RAM)
// ─────────────────────────────────────────────────────────────
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Namaste Robot Controller</title>
  <style>
    * { margin: 0; padding: 0; box-sizing: border-box; }

    body {
      font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
      background: linear-gradient(135deg, #1a0533 0%, #2d1b69 50%, #11998e 100%);
      min-height: 100vh;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      color: white;
    }

    .card {
      background: rgba(255, 255, 255, 0.1);
      backdrop-filter: blur(20px);
      -webkit-backdrop-filter: blur(20px);
      border: 1px solid rgba(255, 255, 255, 0.2);
      border-radius: 24px;
      padding: 48px 40px;
      text-align: center;
      box-shadow: 0 20px 60px rgba(0, 0, 0, 0.4);
      max-width: 380px;
      width: 90%;
    }

    .emoji {
      font-size: 72px;
      margin-bottom: 16px;
      display: block;
      animation: float 3s ease-in-out infinite;
    }

    @keyframes float {
      0%, 100% { transform: translateY(0px); }
      50%       { transform: translateY(-10px); }
    }

    h1 {
      font-size: 28px;
      font-weight: 700;
      margin-bottom: 8px;
      letter-spacing: 0.5px;
    }

    .subtitle {
      opacity: 0.75;
      font-size: 14px;
      margin-bottom: 36px;
      line-height: 1.5;
    }

    .btn {
      background: linear-gradient(135deg, #f093fb, #f5576c);
      border: none;
      color: white;
      padding: 18px 48px;
      font-size: 18px;
      font-weight: 700;
      border-radius: 50px;
      cursor: pointer;
      width: 100%;
      transition: all 0.3s ease;
      box-shadow: 0 8px 25px rgba(240, 90, 250, 0.4);
      letter-spacing: 1px;
    }

    .btn:hover:not(:disabled) {
      transform: translateY(-3px);
      box-shadow: 0 12px 35px rgba(240, 90, 250, 0.6);
    }

    .btn:active:not(:disabled) {
      transform: translateY(0);
    }

    .btn:disabled {
      opacity: 0.55;
      cursor: not-allowed;
      transform: none;
    }

    .status {
      margin-top: 24px;
      padding: 14px 20px;
      border-radius: 14px;
      font-size: 14px;
      font-weight: 600;
      background: rgba(255, 255, 255, 0.12);
      border: 1px solid rgba(255, 255, 255, 0.15);
      display: none;
      line-height: 1.5;
      transition: opacity 0.3s ease;
    }

    .status.show { display: block; }

    .footer {
      margin-top: 32px;
      font-size: 12px;
      opacity: 0.4;
    }
  </style>
</head>
<body>
  <div class="card">
    <span class="emoji">🙏</span>
    <h1>Namaste Robot</h1>
    <p class="subtitle">
      Press the button to perform the<br>
      traditional Namaste gesture
    </p>

    <button class="btn" id="namasteBtn" onclick="triggerNamaste()">
      🙏 &nbsp;Namaste!
    </button>

    <div class="status" id="statusBox">Performing gesture...</div>

    <p class="footer">Connected via Wi-Fi AP · 192.168.4.1</p>
  </div>

  <script>
    function triggerNamaste() {
      const btn    = document.getElementById('namasteBtn');
      const status = document.getElementById('statusBox');

      // Disable button and show status
      btn.disabled    = true;
      btn.textContent = '⏳  Performing...';
      status.className = 'status show';
      status.textContent = '🙏 Performing Namaste gesture, please wait...';

      fetch('/namaste')
        .then(response => response.text())
        .then(message => {
          status.textContent = '✅ ' + message;
          // Re-enable button after gesture completes
          setTimeout(() => {
            btn.disabled    = false;
            btn.textContent = '🙏 \u00a0Namaste!';
            status.className = 'status';
          }, 3500);
        })
        .catch(error => {
          status.textContent = '❌ Connection error. Please retry.';
          btn.disabled    = false;
          btn.textContent = '🙏 \u00a0Namaste!';
        });
    }
  </script>
</body>
</html>
)rawliteral";


// ─────────────────────────────────────────────────────────────
//  Smooth Servo Movement
//  Moves both servos simultaneously, 1° per step
// ─────────────────────────────────────────────────────────────
void smoothMove(int fromAngle, int toAngle) {
  if (fromAngle < toAngle) {
    // Moving forward (increasing angle)
    for (int pos = fromAngle; pos <= toAngle; pos++) {
      servo1.write(pos);
      servo2.write(pos);        // Use (180 - pos) to mirror arms
      delay(STEP_DELAY_MS);
    }
  } else {
    // Moving backward (decreasing angle)
    for (int pos = fromAngle; pos >= toAngle; pos--) {
      servo1.write(pos);
      servo2.write(pos);        // Use (180 - pos) to mirror arms
      delay(STEP_DELAY_MS);
    }
  }
}

// ─────────────────────────────────────────────────────────────
//  Namaste Gesture Sequence
//  1) Smoothly move to NAMASTE_ANGLE
//  2) Hold for HOLD_MS milliseconds
//  3) Smoothly return to HOME_ANGLE
// ─────────────────────────────────────────────────────────────
void performNamaste() {
  if (gestureRunning) return;   // Prevent re-entry
  gestureRunning = true;

  Serial.println("[Gesture] ▶ Moving to Namaste position...");
  smoothMove(HOME_ANGLE, NAMASTE_ANGLE);

  Serial.println("[Gesture] ✋ Holding position...");
  delay(HOLD_MS);

  Serial.println("[Gesture] ↩ Returning to home position...");
  smoothMove(NAMASTE_ANGLE, HOME_ANGLE);

  gestureRunning = false;
  Serial.println("[Gesture] ✅ Gesture complete.\n");
}


// ─────────────────────────────────────────────────────────────
//  HTTP Route Handlers
// ─────────────────────────────────────────────────────────────
void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleNamaste() {
  if (gestureRunning) {
    server.send(200, "text/plain", "Gesture already in progress. Please wait.");
    return;
  }
  // Respond immediately so browser doesn't time out, then perform gesture
  server.send(200, "text/plain", "Namaste gesture completed successfully! 🙏");
  performNamaste();
}

void handleNotFound() {
  server.send(404, "text/plain", "404 - Not Found");
}


// ─────────────────────────────────────────────────────────────
//  SETUP
// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(200);

  Serial.println("\n─────────────────────────────────────");
  Serial.println("  Namaste Robot — Initializing...");
  Serial.println("─────────────────────────────────────");

  // ── Attach and home the servos ──────────────────────────────
  servo1.attach(SERVO1_PIN);
  servo2.attach(SERVO2_PIN);
  servo1.write(HOME_ANGLE);
  servo2.write(HOME_ANGLE);
  delay(600);
  Serial.println("[Servo]  Both servos initialized at HOME position.");

  // ── Start Wi-Fi Access Point ────────────────────────────────
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  IPAddress apIP = WiFi.softAPIP();
  Serial.println("[WiFi]   Access Point started.");
  Serial.print("         SSID     : "); Serial.println(AP_SSID);
  Serial.print("         Password : "); Serial.println(AP_PASSWORD);
  Serial.print("         IP Addr  : "); Serial.println(apIP);
  Serial.println("         Open browser → http://192.168.4.1");

  // ── Register HTTP Routes ────────────────────────────────────
  server.on("/",        HTTP_GET, handleRoot);
  server.on("/namaste", HTTP_GET, handleNamaste);
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("[Server] HTTP server running on port 80.");
  Serial.println("─────────────────────────────────────\n");
}


// ─────────────────────────────────────────────────────────────
//  LOOP
// ─────────────────────────────────────────────────────────────
void loop() {
  server.handleClient();   // Handle incoming HTTP requests
  yield();                 // Feed ESP8266 watchdog
}
