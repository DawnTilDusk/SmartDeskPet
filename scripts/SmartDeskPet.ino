/*
 * Smart Desk Pet - Non-blocking Architecture
 * 
 * This project demonstrates how to control multiple servos, an OLED display,
 * and an ultrasonic sensor simultaneously using a non-blocking (state machine) approach.
 * 
 * Hardware Connections:
 * - Servos: Pins 5, 6, 7, 8 (Legs), 4 (Tail)
 * - OLED: I2C (SDA -> A4, SCL -> A5 on Nano)
 * - HC-SR04: Trig -> 9, Echo -> 10 (Adjust as needed)
 */

#include <Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==========================================
// Configuration & Constants
// ==========================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define SCREEN_ADDRESS 0x3C

// Pin Definitions
const int PIN_SERVO_LF = 6; // Left Front
const int PIN_SERVO_RF = 5; // Right Front
const int PIN_SERVO_LB = 8; // Left Back
const int PIN_SERVO_RB = 7; // Right Back
const int PIN_SERVO_TAIL = 4; // Tail

const int PIN_TRIG = 9;
const int PIN_ECHO = 10;

// Servo Calibration (From your legs_move.ino)
const int MID_POS[] = {85, 80, 105, 100, 90}; // LF, RF, LB, RB, TAIL
// Map your servo indices: 0->LF, 1->RF, 2->LB, 3->RB, 4->Tail

// Global Display Object
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ==========================================
// Class: AsyncServo
// Handles smooth servo movement without blocking
// ==========================================
class AsyncServo {
  private:
    Servo _servo;
    int _pin;
    float _currentAngle;
    int _targetAngle;
    unsigned long _lastUpdate;
    int _updateInterval; // Time in ms between steps (controls speed)
    int _stepSize;       // Degrees to move per step

  public:
    AsyncServo() {
      _currentAngle = 90;
      _targetAngle = 90;
      _lastUpdate = 0;
      _updateInterval = 15; // Default speed
      _stepSize = 1;
    }

    void attach(int pin, int startAngle) {
      _pin = pin;
      _servo.attach(_pin);
      _currentAngle = startAngle;
      _targetAngle = startAngle;
      _servo.write(startAngle);
    }

    // Set a new target position and speed
    // speed: lower is faster (delay between steps in ms)
    void move(int target, int speed = 15) {
      _targetAngle = target;
      _updateInterval = speed;
    }

    // Call this in void loop()
    void update(unsigned long currentMillis) {
      if (currentMillis - _lastUpdate >= _updateInterval) {
        _lastUpdate = currentMillis;

        if (_currentAngle < _targetAngle) {
          _currentAngle += _stepSize;
          if (_currentAngle > _targetAngle) _currentAngle = _targetAngle;
          _servo.write((int)_currentAngle);
        } 
        else if (_currentAngle > _targetAngle) {
          _currentAngle -= _stepSize;
          if (_currentAngle < _targetAngle) _currentAngle = _targetAngle;
          _servo.write((int)_currentAngle);
        }
      }
    }
    
    bool isMoving() {
      return (int)_currentAngle != _targetAngle;
    }
};

// ==========================================
// Class: EyeController
// Handles OLED eye animations (Non-blocking)
// ==========================================
class EyeController {
  private:
    int _refWidth = 40;
    int _refHeight = 40;
    int _spacing = 10;
    int _radius = 10;
    
    // Eye state variables
    int _currentHeight;
    int _currentWidth; // Added for Scared/Happy animations
    float _currentOffsetX = 0;
    float _targetOffsetX = 0;
    unsigned long _lastUpdate;
    unsigned long _nextBlinkTime;
    unsigned long _lastMoveTime;
    
    // Animation State Machine
    enum EyeState {
      IDLE,
      BLINK_CLOSING,
      BLINK_CLOSED,
      BLINK_OPENING,
      SLEEPING,
      HAPPY,
      SCARED,
      WAKEUP,
      LOOK_LEFT,
      LOOK_RIGHT
    };
    
