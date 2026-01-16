#include <Arduino.h>
#include <NewPing.h>
#include "Config.h"

// -----------------------------
// Objects
// -----------------------------
NewPing ultrasonicSmall(ULTRASONIC_SMALL_TRIG, ULTRASONIC_SMALL_ECHO, MAX_DISTANCE);
NewPing ultrasonicRes(ULTRASONIC_RES_TRIG, ULTRASONIC_RES_ECHO, MAX_DISTANCE);

// -----------------------------
// State Variables
// -----------------------------
bool pouringActive = false;
bool transferInProgress = false;
bool doorOpenedSinceUnlock = false;
bool cycleActive = false;
bool collectorModeActive = false;
bool ledBlinkState = false;
unsigned long lastBlinkTime = 0;
const unsigned long blinkInterval = 500;
bool overflowActive = false;  // for LED lock state
bool globalOverflowDetected = false; // new global LED indicator flag
bool waitingForPump = false;
unsigned long ledFreezeUntil = 0;
bool technicianMode = false;
bool pythonReady = false;

// -----------------------------
// Forward Declarations
// -----------------------------
void lockDoor();
void lockDoor2();
void updateDoorIndicator();
void keepLedRed();
void forceRedWhileWaiting();

// -----------------------------
// Helper Logic
// -----------------------------
void keepLedRed() {
  if (waitingForPump || millis() < ledFreezeUntil) {
    digitalWrite(RED_LED, LOW);   // RED ON (Active Low logic usually implies LOW=ON for common anode, but code says LOW=ON)
    digitalWrite(GREEN_LED, HIGH); // GREEN OFF
  }
}

void forceRedWhileWaiting() {
  if (waitingForPump) {
    digitalWrite(RED_LED, LOW); // Force Red ON
    digitalWrite(GREEN_LED, HIGH);
  }
}

void lockDoor() {
  waitingForPump = false;
  digitalWrite(DOOR_LOCK, HIGH);
  digitalWrite(DOOR_LOCK_2, HIGH);
  digitalWrite(DOOR_LOCK_3, HIGH);
  digitalWrite(GREEN_LED, LOW);  // Green ON? Logic in original code for 'lockDoor' set Green LOW (ON) and Red HIGH (OFF)? 
  // CHECK: Original code: digitalWrite(GREEN_LED, LOW); digitalWrite(RED_LED, HIGH);
  // This implies Green is Active LOW.
  digitalWrite(GREEN_LED, LOW); 
  digitalWrite(RED_LED, HIGH);
}

void lockDoor2() {
  waitingForPump = true;         // Tell system we're waiting for pump
  transferInProgress = false;    // Ensure pump isn't active yet

  digitalWrite(DOOR_LOCK, HIGH);
  digitalWrite(DOOR_LOCK_2, HIGH);
  digitalWrite(DOOR_LOCK_3, HIGH);

  // 🔴 Force LED stay red (do not allow green)
  digitalWrite(RED_LED, LOW);   // Red ON
  digitalWrite(GREEN_LED, HIGH); // Green OFF

  Serial.println("doors_locked_waiting_for_pump");
}

void updateDoorIndicator() {
  if (cycleActive || collectorModeActive || waitingForPump) return;

  bool topDoorClosed   = (digitalRead(DOOR_SENSOR_TOP) == LOW);
  bool rightDoorClosed = (digitalRead(DOOR_SENSOR_GPIO2) == LOW);
  bool techDoorClosed  = (digitalRead(DOOR_SENSOR_GPIO3) == LOW);

  if (!topDoorClosed || !rightDoorClosed || !techDoorClosed) {
    digitalWrite(GREEN_LED, HIGH); // OFF
    digitalWrite(RED_LED, LOW);    // ON
  } 
  else {
    digitalWrite(GREEN_LED, LOW);  // ON
    digitalWrite(RED_LED, HIGH);   // OFF
  }
}

