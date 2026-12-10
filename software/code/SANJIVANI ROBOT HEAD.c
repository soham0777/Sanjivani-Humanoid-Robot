/*
  🤖 SANJIVANI ROBOT HEAD - FINAL WORKING VERSION
  🔧 CORRECTED FOR 4 SERVOS ONLY + PROPER JAW CONTROL
  Servos: Eye UD, Eye LR, Jaw, Head
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>

// ============ WIFI CONFIGURATION ============
const char* ssid = "soham-HP-EliteBook-x360-1030-G3";
const char* password = "robot1234";

// ============ SERVO PIN CONFIGURATION (4 SERVOS ONLY) ============
#define PIN_SERVO_EYE_UD    12   // Eye Up-Down
#define PIN_SERVO_EYE_LR    13   // Eye Left-Right  
#define PIN_SERVO_JAW       33   // Jaw movement - FIXED CONTINUOUS ROTATION
#define PIN_SERVO_HEAD      32   // Head rotation (yaw)

// ============ POWER MANAGEMENT ============
#define POWER_BOOST_PIN     25   // Power boost control
#define CURRENT_MONITOR     34   // Analog current sensor

// ============ SERVO OBJECTS (4 SERVOS ONLY) ============
Servo servoEyeUD;
Servo servoEyeLR; 
Servo servoJaw;
Servo servoHead;

WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

// ============ SERVO POSITION TRACKING ============
struct ServoState {
  float current;    // Current position (with smoothing)
  float target;     // Target position
  int minLimit;     // Minimum safe angle
  int maxLimit;     // Maximum safe angle
  int maxDelta;     // Maximum change per step (for safety)
  String name;      // Servo identifier
};

// CORRECTED servo configuration for 4 servos only
ServoState servos[] = {
  {90, 90, 30, 150, 5, "Eye UD"},      // Eye Up-Down
  {90, 90, 20, 160, 5, "Eye LR"},      // Eye Left-Right
  {90, 90, 60, 120, 8, "Jaw"},         // Jaw - LIMITED RANGE for continuous rotation
  {90, 90, 15, 165, 4, "Head"}         // Head Yaw
};

enum ServoIndex {
  EYE_UD = 0,
  EYE_LR,
  JAW,
  HEAD,
  SERVO_COUNT  // Now only 4 servos
};

// ============ POWER MANAGEMENT ============
bool powerBoostEnabled = true;
float currentDraw = 0.0;
unsigned long lastPowerCheck = 0;
const float CURRENT_THRESHOLD = 2.0;
const float CRITICAL_CURRENT = 2.5;
bool movementLimited = false;

// ============ MOTION CONTROL ============
const float SMOOTHING_FACTOR = 0.4;
const unsigned long MOVEMENT_INTERVAL = 16;
unsigned long lastMovementTime = 0;
unsigned long lastStatusBroadcast = 0;
const unsigned long STATUS_BROADCAST_INTERVAL = 500;

// ============ SERVO POWER CONFIGURATION ============
const int ABSOLUTE_MIN_PULSE = 500;
const int ABSOLUTE_MAX_PULSE = 2500;

// ============ CURRENT SENSOR CALIBRATION ============
const float CURRENT_SENSOR_SCALE = 0.0264;
const int CURRENT_SENSOR_OFFSET = 1850;
const int NUM_CURRENT_SAMPLES = 10;

// ============ JAW CONTROL VARIABLES ============
bool jawMoving = false;
unsigned long jawStopTime = 0;
const unsigned long JAW_MOVEMENT_TIME = 300; // ms to move jaw

// ============ FUNCTION DECLARATIONS ============
void enableMaxPower();
void setupServos();
void updateServoPositions(bool immediate = false);
void setTargetPosition(int servoIndex, int angle);
void centerAllServos();
void setExpression(String expression);
void handleMove(String part, int angle);
void sendStatus();
void checkPowerConsumption();
float readCurrentSensor();
void applyTorqueBoost();
void handleWebSocketMessage(char* message);
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);
void handleMoveEndpoint();
void handleExpressionEndpoint();
void handlePowerTest();
void handleTorqueBoost();
void handleTestAll();
void handleStatusEndpoint();
void handleRoot();
void handleNotFound();
void controlJawServo(int angle); // SPECIAL FUNCTION FOR JAW
void holdMotion(unsigned long ms);

// ============ SPECIAL JAW CONTROL FUNCTION ============
void controlJawServo(int angle) {
  Serial.println("🦷 Controlling JAW servo: " + String(angle) + "°");
  
  // For continuous rotation servos used as jaw:
  // 90 = stop, <90 = rotate one direction, >90 = rotate other direction
  // But we'll treat it as a positional servo with limited range
  
  int constrainedAngle = constrain(angle, servos[JAW].minLimit, servos[JAW].maxLimit);
  servoJaw.write(constrainedAngle);
  
  // If this is a continuous rotation servo, we need to stop it after movement
  if (constrainedAngle != 90) {
    jawMoving = true;
    jawStopTime = millis() + JAW_MOVEMENT_TIME;
  }
}

// ============ CURRENT SENSOR READING ============
float readCurrentSensor() {
  long sum = 0;
  
  for (int i = 0; i < NUM_CURRENT_SAMPLES; i++) {
    sum += analogRead(CURRENT_MONITOR);
    delay(2);
  }
  
  int averageValue = sum / NUM_CURRENT_SAMPLES;
  float current = (averageValue - CURRENT_SENSOR_OFFSET) * CURRENT_SENSOR_SCALE;
  
  if (current < 0) current = 0;
  
  return current;
}

// ============ POWER ENABLER ============
void enableMaxPower() {
  Serial.println("💪 ENABLING MAXIMUM SERVO POWER...");
  
  pinMode(POWER_BOOST_PIN, OUTPUT);
  digitalWrite(POWER_BOOST_PIN, HIGH);
  
  pinMode(CURRENT_MONITOR, INPUT);
  
  Serial.println("✅ MAXIMUM POWER MODE ACTIVATED!");
}

// ============ SERVO SETUP ============
void setupServos() {
  Serial.println("💪 Initializing 4 SERVOS with MAXIMUM TORQUE...");
  
  enableMaxPower();
  
  // Allow allocation of all timers
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  // Set servo frequency
  servoEyeUD.setPeriodHertz(50);
  servoEyeLR.setPeriodHertz(50);
  servoJaw.setPeriodHertz(50);
  servoHead.setPeriodHertz(50);

  // Attach servos with proper pulse range
  Serial.println("🔧 Attaching 4 servos...");
  
  servoEyeUD.attach(PIN_SERVO_EYE_UD, ABSOLUTE_MIN_PULSE, ABSOLUTE_MAX_PULSE);
  servoEyeLR.attach(PIN_SERVO_EYE_LR, ABSOLUTE_MIN_PULSE, ABSOLUTE_MAX_PULSE);
  servoJaw.attach(PIN_SERVO_JAW, ABSOLUTE_MIN_PULSE, ABSOLUTE_MAX_PULSE);
  servoHead.attach(PIN_SERVO_HEAD, ABSOLUTE_MIN_PULSE, ABSOLUTE_MAX_PULSE);

  // Apply initial torque boost
  applyTorqueBoost();
  
  // Center all servos
  centerAllServos();
  
  Serial.println("✅ All 4 servos initialized!");
}

// ============ TORQUE BOOST FUNCTION ============
void applyTorqueBoost() {
  Serial.println("⚡ Applying torque boost to all servos...");
  
  // Briefly move all servos to build torque
  int boostPositions[] = {85, 95, 85, 95};
  
  servoEyeUD.write(boostPositions[0]);
  delay(50);
  servoEyeLR.write(boostPositions[1]);
  delay(50);
  servoJaw.write(boostPositions[2]);
  delay(50);
  servoHead.write(boostPositions[3]);
  delay(100);
  
  // Return to center
  centerAllServos();
  
  Serial.println("✅ Torque boost applied!");
}

// ============ POWER CONSUMPTION MONITORING ============
void checkPowerConsumption() {
  if (millis() - lastPowerCheck > 1000) {
    currentDraw = readCurrentSensor();
    
    Serial.print("🔋 Current Draw: ");
    Serial.print(currentDraw);
    Serial.println("A");
    
    if (currentDraw > CRITICAL_CURRENT) {
      // Freeze even if the 2.0 A stage already set movementLimited: current usually passes 2.0 A on its way to 2.5 A
      Serial.println("🚨 CRITICAL CURRENT: " + String(currentDraw) + "A - STOPPING MOVEMENT!");
      movementLimited = true;
      for (int i = 0; i < SERVO_COUNT; i++) {
        servos[i].target = servos[i].current;
      }
    } 
    else if (currentDraw > CURRENT_THRESHOLD) {
      if (!movementLimited) {
        Serial.println("⚠️  HIGH CURRENT: " + String(currentDraw) + "A - REDUCING SPEED");
        movementLimited = true;
      }
    } 
    else {
      if (movementLimited) {
        Serial.println("✅ Current normal: " + String(currentDraw) + "A - FULL POWER RESTORED");
        movementLimited = false;
      }
    }
    
    lastPowerCheck = millis();
  }
}

// ============ WAIT WHILE THE SERVOS KEEP MOVING ============
// delay() alone froze the smoothing loop, so test routines only ever moved the jaw
void holdMotion(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    updateServoPositions();
    checkPowerConsumption();
    delay(MOVEMENT_INTERVAL);
  }
}

// ============ SERVO POSITION UPDATER ============
void updateServoPositions(bool immediate) {
  // Stop jaw if movement time elapsed
  if (jawMoving && millis() > jawStopTime) {
    servoJaw.write(90); // Stop continuous rotation servo
    jawMoving = false;
    servos[JAW].current = 90;
    servos[JAW].target = 90;
  }
  
  for (int i = 0; i < SERVO_COUNT; i++) {
    if (i == JAW && jawMoving) {
      // Don't update jaw position while it's moving (continuous rotation)
      continue;
    }
    
    if (immediate) {
      servos[i].current = servos[i].target;
    } else {
      float delta = servos[i].target - servos[i].current;
      
      if (i == HEAD && movementLimited) {
        float maxDelta = servos[i].maxDelta / 3.0;
        delta = constrain(delta, -maxDelta, maxDelta);
      }
      else if (i == HEAD) {
        float maxDelta = servos[i].maxDelta;
        delta = constrain(delta, -maxDelta, maxDelta);
      }
      
      servos[i].current += delta * SMOOTHING_FACTOR;
    }
  }
  
  // Write to servos (except jaw when moving)
  servoEyeUD.write((int)servos[EYE_UD].current);
  servoEyeLR.write((int)servos[EYE_LR].current);
  
  if (!jawMoving) {
    servoJaw.write((int)servos[JAW].current);
  }
  
  servoHead.write((int)servos[HEAD].current);
}

// ============ SAFE TARGET POSITION SETTER ============
void setTargetPosition(int servoIndex, int angle) {
  if (servoIndex < 0 || servoIndex >= SERVO_COUNT) return;
  
  int constrainedAngle = constrain(angle, servos[servoIndex].minLimit, servos[servoIndex].maxLimit);
  servos[servoIndex].target = constrainedAngle;
  
  // Special handling for jaw
  if (servoIndex == JAW) {
    controlJawServo(constrainedAngle);
  }
  
  Serial.println("🎯 " + servos[servoIndex].name + " → " + String(constrainedAngle) + "°");
}

// ============ SERVO CENTERING ============
void centerAllServos() {
  Serial.println("🎯 Centering all servos...");
  
  for (int i = 0; i < SERVO_COUNT; i++) {
    setTargetPosition(i, 90);
  }
  
  updateServoPositions(true);
  delay(200);
  
  Serial.println("✅ All servos centered!");
}

// ============ EXPRESSION PRESETS (4 SERVOS ONLY) ============
void setExpression(String expression) {
  Serial.println("🎭 Setting expression: " + expression);
  
  if (expression == "happy") {
    setTargetPosition(HEAD, 80);
    setTargetPosition(EYE_UD, 70);
    setTargetPosition(JAW, 100);
  }
  else if (expression == "surprised") {
    setTargetPosition(HEAD, 90);
    setTargetPosition(EYE_UD, 35);
    setTargetPosition(JAW, 120);
  }
  else if (expression == "sad") {
    setTargetPosition(HEAD, 105);
    setTargetPosition(EYE_UD, 130);
    setTargetPosition(JAW, 80);
  }
  else if (expression == "angry") {
    setTargetPosition(HEAD, 70);
    setTargetPosition(EYE_UD, 45);
    setTargetPosition(JAW, 70);
  }
  else if (expression == "thinking") {
    setTargetPosition(HEAD, 75);
    setTargetPosition(EYE_UD, 55);
    setTargetPosition(EYE_LR, 65);
    setTargetPosition(JAW, 100);
  }
  else if (expression == "power_test") {
    Serial.println("⚡ POWER TEST - MAXIMUM MOVEMENT!");
    
    setTargetPosition(HEAD, servos[HEAD].minLimit);
    setTargetPosition(JAW, servos[JAW].minLimit);
    holdMotion(1000);
    
    setTargetPosition(HEAD, servos[HEAD].maxLimit);
    setTargetPosition(JAW, servos[JAW].maxLimit);
    holdMotion(1000);
    
    centerAllServos();
  }
  else if (expression == "neutral") {
    centerAllServos();
  }
  else {
    Serial.println("❌ Unknown expression: " + expression);
  }
}

// ============ MOVEMENT HANDLER ============
void handleMove(String part, int angle) {
  if (part == "eye_ud") {
    setTargetPosition(EYE_UD, angle);
  }
  else if (part == "eye_lr") {
    setTargetPosition(EYE_LR, angle);
  }
  else if (part == "jaw") {
    setTargetPosition(JAW, angle);
  }
  else if (part == "head") {
    setTargetPosition(HEAD, angle);
  }
  else {
    Serial.println("❌ Unknown servo part: " + part);
  }
}

// ============ WEB SOCKET HANDLING ============
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  switch(type) {
    case WStype_DISCONNECTED:
      Serial.printf("[%u] Disconnected!\n", num);
      break;
    case WStype_CONNECTED:
      {
        IPAddress ip = webSocket.remoteIP(num);
        Serial.printf("[%u] Connected from %d.%d.%d.%d\n", num, ip[0], ip[1], ip[2], ip[3]);
        sendStatus();
      }
      break;
    case WStype_TEXT:
      {
        Serial.printf("[%u] Received text: %s\n", num, payload);
        handleWebSocketMessage((char*)payload);
      }
      break;
  }
}

void handleWebSocketMessage(char* message) {
  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, message);
  
  if (error) {
    Serial.print("❌ JSON deserialize failed: ");
    Serial.println(error.c_str());
    return;
  }
  
  String command = doc["command"];
  
  if (command == "move") {
    String part = doc["part"];
    int angle = doc["angle"];
    handleMove(part, angle);
  }
  else if (command == "expression") {
    String expression = doc["expression"];
    setExpression(expression);
  }
  else if (command == "center") {
    centerAllServos();
  }
  else if (command == "power_boost") {
    powerBoostEnabled = doc["enable"];
    digitalWrite(POWER_BOOST_PIN, powerBoostEnabled ? HIGH : LOW);
    Serial.println(powerBoostEnabled ? "⚡ POWER BOOST ENABLED" : "🔋 POWER BOOST DISABLED");
  }
  
  sendStatus();
}

void sendStatus() {
  StaticJsonDocument<512> doc;
  doc["type"] = "status";
  doc["power"]["boost_enabled"] = powerBoostEnabled;
  doc["power"]["current_draw"] = currentDraw;
  doc["power"]["movement_limited"] = movementLimited;
  
  JsonObject servosObj = doc.createNestedObject("servos");
  servosObj["eye_ud"] = (int)servos[EYE_UD].current;
  servosObj["eye_lr"] = (int)servos[EYE_LR].current;
  servosObj["jaw"] = (int)servos[JAW].current;
  servosObj["head"] = (int)servos[HEAD].current;
  
  String output;
  serializeJson(doc, output);
  webSocket.broadcastTXT(output);
}

// ============ API ROUTES ============
void handleMoveEndpoint() {
  String part = server.arg("part");
  int angle = server.arg("angle").toInt();
  
  Serial.println("🔄 Move request - Part: " + part + ", Angle: " + String(angle));
  handleMove(part, angle);
  
  server.send(200, "application/json", "{\"status\":\"ok\",\"part\":\"" + part + "\",\"angle\":" + String(angle) + "}");
  sendStatus();
}

void handleExpressionEndpoint() {
  String expression = server.arg("name");
  
  Serial.println("🎭 Expression request: " + expression);
  setExpression(expression);
  
  server.send(200, "application/json", "{\"status\":\"ok\",\"expression\":\"" + expression + "\"}");
  sendStatus();
}

void handlePowerTest() {
  Serial.println("⚡ Starting POWER TEST sequence...");
  
  setExpression("power_test");
  
  server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Power test completed!\"}");
  sendStatus();
}

void handleTorqueBoost() {
  Serial.println("💪 Applying TORQUE BOOST...");
  
  applyTorqueBoost();
  
  server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Torque boost applied!\"}");
  sendStatus();
}

void handleTestAll() {
  Serial.println("🧪 Testing all 4 servos...");
  
  setExpression("surprised");
  holdMotion(1500);
  
  setExpression("sad");
  holdMotion(1500);
  
  setExpression("angry");
  holdMotion(1500);
  
  setExpression("happy");
  holdMotion(1500);
  
  // Test individual servos through full range
  handleMove("head", servos[HEAD].minLimit);
  holdMotion(800);
  handleMove("head", servos[HEAD].maxLimit);
  holdMotion(800);
  
  handleMove("jaw", servos[JAW].minLimit);
  holdMotion(500);
  handleMove("jaw", servos[JAW].maxLimit);
  holdMotion(500);
  
  setExpression("neutral");
  
  server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"All 4 servos tested!\"}");
  sendStatus();
}

void handleStatusEndpoint() {
  String status = "{";
  status += "\"status\":\"ready\",";
  status += "\"power\":{\"boost\":" + String(powerBoostEnabled ? "true" : "false") + 
            ",\"current\":" + String(currentDraw, 2) + 
            ",\"limited\":" + String(movementLimited ? "true" : "false") + "},";
  status += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  status += "\"servos\":{";
  status += "\"eye_ud\":" + String((int)servos[EYE_UD].current) + ",";
  status += "\"eye_lr\":" + String((int)servos[EYE_LR].current) + ",";
  status += "\"jaw\":" + String((int)servos[JAW].current) + ",";
  status += "\"head\":" + String((int)servos[HEAD].current);
  status += "}}";
  
  server.send(200, "application/json", status);
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>🤖 Sanjivani Robot - 4 SERVOS WORKING</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial; margin: 20px; background: #1a1a1a; color: white; }
        .container { max-width: 1000px; margin: 0 auto; background: #2d2d2d; padding: 20px; border-radius: 15px; }
        .status { background: #4CAF50; color: white; padding: 10px; border-radius: 5px; margin-bottom: 20px; }
        .power-status { background: #FF9800; padding: 10px; border-radius: 5px; margin: 10px 0; }
        .warning { background: #f44336; padding: 10px; border-radius: 5px; margin: 10px 0; }
        .btn { background: #2196F3; color: white; border: none; padding: 12px 18px; margin: 5px; border-radius: 8px; cursor: pointer; font-size: 14px; font-weight: bold; }
        .btn:hover { background: #1976D2; transform: scale(1.05); }
        .test-btn { background: #FF9800; }
        .power-btn { background: #F44336; }
        .torque-btn { background: #9C27B0; }
        .control-panel { display: grid; grid-template-columns: repeat(2, 1fr); gap: 20px; }
        .servo-control { margin: 10px 0; }
        .servo-value { font-weight: bold; color: #4CAF50; }
        .current-display { font-size: 18px; font-weight: bold; margin: 10px 0; }
    </style>
</head>
<body>
    <div class="container">
        <h1>🤖 Sanjivani Robot - 4 SERVOS WORKING</h1>
        <div class="status" id="status">Connecting...</div>
        <div class="power-status" id="powerStatus">Power: Monitoring...</div>
        <div class="warning" id="warningStatus" style="display:none;">⚠️ HIGH CURRENT - Movement Limited</div>
        
        <div class="current-display" id="currentDisplay">Current: -- A</div>
        
        <div class="control-panel">
            <div>
                <h2>🎭 EXPRESSIONS</h2>
                <button class="btn" onclick="sendExpression('happy')">😊 Happy</button>
                <button class="btn" onclick="sendExpression('surprised')">😲 Surprised</button>
                <button class="btn" onclick="sendExpression('sad')">😢 Sad</button>
                <button class="btn" onclick="sendExpression('angry')">😠 Angry</button>
                <button class="btn" onclick="sendExpression('thinking')">🤔 Thinking</button>
                <button class="btn" onclick="sendExpression('neutral')">🎯 Center</button>
                
                <h2>⚡ POWER CONTROL</h2>
                <button class="btn power-btn" onclick="togglePowerBoost()">🔋 Toggle Power Boost</button>
                <button class="btn torque-btn" onclick="torqueBoost()">💪 Torque Boost</button>
                <button class="btn test-btn" onclick="powerTest()">⚡ Power Test</button>
            </div>
            
            <div>
                <h2>🔧 SERVO TESTING</h2>
                <button class="btn test-btn" onclick="testAll()">🧪 Test All Servos</button>
                
                <h3>📊 REAL-TIME STATUS</h3>
                <div id="servoStatus">Loading servo positions...</div>
                
                <h3>🎛️ MANUAL CONTROL</h3>
                <div class="servo-control">
                    <button class="btn" onclick="moveServo('head', 70)">Head Left</button>
                    <button class="btn" onclick="moveServo('head', 110)">Head Right</button>
                </div>
                <div class="servo-control">
                    <button class="btn" onclick="moveServo('jaw', 70)">Jaw Close</button>
                    <button class="btn" onclick="moveServo('jaw', 110)">Jaw Open</button>
                </div>
                <div class="servo-control">
                    <button class="btn" onclick="moveServo('eye_ud', 50)">Look Down</button>
                    <button class="btn" onclick="moveServo('eye_ud', 130)">Look Up</button>
                </div>
            </div>
        </div>
    </div>

    <script>
        var websocket;
        var powerBoost = true;
        
        function initWebSocket() {
            websocket = new WebSocket('ws://' + window.location.hostname + ':81/');
            
            websocket.onopen = function(evt) { 
                console.log('WebSocket connected');
                document.getElementById('status').innerHTML = '🔗 WebSocket Connected - 4 SERVOS WORKING';
            };
            
            websocket.onclose = function(evt) { 
                console.log('WebSocket disconnected');
                document.getElementById('status').innerHTML = '❌ WebSocket Disconnected - Reconnecting...';
                setTimeout(initWebSocket, 2000);
            };
            
            websocket.onmessage = function(evt) {
                var data = JSON.parse(evt.data);
                if (data.type === 'status') {
                    updateServoStatus(data.servos);
                    updatePowerStatus(data.power);
                }
            };
            
            websocket.onerror = function(evt) {
                console.error('WebSocket error:', evt);
            };
        }
        
        function sendExpression(expr) {
            var msg = {
                command: 'expression',
                expression: expr
            };
            websocket.send(JSON.stringify(msg));
        }
        
        function moveServo(part, angle) {
            var msg = {
                command: 'move',
                part: part,
                angle: angle
            };
            websocket.send(JSON.stringify(msg));
        }
        
        function togglePowerBoost() {
            powerBoost = !powerBoost;
            var msg = {
                command: 'power_boost',
                enable: powerBoost
            };
            websocket.send(JSON.stringify(msg));
        }
        
        function torqueBoost() {
            fetch('/torqueboost')
                .then(r => r.json())
                .then(data => console.log('Torque boost:', data));
        }
        
        function powerTest() {
            fetch('/powertest')
                .then(r => r.json())
                .then(data => console.log('Power test:', data));
        }
        
        function testAll() {
            fetch('/testall')
                .then(r => r.json())
                .then(data => console.log('Test result:', data));
        }
        
        function updateServoStatus(servos) {
            var status = '';
            for (var servo in servos) {
                status += '<strong>' + servo + ':</strong> <span class="servo-value">' + servos[servo] + '°</span><br>';
            }
            document.getElementById('servoStatus').innerHTML = status;
        }
        
        function updatePowerStatus(power) {
            var status = 'Power Boost: ' + (power.boost_enabled ? '🔋 ENABLED' : '🔌 DISABLED');
            status += ' | Current: ' + power.current_draw.toFixed(2) + 'A';
            if (power.movement_limited) {
                status += ' | ⚠️ MOVEMENT LIMITED';
                document.getElementById('warningStatus').style.display = 'block';
            } else {
                document.getElementById('warningStatus').style.display = 'none';
            }
            document.getElementById('powerStatus').innerHTML = status;
            document.getElementById('currentDisplay').innerHTML = 'Current: ' + power.current_draw.toFixed(2) + ' A';
        }
        
        // Initialize
        window.onload = initWebSocket;
    </script>
</body>
</html>
  )rawliteral";
  
  server.send(200, "text/html", html);
}

void handleNotFound() {
  server.send(404, "text/plain", "404: Not Found");
}

// ============ SETUP ============
void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n🤖 SANJIVANI ROBOT HEAD - 4 SERVOS WORKING 🤖");
  Serial.println("🔧 CORRECTED JAW CONTROL + 4 SERVOS ONLY");
  
  // Initialize servos
  setupServos();
  
  // Connect to WiFi
  Serial.println("📡 Connecting to WiFi: " + String(ssid));
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  unsigned long startTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startTime < 20000) {
    delay(500);
    Serial.print(".");
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi CONNECTED!");
    Serial.println("📡 IP Address: " + WiFi.localIP().toString());
  } else {
    Serial.println("\n❌ WiFi FAILED! Starting Access Point...");
    
    const char* ap_ssid = "Sanjivani-Robot-4SERVOS";
    const char* ap_password = "12345678";
    
    WiFi.softAP(ap_ssid, ap_password);
    Serial.println("📶 Access Point: " + String(ap_ssid));
    Serial.println("🔑 Password: " + String(ap_password));
    Serial.println("🌐 AP IP: " + WiFi.softAPIP().toString());
  }
  
  // Setup API routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/move", HTTP_GET, handleMoveEndpoint);
  server.on("/expression", HTTP_GET, handleExpressionEndpoint);
  server.on("/testall", HTTP_GET, handleTestAll);
  server.on("/powertest", HTTP_GET, handlePowerTest);
  server.on("/torqueboost", HTTP_GET, handleTorqueBoost);
  server.on("/status", HTTP_GET, handleStatusEndpoint);
  server.onNotFound(handleNotFound);
  
  server.begin();
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
  
  Serial.println("✅ HTTP server started on port 80");
  Serial.println("✅ WebSocket server started on port 81");
  Serial.println("🎯 Ready for commands - 4 SERVOS WORKING!");
}

// ============ MAIN LOOP ============
void loop() {
  server.handleClient();
  webSocket.loop();
  
  // Smooth movement update
  if (millis() - lastMovementTime >= MOVEMENT_INTERVAL) {
    updateServoPositions();
    lastMovementTime = millis();
    
    // Check power consumption
    checkPowerConsumption();
    
    // Send status update periodically
    if (millis() - lastStatusBroadcast >= STATUS_BROADCAST_INTERVAL) {
      sendStatus();
      lastStatusBroadcast = millis();
    }
  }
  
  delay(5);
}