    EyeState _state;
    int _animStep; // Tracks animation progress frame by frame
    
  public:
    EyeController() {
      _currentHeight = _refHeight;
      _currentWidth = _refWidth;
      _currentOffsetX = 0;
      _targetOffsetX = 0;
      _state = IDLE;
      _lastUpdate = 0;
      _nextBlinkTime = 0;
      _lastMoveTime = 0;
      _animStep = 0;
    }

    void begin() {
      if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
        for(;;); // Don't proceed, loop forever
      }
      display.clearDisplay();
      drawEyes();
    }

    // Main Draw Function - Renders based on current state parameters
    void drawEyes() {
      display.clearDisplay();
      
      int leftX = (SCREEN_WIDTH - 2*_refWidth - _spacing) / 2;
      int rightX = leftX + _refWidth + _spacing;
      int y = (SCREEN_HEIGHT - _currentHeight) / 2;
      
      // Apply Smooth X Offset
      leftX += (int)_currentOffsetX;
      rightX += (int)_currentOffsetX;
      
      // Calculate actual positions based on current width (centering effect)
      int curLeftX = leftX + (_refWidth - _currentWidth)/2;
      int curRightX = rightX + (_refWidth - _currentWidth)/2;

      switch(_state) {
        case IDLE:
        case LOOK_LEFT:
        case LOOK_RIGHT:
           // Normal Rectangular Eyes (Open/Blinking)
           display.fillRoundRect(curLeftX, y, _currentWidth, _currentHeight, _radius, SSD1306_WHITE);
           display.fillRoundRect(curRightX, y, _currentWidth, _currentHeight, _radius, SSD1306_WHITE);
           break;

        case WAKEUP:
           // Wakeup animation: Reverse of SLEEPING
           // Open eyes from center
           {
             int maxSteps = 10;
             // Map step 0->10 to height 2->_refHeight
             int currentHeight = map(_animStep, 0, maxSteps, 2, _refHeight);
             
             int centerY = y + _refHeight / 2;
             int currentTopY = centerY - currentHeight / 2;
             
             if (currentHeight < 4) {
                display.fillRect(leftX, currentTopY, _refWidth, currentHeight, SSD1306_WHITE);
                display.fillRect(rightX, currentTopY, _refWidth, currentHeight, SSD1306_WHITE);
             } else {
                display.fillRoundRect(leftX, currentTopY, _refWidth, currentHeight, _radius, SSD1306_WHITE);
                display.fillRoundRect(rightX, currentTopY, _refWidth, currentHeight, _radius, SSD1306_WHITE);
             }
           }
           break;

        case HAPPY:
           // Draw "Arch" Eyes (^ ^) with rising animation
           {
             // Animation parameters
             int maxSteps = 10;
             // Start from middle of eye height
             int startY = y - _refHeight / 2 + 5; 
             // End at top of eye height
             int endY = y + 5; 
             
             // Calculate current Y position based on animation step
             // Linear interpolation: currentY moves from startY to endY
             int currentPeakY = startY - (_animStep * (startY - endY) / maxSteps);
             
             // The base (legs) of the arch are lower than the peak
             int legOffset = 15; 
             int currentLegY = currentPeakY + legOffset;
             
             // Draw Left Eye Arch (Thick lines)
             for(int i=0; i<4; i++) { // Thickness = 3
               display.drawLine(leftX, currentLegY+i, leftX + _refWidth/2, currentPeakY+i, SSD1306_WHITE);
               display.drawLine(leftX + _refWidth/2, currentPeakY+i, leftX + _refWidth, currentLegY+i, SSD1306_WHITE);
             }
             
             // Draw Right Eye Arch
             for(int i=0; i<4; i++) {
               display.drawLine(rightX, currentLegY+i, rightX + _refWidth/2, currentPeakY+i, SSD1306_WHITE);
               display.drawLine(rightX + _refWidth/2, currentPeakY+i, rightX + _refWidth, currentLegY+i, SSD1306_WHITE);
             }
           }
           break;
          
        case SCARED:
          // Draw Small Circles for Scared Eyes (O O)
          display.fillCircle(leftX + _refWidth/2, SCREEN_HEIGHT/2, 8, SSD1306_WHITE);
          display.fillCircle(rightX + _refWidth/2, SCREEN_HEIGHT/2, 8, SSD1306_WHITE);
          break;
          
        case SLEEPING:
           // Closing eyes animation (Center closing - reverse of WakeUp)
           {
             // Calculate current eye height based on animation step
             // _animStep goes from 0 to 10
             // height goes from _refHeight (open) to 2 (closed line)
             
             int maxSteps = 10;
             int currentHeight = map(_animStep, 0, maxSteps, _refHeight, 2);
             
             // Calculate Top Y to center the rectangle vertically
             int centerY = y + _refHeight / 2;
             int currentTopY = centerY - currentHeight / 2;
             
             display.fillRoundRect(leftX, currentTopY, _refWidth, currentHeight, _radius, SSD1306_WHITE);
             display.fillRoundRect(rightX, currentTopY, _refWidth, currentHeight, _radius, SSD1306_WHITE);
           }
           break;
          
        default: 
          // Normal Rectangular Eyes (Open/Blinking)
          display.fillRoundRect(curLeftX, y, _currentWidth, _currentHeight, _radius, SSD1306_WHITE);
          display.fillRoundRect(curRightX, y, _currentWidth, _currentHeight, _radius, SSD1306_WHITE);
          break;
      }
      
      display.display();
    }

    void update(unsigned long currentMillis) {
      
      // Handle Smooth Horizontal Movement (Global)
       // Simple P-Controller: Speed is proportional to distance
       if (currentMillis - _lastMoveTime > 20) { // 50fps smooth movement
         _lastMoveTime = currentMillis;
         
         float error = _targetOffsetX - _currentOffsetX;
         
         // If error is significant, move towards target
         if (abs(error) > 0.5) {
            // Easing factor 0.1: Moves 10% of the remaining distance per frame
            // Fast when far, slow when close
            _currentOffsetX += error * 0.1; 
            drawEyes();
         } else {
            // Snap to target when very close to avoid jitter
            if (_currentOffsetX != _targetOffsetX) {
              _currentOffsetX = _targetOffsetX;
              drawEyes();
            }
         }
       }

      switch(_state) {
        case IDLE: 
          // Random Event Logic: Blink, Look Left, or Look Right
          if (currentMillis > _nextBlinkTime) {
            
            int randEvent = random(0, 100);
            
            if (randEvent < 60) {
               // 70% Chance: Blink
               _state = BLINK_CLOSING; 
            } else if (randEvent < 80) {
               // 15% Chance: Look Left
               setLookLeft();
            } else {
               // 15% Chance: Look Right
               setLookRight();
            }
            
            // Set next event time (random between 2s and 5s)
            _nextBlinkTime = currentMillis + random(2000, 5000); 
          }
          break;
          
        case BLINK_CLOSING:
          if (currentMillis - _lastUpdate > 10) { 
            _lastUpdate = currentMillis;
            _currentHeight -= 5;
            if (_currentHeight <= 2) {
              _currentHeight = 2;
              _state = BLINK_CLOSED; 
            }
            drawEyes();
          }
          break;
          
        case BLINK_CLOSED:
          if (currentMillis - _lastUpdate > 50) { 
            _lastUpdate = currentMillis;
            _state = BLINK_OPENING; 
          }
          break;
          
        case BLINK_OPENING:
           if (currentMillis - _lastUpdate > 10) {
            _lastUpdate = currentMillis;
            _currentHeight += 5;
            if (_currentHeight >= _refHeight) {
              _currentHeight = _refHeight;
              _state = IDLE; 
            }
            drawEyes();
          }
          break;
          
        case WAKEUP:
           // Gradually open eyes from 0 height (using animation steps)
           if (currentMillis - _lastUpdate > 50) { // 50ms per frame
            _lastUpdate = currentMillis;
            if (_animStep < 10) {
              _animStep++;
              drawEyes();
            } else {
              _currentHeight = _refHeight; // Ensure full height at end
              _state = IDLE; // Wakeup complete
              drawEyes();
            }
           }
           break;
           
        case HAPPY:
           // Animate the triangle arch
           if (currentMillis - _lastUpdate > 60) {
             _lastUpdate = currentMillis;
             if (_animStep < 5) {
               _animStep++;
               drawEyes();
             }
           }
           break;
           
        case SLEEPING:
          // Animate eyes closing slowly
          if (currentMillis - _lastUpdate > 100) { // Slow closing (100ms per frame = 1 sec total)
            _lastUpdate = currentMillis;
            if (_animStep < 10) {
              _animStep++;
              drawEyes();
            }
          }
          break;
        
        case SCARED:
           // Static states, just redraw if needed or stay put
           break;
           
        case LOOK_LEFT:
        case LOOK_RIGHT:
           // Look for 1 second then go back to IDLE
           if (currentMillis - _lastUpdate > 1000) {
              _state = IDLE;
              // Return to "near" center (Random gaussian-like bias)
              // High probability of being close to 0, small chance of being slightly off
              _targetOffsetX = random(-5, 6); 
           }
           break;
      }
    }
    
    // ================= PUBLIC API =================
    
    void setHappy() {
      if (_state != HAPPY) {
        _state = HAPPY;
        _animStep = 0;
        drawEyes();
      }
    }
    
    void setScared() {
      if (_state != SCARED) {
        _state = SCARED;
        drawEyes();
      }
    }
    
    void setSleep() {
      if (_state != SLEEPING) {
        _state = SLEEPING;
        drawEyes();
      }
    }
    
    void setWakeUp() {
      if (_state != WAKEUP && _state != IDLE) {
        _state = WAKEUP;
        _animStep = 0; // Start animation from step 0
        drawEyes();
      }
    }
    
    void setLookLeft() {
        if (_state == IDLE) {
           _state = LOOK_LEFT;
           _lastUpdate = millis(); 
           // Random target between -5 and -20 (Left)
           _targetOffsetX = -random(5, 25); 
        }
      }
     
     void setLookRight() {
        if (_state == IDLE) {
           _state = LOOK_RIGHT;
           _lastUpdate = millis(); 
           // Random target between 5 and 20 (Right)
           _targetOffsetX = random(5, 25); 
        }
     }
    
    void setNeutral() {
      if (_state != IDLE && _state != BLINK_CLOSING && _state != BLINK_OPENING) {
         _state = IDLE;
         _currentHeight = _refHeight;
         _currentWidth = _refWidth;
         drawEyes();
      }
    }
};

