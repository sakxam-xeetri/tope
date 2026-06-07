# 🙏 Namaste Robot Project — Complete Technical Guide

**Hardware**: ESP8266 (NodeMCU) · 2× MG995 Servo Motors · External Power Supply

---

## 1. 📦 Required Libraries & Setup

### Arduino IDE Setup

1. Open **Arduino IDE** → File → Preferences
2. Add to *Additional Boards Manager URLs*:
   ```
   http://arduino.esp8266.com/stable/package_esp8266com_index.json
   ```
3. Go to **Tools → Board → Boards Manager** → search `esp8266` → Install **ESP8266 by ESP8266 Community**
4. Select board: **Tools → Board → NodeMCU 1.0 (ESP-12E Module)**

### Required Libraries

| Library | Source | Purpose |
|---|---|---|
| `ESP8266WiFi` | Built-in (ESP8266 core) | Wi-Fi AP mode |
| `ESP8266WebServer` | Built-in (ESP8266 core) | HTTP server |
| `Servo` | Built-in Arduino / Library Manager | Servo control |

> [!NOTE]
> The standard Arduino `Servo` library works with ESP8266. If you experience jitter, consider **ESP8266Servo** (install via Library Manager: search `ESP8266Servo`).

---

## 2. 📌 Pin Connection Details

### NodeMCU ↔ MG995 Wiring

| Signal | Servo 1 (Left Arm) | Servo 2 (Right Arm) | NodeMCU Pin |
|---|---|---|---|
| Signal (Orange/Yellow) | ✅ | — | **D1 (GPIO5)** |
| Signal (Orange/Yellow) | — | ✅ | **D2 (GPIO4)** |
| Power (Red) | ✅ | ✅ | External 5–6V **+** rail |
| Ground (Brown/Black) | ✅ | ✅ | External GND + NodeMCU GND |

> [!IMPORTANT]
> **NEVER power MG995 servos from NodeMCU's 3.3V or 5V pins.** The MG995 draws up to **1.2A stall current** per motor — this will destroy the ESP8266's onboard regulator.

---

## 3. 🔌 Power Supply Design

### Recommended Configuration

```
[6V / 3A Power Supply]  ← Minimum recommended
        │
        ├──► [+] ────────────► Servo 1 VCC (Red wire)
        │                   └► Servo 2 VCC (Red wire)
        │
        └──► [GND] ──────────► Servo 1 GND (Black/Brown)
                             ├► Servo 2 GND
                             └► NodeMCU GND  ← COMMON GROUND (critical!)
```

### Power Options (Best → Acceptable)

| Option | Voltage | Current | Notes |
|---|---|---|---|
| **6V 3A DC adapter + LM7806** | 6V | 3A | Best for MG995 torque |
| **2× 18650 Li-ion (7.4V) + Buck converter** | 5–6V regulated | 3–4A | Portable, great for standalone |
| **5V 3A USB Power Bank** | 5V | 3A | Lowest torque but works |
| **4× AA NiMH batteries** | ~4.8V | 2A peak | Budget option |

> [!WARNING]
> Add a **1000µF 16V electrolytic capacitor** across the servo power rails (+ to +, – to –) to suppress voltage spikes that can reset the ESP8266.

---

## 4. 🔧 Circuit Schematic

```
                         ┌─────────────────────────────┐
                         │        External PSU          │
                         │       5–6V, 3A min           │
                         └────────┬────────┬────────────┘
                                  │ +      │ GND
                         ┌────────┘        └────────────────────────┐
                         │                                           │
                    [1000µF Cap]                                     │
                         │                                           │
          ┌──────────────┼─────────────────┐                        │
          │              │                 │                        │
     [Servo 1]      [Servo 2]         [NodeMCU]                     │
     MG995            MG995            3V3 out → not used for servo │
     VCC ←─────────── VCC              GND ←───────────────────────┘
     GND ←── (common ground) ──────── GND
     SIG ←──────────────────────────── D1 (GPIO5)
                         SIG ←──────── D2 (GPIO4)
                                        │
                                   [USB / Serial]
                                    (programming)

Decoupling capacitor between servo rails:
  [+] ──┤1000µF 16V├── [GND]   (placed close to servo connectors)
```

---

## 5. 💻 Complete ESP8266 Code

