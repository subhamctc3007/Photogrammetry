#include <Arduino.h>
#include <AccelStepper.h>

// CNC Shield V3 pin mapping
#define X_STEP 2
#define X_DIR  5
#define Y_STEP 3
#define Y_DIR  6
#define EN_PIN 8          // Enable pin (LOW = enabled)

// Endstop for Y axis
#define Y_ENDSTOP_PIN 10  // limit switch pin

// Step calculation values (your setup)
const long steps36deg    = 80;           // 18 degrees
const long steps360deg   = 6400;          // 360*4 degrees
const long homeRotations = 3.5;           // after limit switch is hit
const long homeSteps     = homeRotations * steps360deg;
const long homingSearchSteps = steps360deg * 50; // big move towards endstop

AccelStepper stepperX(AccelStepper::DRIVER, X_STEP, X_DIR);
AccelStepper stepperY(AccelStepper::DRIVER, Y_STEP, Y_DIR);

bool reachedHome   = false;
bool startRequested = false;
bool homeRequested  = false;

// ----------------- SERIAL COMMAND HANDLER -----------------
void handleSerialCommands() {
  while (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd == "START") {
      startRequested = true;
      Serial.println("START_RECEIVED");
    } else if (cmd == "HOME") {
      homeRequested = true;
      Serial.println("HOME_REQUESTED");
    }
  }
}

// ----------------- Y MOVE WITH ENDSTOP + HOMING -----------------
void moveYWithEndstop(long stepsToMove) {
  long startPos = stepperY.currentPosition();
  long targetY  = startPos + stepsToMove;
  int direction = (stepsToMove >= 0) ? 1 : -1;

  stepperY.moveTo(targetY);

  while (stepperY.distanceToGo() != 0) {
    // Limit switch check (active LOW)
    if (digitalRead(Y_ENDSTOP_PIN) == LOW) {
      Serial.println("Y_ENDSTOP_HIT");

      // Stop both motors gracefully
      stepperY.stop();
      stepperX.stop();
      while (stepperY.isRunning() || stepperX.isRunning()) {
        stepperY.run();
        stepperX.run();
      }

      // Reverse direction and move 12 full rotations away from the switch
      long homeTarget = stepperY.currentPosition() - direction * homeSteps;
      stepperY.moveTo(homeTarget);
      while (stepperY.distanceToGo() != 0) {
        stepperY.run();
      }

      Serial.println("Reached Home");
      reachedHome = true;
      digitalWrite(EN_PIN, HIGH);  // disable drivers

      return;  // abort original move
    }

    stepperY.run();
  }
}

// ----------------- SETUP -----------------
void setup() {
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, LOW); // enable drivers

  pinMode(Y_ENDSTOP_PIN, INPUT_PULLUP);

  stepperX.setMaxSpeed(1000);
  stepperX.setAcceleration(500);

  stepperY.setMaxSpeed(1000);
  stepperY.setAcceleration(500);

  Serial.begin(115200);
  while (!Serial) { ; }

  Serial.println("READY");  // optional: Python can wait for this
}

// ----------------- MAIN LOOP -----------------
void loop() {
  // always check serial for commands
  handleSerialCommands();

  // If we've already homed, do nothing forever
  if (reachedHome) {
    return;
  }

  // If Python requested HOME (e.g., on KeyboardInterrupt)
  if (homeRequested) {
    // Move Y "upwards" toward the limit switch with a big move
    // Direction: positive steps; if it's wrong, flip Y_DIR wires or use negative.
    moveYWithEndstop(homingSearchSteps);
    homeRequested = false;
    return;
  }

  // Wait until Python sends START
  if (!startRequested) {
    return;
  }

  // ------ Normal operation ------
  // Motor X: 20 × 18° moves, each time sending "Click"
  for (int i = 0; i < 20; i++) {
    long targetX = stepperX.currentPosition() + steps36deg;
    stepperX.runToNewPosition(targetX);
    Serial.println("Click");
    delay(1000);
  }

  // Motor Y: 360° rotation, but may trigger endstop/homing
  moveYWithEndstop(steps360deg);

  delay(1000);
}