#include <Servo.h>
#include <string.h>
Servo m[6];

// Updated calibration from your project
int mid[5] = {85, 80, 105, 100, 90}; 
int STEP = 60;

void setup() {
  // 0->D4 (Tail), 1->D5(RF), 2->D6(LF), 3->D7(RB), 4->D8(LB)
  // Match your SmartDeskPet pin mapping
  m[0].attach(4); // Tail
  m[1].attach(5); // RF
  m[2].attach(6); // LF
  m[3].attach(7); // RB
  m[4].attach(8); // LB
  
  Serial.begin(9600);
}

void stand_up(){
  for(int i=1; i<=4; i++)
    m[i].write(mid[i]);
  delay(500);
}

// Waddle/Pace Gait: Side-to-side swaying
// This forces the body to tilt, ensuring the driving legs have weight
// and the recovering legs can slide forward.
void trot_walk() {
  int angle = 25;    // Moderate amplitude to keep legs close to ground
  int speed = 200;   // Step duration

  // --- PHASE 1: Left Side Drive (Back), Right Side Reset (Front) ---
  // Body tilts to Left. Left legs push back. Right legs swing forward.
  // Based on calibration:
  // RF(1) Front (-), RB(3) Front (-)
  // LF(2) Back (-), LB(4) Back (-)
  for(int i=1; i<=4; i++) {
    m[i].write(mid[i] - angle);
  }
  delay(speed);

  // --- PHASE 2: Right Side Drive (Back), Left Side Reset (Front) ---
  // Body tilts to Right. Right legs push back. Left legs swing forward.
  // RF(1) Back (+), RB(3) Back (+)
  // LF(2) Front (+), LB(4) Front (+)
  for(int i=1; i<=4; i++) {
    m[i].write(mid[i] + angle);
  }
  delay(speed);
}


void loop() {
  stand_up();
  
  // Walk 10 steps
  for(int i=0; i<10; i++) {
    trot_walk();
  }
  
  delay(2000);
}