```cpp
/*
 * ============================================================
 *  NAMASTE ROBOT — ESP8266 Wi-Fi AP + Web Control
 *  Hardware : NodeMCU ESP8266 + 2x MG995 Servo
 *  Servo 1  : D1 (GPIO5)  — Left arm
 *  Servo 2  : D2 (GPIO4)  — Right arm
 * ============================================================
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>

// ── Wi-Fi Access Point Credentials ───────────────────────────
const char* AP_SSID     = "NamasteRobot";
const char* AP_PASSWORD = "namaste123";   // Min 8 chars; set "" for open AP

// ── Servo Pins ────────────────────────────────────────────────
#define SERVO1_PIN  5   // D1 on NodeMCU = GPIO5
#define SERVO2_PIN  4   // D2 on NodeMCU = GPIO4

// ── Servo Angle Configuration ─────────────────────────────────
#define HOME_ANGLE    0     // Resting position (arms down/out)
#define NAMASTE_ANGLE 45    // Gesture position (arms inward)
#define HOLD_MS       2000  // Hold duration in milliseconds
#define STEP_DELAY_MS 15    // Delay per degree step (smooth motion)

// ── Global Objects ────────────────────────────────────────────
Servo servo1;
Servo servo2;
ESP8266WebServer server(80);

bool gestureRunning = false;

// ── HTML Web Interface (stored in PROGMEM to save RAM) ────────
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
      font-family: 'Segoe UI', sans-serif;
      background: linear-gradient(135deg, #1a0533 0%, #2d1b69 50%, #11998e 100%);
      min-height: 100vh;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      color: white;
    }
    .card {
      background: rgba(255,255,255,0.1);
      backdrop-filter: blur(20px);
      border: 1px solid rgba(255,255,255,0.2);
      border-radius: 24px;
      padding: 48px 40px;
      text-align: center;
      box-shadow: 0 20px 60px rgba(0,0,0,0.4);
      max-width: 380px;
      width: 90%;
    }
    .emoji { font-size: 72px; margin-bottom: 16px; animation: float 3s ease-in-out infinite; }
    @keyframes float {
      0%, 100% { transform: translateY(0px); }
      50% { transform: translateY(-10px); }
    }
    h1 { font-size: 28px; font-weight: 700; margin-bottom: 8px; }
    p  { opacity: 0.8; font-size: 14px; margin-bottom: 32px; }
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
      box-shadow: 0 8px 25px rgba(240,90,250,0.4);
      letter-spacing: 1px;
    }
    .btn:hover { transform: translateY(-3px); box-shadow: 0 12px 35px rgba(240,90,250,0.6); }
    .btn:active { transform: translateY(0); }
    .btn:disabled { opacity: 0.5; cursor: not-allowed; transform: none; }
    .status {
      margin-top: 24px;
      padding: 12px 20px;
      border-radius: 12px;
      font-size: 14px;
      font-weight: 600;
      display: none;
      background: rgba(255,255,255,0.15);
    }
    .status.show { display: block; }
  </style>
</head>
<body>
  <div class="card">
    <div class="emoji">🙏</div>
    <h1>Namaste Robot</h1>
    <p>Press the button to perform the Namaste gesture</p>
    <button class="btn" id="namasteBtn" onclick="triggerNamaste()">🙏 Namaste!</button>
    <div class="status" id="statusBox">Performing Namaste gesture...</div>
  </div>

  <script>
    function triggerNamaste() {
      const btn = document.getElementById('namasteBtn');
      const status = document.getElementById('statusBox');
      btn.disabled = true;
      btn.textContent = '⏳ Performing...';
      status.className = 'status show';
      status.textContent = '🙏 Performing Namaste gesture...';

      fetch('/namaste')
        .then(r => r.text())
        .then(msg => {
          status.textContent = '✅ ' + msg;
          setTimeout(() => {
            btn.disabled = false;
            btn.textContent = '🙏 Namaste!';
            status.className = 'status';
          }, 3500);
        })
        .catch(() => {
          status.textContent = '❌ Connection error. Retry.';
          btn.disabled = false;
          btn.textContent = '🙏 Namaste!';
        });
    }
  </script>
</body>
</html>
)rawliteral";

// ── Smooth Servo Move Helper ──────────────────────────────────
void smoothMove(int fromAngle, int toAngle) {
  if (fromAngle < toAngle) {
    for (int pos = fromAngle; pos <= toAngle; pos++) {
      servo1.write(pos);
      servo2.write(pos);
      delay(STEP_DELAY_MS);
    }
  } else {
    for (int pos = fromAngle; pos >= toAngle; pos--) {
      servo1.write(pos);
      servo2.write(pos);
      delay(STEP_DELAY_MS);
    }
  }
}

// ── Namaste Gesture ───────────────────────────────────────────
void performNamaste() {
  if (gestureRunning) return;
  gestureRunning = true;

  Serial.println("[Gesture] Moving to Namaste position...");
  smoothMove(HOME_ANGLE, NAMASTE_ANGLE);

  Serial.println("[Gesture] Holding...");
  delay(HOLD_MS);

  Serial.println("[Gesture] Returning to home...");
  smoothMove(NAMASTE_ANGLE, HOME_ANGLE);

  gestureRunning = false;
  Serial.println("[Gesture] Done.");
}

// ── HTTP Route Handlers ───────────────────────────────────────
void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleNamaste() {
  if (gestureRunning) {
    server.send(200, "text/plain", "Gesture already in progress. Please wait.");
    return;
  }
  server.send(200, "text/plain", "Namaste gesture completed successfully!");
  performNamaste();
}

void handleNotFound() {
  server.send(404, "text/plain", "404 Not Found");
}

// ── Setup ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(100);

  // Attach servos
  servo1.attach(SERVO1_PIN);
  servo2.attach(SERVO2_PIN);

  // Move servos to home position on startup
  servo1.write(HOME_ANGLE);
  servo2.write(HOME_ANGLE);
  delay(500);

  // Configure and start Wi-Fi Access Point
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  IPAddress myIP = WiFi.softAPIP();
  Serial.println("─────────────────────────────────");
  Serial.println("  Namaste Robot — AP Started");
  Serial.print("  SSID     : "); Serial.println(AP_SSID);
  Serial.print("  Password : "); Serial.println(AP_PASSWORD);
  Serial.print("  IP Addr  : "); Serial.println(myIP);
  Serial.println("  Open browser → http://192.168.4.1");
  Serial.println("─────────────────────────────────");

  // Register HTTP routes
  server.on("/",        HTTP_GET, handleRoot);
  server.on("/namaste", HTTP_GET, handleNamaste);
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("[Server] HTTP server started on port 80");
}

// ── Loop ──────────────────────────────────────────────────────
void loop() {
  server.handleClient();
}
```