// -----------------------------
// Setup
// -----------------------------
void setup() {
  Serial.begin(9600);

  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(DOOR_LOCK, OUTPUT);
  pinMode(PUMP_RELAY, OUTPUT);
  pinMode(DOOR_SENSOR_TOP, INPUT_PULLUP);
  pinMode(DOOR_SENSOR_GPIO2, INPUT_PULLUP);
  pinMode(DOOR_SENSOR_GPIO3, INPUT_PULLUP);
  pinMode(PUMP_GPIO2, OUTPUT);
  pinMode(DOOR_LOCK_2, OUTPUT);
  pinMode(DOOR_LOCK_3, OUTPUT);

  // Normal LED logic (Active LOW assumptions based on code)
  digitalWrite(RED_LED, HIGH);   // Red OFF
  digitalWrite(GREEN_LED, LOW);  // Green ON (Code says "Red ON (standby)" in comments but sets HIGH. If LED is common anode, HIGH is OFF. If common cathode, HIGH is ON.
  // Original Comment: "Red ON (standby) -> digitalWrite(RED_LED, HIGH);" 
  // NOTE: Later in code, `digitalWrite(RED_LED, LOW)` is used for Red ON. 
  // I will follow the explicit code logic: Setup sets Red HIGH, Green LOW.
  
  digitalWrite(DOOR_LOCK, HIGH);   // Locked
  digitalWrite(PUMP_RELAY, LOW);
  digitalWrite(PUMP_GPIO2, LOW);
  digitalWrite(DOOR_LOCK_2, HIGH);
  digitalWrite(DOOR_LOCK_3, HIGH);

  Serial.println("=== GoHijau LEVEL_FINAL_COMBINED — Normal LED + Global Overflow ===");
  Serial.println("=== GoHijau LEVEL_FINAL_COMBINED — Waiting for Python Ready signal ===");
}