// ==========================================
// Class: SonarSensor
// Handles Ultrasonic sensor with timeout
// ==========================================
class SonarSensor {
  private:
    int _trigPin;
    int _echoPin;
    unsigned long _lastCheck;
    long _distance;
    
  public:
    SonarSensor(int trig, int echo) {
      _trigPin = trig;
      _echoPin = echo;
      _lastCheck = 0;
      _distance = 0;
    }

    void begin() {
      pinMode(_trigPin, OUTPUT);
      pinMode(_echoPin, INPUT);
    }

    void update(unsigned long currentMillis) {
      if (currentMillis - _lastCheck > 200) { // Check every 200ms
        _lastCheck = currentMillis;
        
        digitalWrite(_trigPin, LOW);
        delayMicroseconds(2);
        digitalWrite(_trigPin, HIGH);
        delayMicroseconds(10);
        digitalWrite(_trigPin, LOW);
        
        // Timeout 6000 microseconds (~1 meter) to prevent blocking
        long duration = pulseIn(_echoPin, HIGH, 6000); 
        
        if (duration == 0) {
          _distance = 999; // Out of range
        } else {
          _distance = duration * 0.034 / 2;
        }
      }
    }
    
    long getDistance() {
      return _distance;
    }
};

// ==========================================
// Main Program
// ==========================================