---

## 6. 🕹️ How to Use

1. **Upload the code** to NodeMCU via Arduino IDE
2. **Power the servos** from your external 5–6V supply
3. On your phone/laptop, **connect to Wi-Fi**: `NamasteRobot` / `namaste123`
4. Open a browser and navigate to: **`http://192.168.4.1`**
5. Press the **🙏 Namaste!** button — the robot will perform the gesture

---

## 7. 🎛️ Smooth Motion Tips & Optimization

### Tuning Parameters

| Parameter | Default | Effect if Increased | Effect if Decreased |
|---|---|---|---|
| `STEP_DELAY_MS` | `15ms` | Slower, smoother | Faster, jerkier |
| `NAMASTE_ANGLE` | `45°` | Larger gesture | Smaller gesture |
| `HOLD_MS` | `2000ms` | Longer hold | Shorter hold |
| `HOME_ANGLE` | `0°` | — | Adjust for arm rest position |

### Anti-Jitter Measures

```cpp
// If using ESP8266Servo library for better PWM timing:
#include <ESP8266Servo.h>  // Replace #include <Servo.h>

// Set PWM frequency explicitly (MG995 works at 50Hz):
servo1.setPeriodHertz(50);
servo2.setPeriodHertz(50);
```

### Additional Recommendations

> [!TIP]
> **Mechanical calibration**: Set `HOME_ANGLE` and `NAMASTE_ANGLE` based on actual arm positions — you may need values like `HOME_ANGLE = 90` and `NAMASTE_ANGLE = 135` depending on how your servos are mounted.

> [!TIP]
> **Detach servos when idle** to prevent buzzing/jitter when no movement is needed:
> ```cpp
> servo1.detach();  // Call after returning home
> servo2.detach();
> // Re-attach before next move: servo1.attach(SERVO1_PIN);
> ```

> [!TIP]
> **Independent arm movement**: To mirror arms (one swings left, other swings right), change servo2's direction:
> ```cpp
> servo2.write(180 - pos);  // Mirror servo 2
> ```

> [!WARNING]
> Avoid running servos at stall (forcing against a hard stop). Always add mechanical end-stops or limit angles in software.

---

## 8. 🔍 Troubleshooting

| Problem | Likely Cause | Fix |
|---|---|---|
| ESP8266 keeps resetting | Servo power surge | Add 1000µF cap; use dedicated PSU |
| Servos jitter at rest | PWM interference | Use `servo.detach()` when idle |
| Web page not loading | Wrong IP / not connected to AP | Ensure you're on `NamasteRobot` Wi-Fi; use `192.168.4.1` |
| Servo moves only one direction | Wrong home/target angle | Adjust `HOME_ANGLE` and `NAMASTE_ANGLE` constants |
| Arms don't sync | Steps loop is fast enough | Servos move simultaneously in the same loop — OK by design |
| "Gesture already running" message | Double-click on web button | `gestureRunning` flag prevents re-entry — wait and retry |

---

## 9. 📐 Component Summary

```
NodeMCU ESP8266
  ├── D1 (GPIO5) ──► Servo 1 Signal
  ├── D2 (GPIO4) ──► Servo 2 Signal
  └── GND ─────────► Common GND (shared with PSU GND)

External 5–6V 3A PSU
  ├── + ──► Servo 1 VCC + Servo 2 VCC
  └── – ──► Servo 1 GND + Servo 2 GND + NodeMCU GND

Decoupling Cap: 1000µF 16V across servo power rails
```

---

*Built for ESP8266 Arduino Core · MG995 @ 50Hz PWM · Web UI hosted locally on AP*