// -----------------------------
// Main Loop
// -----------------------------
void loop() {
  // 🧠 Wait until Python program tells Arduino it's ready
  if (!pythonReady) {
    digitalWrite(RED_LED, LOW);      // Keep red LED ON
    digitalWrite(GREEN_LED, HIGH);   // Keep green LED OFF
    delay(200);
    // Check if Python sends "PYTHON_READY"
    if (Serial.available()) {
      String cmd = Serial.readStringUntil('\n');
      cmd.trim();
      if (cmd == "PYTHON_READY") {
        pythonReady = true;
        Serial.println("PYTHON_READY_ACK");
        digitalWrite(RED_LED, LOW);
        digitalWrite(GREEN_LED, HIGH);
      }
    }
    return; // ⛔ Don't run any other code until Python is ready
  }
  
  // 1️⃣ Handle commands from Python
  while (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();

    // PRIORITY COMMAND: get_door_state
    if (command == "get_door_state") {
        int raw = digitalRead(DOOR_SENSOR_TOP);
        if (raw == LOW) Serial.println("door_closed");
        else Serial.println("door_opened");
        continue;
    }

    if (command == "LED_GREEN_ON") {
      digitalWrite(RED_LED, HIGH);
      digitalWrite(GREEN_LED, LOW);
      Serial.println("LED_GREEN_ON_ACK");
    }
    else if (command == "LED_GREEN_OFF") {
      digitalWrite(GREEN_LED, HIGH);
      Serial.println("LED_GREEN_OFF_ACK");
    }

    if (command == "unlock" || command == "unlock_left") {
      digitalWrite(DOOR_LOCK, LOW);
      digitalWrite(RED_LED, LOW);
      digitalWrite(GREEN_LED, HIGH);
      Serial.println("door_opened_left");
      pouringActive = true;
      doorOpenedSinceUnlock = false;
      cycleActive = true;
    }
    else if (command == "unlock_right") {
      digitalWrite(DOOR_LOCK_2, LOW);
      digitalWrite(RED_LED, LOW);
      digitalWrite(GREEN_LED, HIGH);
      Serial.println("door_opened_right");
      pouringActive = true;
      doorOpenedSinceUnlock = false;
      cycleActive = true;
    }
    else if (command == "unlock_tech") {
      digitalWrite(DOOR_LOCK_3, LOW);
      digitalWrite(RED_LED, LOW);
      digitalWrite(GREEN_LED, HIGH);
      Serial.println("door_opened_tech");
      technicianMode = true;
      doorOpenedSinceUnlock = false;
      cycleActive = true;
    }
    else if (command == "LOCK") {
      digitalWrite(PUMP_RELAY, LOW);
      digitalWrite(DOOR_LOCK, HIGH);
      digitalWrite(DOOR_LOCK_2, HIGH);
      digitalWrite(DOOR_LOCK_3, HIGH);
      digitalWrite(GREEN_LED, HIGH);
      digitalWrite(RED_LED, LOW);
      pouringActive = false;
      transferInProgress = false;
      cycleActive = false;
      technicianMode = false;
      Serial.println("doors_locked");
    }
    else if (command == "PIN25_ON") {
      digitalWrite(PUMP_GPIO2, HIGH);
      digitalWrite(DOOR_LOCK_2, LOW);
      collectorModeActive = true;
      Serial.println("✅ Pin 25 ON — Collector mode active, LEDs blinking");
    }
    else if (command == "excess_pump_start") {
      digitalWrite(PUMP_RELAY, HIGH);
      Serial.println("excess_pump_started");
    }
    else if (command == "excess_pump_stop") {
      digitalWrite(PUMP_RELAY, LOW);
      Serial.println("excess_pump_stoped");
    }
    else if (command == "COLLECTOR_DOOR_OFF") {
      digitalWrite(DOOR_LOCK_2, HIGH);
      Serial.println("DOOR OFF");
    }
    else if (command == "PIN25_OFF") {
      digitalWrite(PUMP_GPIO2, LOW);
      digitalWrite(DOOR_LOCK_2, HIGH);
      collectorModeActive = false;
      digitalWrite(RED_LED, LOW);
      digitalWrite(GREEN_LED, LOW);
      Serial.println("✅ Pin 25 OFF — Collector mode ended, LEDs stopped");
    }
    else if (command == "get_led_status") {
      if (digitalRead(RED_LED) == LOW && digitalRead(GREEN_LED) == HIGH)
        Serial.println("LED_RED_ON");
      else if (digitalRead(GREEN_LED) == LOW && digitalRead(RED_LED) == HIGH)
        Serial.println("LED_GREEN_ON");
      else
        Serial.println("LED_UNKNOWN");
    }
    else if (command.startsWith("weight:")) {
      if (transferInProgress) {
        float weight = command.substring(7).toFloat();
        if (weight <= FINAL_WEIGHT_THRESHOLD) {
          digitalWrite(PUMP_RELAY, LOW);
          Serial.println("transfer_done");
          transferInProgress = false;
          digitalWrite(GREEN_LED, LOW);
          digitalWrite(RED_LED, HIGH);
        }
      }
    }
  }

  if (technicianMode) {
    delay(100);
    return;
  }

  // 2️⃣ Always-on Ultrasonic Overflow Check
  static int overflowCount = 0;
  const int requiredSamples = 10;
  static bool collectorCheckPending = false;
  static unsigned long collectorStartTime = 0;

  float smallDist = ultrasonicSmall.ping_cm();
  float resDist   = ultrasonicRes.ping_cm();

  bool overflowNow = ((smallDist > 0 && smallDist <= SMALL_TANK_THRESHOLD) ||
                      (resDist > 0 && resDist <= RESERVOIR_HIGH_HIGH));

  if (overflowNow) {
    if (overflowCount < requiredSamples) overflowCount++;
  } else {
    if (overflowCount > 0) overflowCount--;
  }

  if (overflowCount >= requiredSamples) {
    globalOverflowDetected = true;
  }

  bool doorPriority = (pouringActive || cycleActive);
  if (doorPriority) {
    digitalWrite(RED_LED, LOW);   
    digitalWrite(GREEN_LED, HIGH);
  }

  bool collectorActive = (digitalRead(PUMP_GPIO2) == HIGH);
  if (collectorActive && !collectorCheckPending && globalOverflowDetected) {
    digitalWrite(RED_LED, HIGH);
    digitalWrite(GREEN_LED, LOW);
    collectorStartTime = millis();
    collectorCheckPending = true;
  }

  if (collectorActive && collectorCheckPending && millis() - collectorStartTime >= 5000UL) {
    collectorCheckPending = false;
    smallDist = ultrasonicSmall.ping_cm();
    resDist   = ultrasonicRes.ping_cm();
    bool stillOverflow = ((smallDist > 0 && smallDist <= SMALL_TANK_THRESHOLD) ||
                          (resDist > 0 && resDist <= RESERVOIR_HIGH_HIGH));
    if (stillOverflow) {
      globalOverflowDetected = true;
      digitalWrite(RED_LED, LOW);
      digitalWrite(GREEN_LED, HIGH);
    } else {
      globalOverflowDetected = false;
      overflowCount = 0;
      digitalWrite(RED_LED, HIGH);
      digitalWrite(GREEN_LED, LOW);
    }
  }

  if (!collectorActive) {
    collectorCheckPending = false;
  }

  if (!doorPriority) {
    if (globalOverflowDetected) {
      digitalWrite(RED_LED, LOW);
      digitalWrite(GREEN_LED, HIGH);
    } else {
      digitalWrite(RED_LED, HIGH);
      digitalWrite(GREEN_LED, LOW);
    }
  }

  // 3️⃣ Customer door logic
  if (pouringActive) {
    if (smallDist > 0 && smallDist <= SMALL_TANK_THRESHOLD) {
      Serial.println("overflow_small_tank");
      pouringActive = false;
      lockDoor();
    }
    if (resDist > 0) {
      if (resDist <= RESERVOIR_HIGH_HIGH) {
        Serial.println("overflow_res_high_high");
        pouringActive = false;
        lockDoor();
      } else if (resDist <= RESERVOIR_HIGH) {
        Serial.println("overflow_res_high");
      }
    }

    if (!doorOpenedSinceUnlock) {
      if (digitalRead(DOOR_SENSOR_TOP) == HIGH) {
        Serial.println("door_opened");
        doorOpenedSinceUnlock = true;
      }
    } 
    else if (!transferInProgress && digitalRead(DOOR_SENSOR_TOP) == LOW) {
      unsigned long doorCloseStart = millis();
      while (digitalRead(DOOR_SENSOR_TOP) == LOW) {
        if (millis() - doorCloseStart >= 4000) {
          Serial.println("door_closed");
          pouringActive = false;
          lockDoor2();
          waitingForPump = true;
          ledFreezeUntil = millis() + 3000;
          
          unsigned long waitStart = millis();
          const unsigned long maxWait = 10000; 
          
          bool pumpStarted = false;
          while (millis() - waitStart < maxWait) {
            if (Serial.available()) {
              String cmd = Serial.readStringUntil('\n');
              cmd.trim();
              if (cmd == "pump_now") {
                Serial.println("start_transfer");
                digitalWrite(PUMP_RELAY, HIGH);
                transferInProgress = true;
                waitingForPump = false;
                digitalWrite(GREEN_LED, HIGH);
                digitalWrite(RED_LED, LOW);
                pumpStarted = true;
                break;
              }
            }
            delay(50);
          }

          if (!pumpStarted) {
            Serial.println("⚠️ No pump_now received — auto-starting after timeout.");
            Serial.println("start_transfer");
            digitalWrite(PUMP_RELAY, HIGH);
            transferInProgress = true;
          }
          break;
        }
        delay(100);
      }
    }
  }

  // 🔁 LED blinking for collector mode
  if (collectorModeActive) {
    unsigned long currentTime = millis();
    if (currentTime - lastBlinkTime >= blinkInterval) {
      ledBlinkState = !ledBlinkState;
      digitalWrite(RED_LED, ledBlinkState);
      digitalWrite(GREEN_LED, ledBlinkState);
      lastBlinkTime = currentTime;
    }
  } else if (!globalOverflowDetected && !waitingForPump) {
    updateDoorIndicator();
  }
  
  keepLedRed();
  delay(100);
}