AsyncServo legs[4];
AsyncServo tail;
EyeController eyes;
SonarSensor sonar(PIN_TRIG, PIN_ECHO);

// State Machine for the Pet's Behavior
enum PetState { IDLE, WAVE, SCARED, HAPPY_STATE };
PetState currentState = IDLE;
unsigned long stateTimer = 0;

void setup() {
  Serial.begin(9600);
  
  // Attach Legs & Tail based on new mapping
  // 0: Tail, 1: RF, 2: LF, 3: RB, 4: LB
  tail.attach(PIN_SERVO_TAIL, MID_POS[0]); // 0号
  legs[0].attach(PIN_SERVO_RF, MID_POS[1]); // 1号
  legs[1].attach(PIN_SERVO_LF, MID_POS[2]); // 2号
  legs[2].attach(PIN_SERVO_RB, MID_POS[3]); // 3号
  legs[3].attach(PIN_SERVO_LB, MID_POS[4]); // 4号
  
  // Initialize Peripherals
  eyes.begin();
  sonar.begin();
  
  // Initial animation
  eyes.setWakeUp();
  Serial.println("Desk Pet Started!");
}
void loop() {
  unsigned long currentMillis = millis();
  
  // 0. Boot-up Sequence (First 2 seconds)
  // Only update eyes to show WAKEUP animation clearly
  if (currentMillis < 2000) {
     eyes.update(currentMillis);
     return; // Skip other logic
  }
  
  // 1. Update Sensors & Actuators
  sonar.update(currentMillis);
  eyes.update(currentMillis);
  
  for(int i=0; i<4; i++) legs[i].update(currentMillis);
  tail.update(currentMillis);
  
  // 2. Main Logic / Behavior Tree
  long dist = sonar.getDistance();
  
  // Logic:
  // < 6cm: SCARED
  // 6cm - 30cm: HAPPY
  // > 30cm: IDLE
  
  if (dist < 6) {
    // SCARED STATE
    if (currentState != SCARED) {
      currentState = SCARED;
      Serial.println("State: SCARED");
      eyes.setScared(); // Change eyes!
      
      // Action: Crouch down
      legs[0].move(MID_POS[1] + 30); 
      legs[1].move(MID_POS[2] - 30);
      legs[2].move(MID_POS[3] + 60);
      legs[3].move(MID_POS[4] - 60);
      
      // Action: Tail fast erratic
      tail.move(MID_POS[0] + 40, 5); 
    }
    
  } else if (dist >= 6 && dist < 30) {
    // HAPPY STATE
    if (currentState != HAPPY_STATE) {
      currentState = HAPPY_STATE;
      Serial.println("State: HAPPY");
      eyes.setHappy(); // Change eyes!
      
      // Action: Stand tall (maybe a bit higher than normal)
      legs[0].move(MID_POS[1] + 10); 
      legs[1].move(MID_POS[2] - 10);
      legs[2].move(MID_POS[3] + 10);
      legs[3].move(MID_POS[4] - 10);
      
      // Tail moves to middle
      tail.move(MID_POS[0]);
    }
    
    // Happy tail wagging logic (only when in HAPPY state)
    if (!tail.isMoving()) {
      static bool wagDir = false;
      wagDir = !wagDir;
      tail.move(wagDir ? MID_POS[0] + 30 : MID_POS[0] - 30, 10); // Fast happy wag
    }
    
  } else {
    // IDLE STATE (> 40cm or invalid)
    if (currentState != IDLE) {
      currentState = IDLE;
      Serial.println("State: IDLE");
      eyes.setNeutral(); // Back to normal blinking
      
      // Action: Stand normal
      legs[0].move(MID_POS[1]);
      legs[1].move(MID_POS[2]);
      legs[2].move(MID_POS[3]);
      legs[3].move(MID_POS[4]);
    }
    
    // Idle tail wagging
    if (!tail.isMoving()) {
      static bool wagDir = false;
      wagDir = !wagDir;
      tail.move(wagDir ? MID_POS[0] + 20 : MID_POS[0] - 20, 30); // Slow idle wag
    }
  }
}
