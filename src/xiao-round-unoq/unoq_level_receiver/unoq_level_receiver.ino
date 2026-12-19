#include <Arduino_RouterBridge.h>
#include <Arduino_LED_Matrix.h>

Arduino_LED_Matrix matrix;

// ==========================================
// 8 rows x 13 cols = 104 bytes grayscale buffers
// Value: 255 (Full brightness) or 0 (Off)
// ==========================================

// 1. "OK" bitmap (Connected & LEVEL_OK)
const uint8_t frame_ok_gray[8][13] = {
  {   0, 255, 255, 255,   0,   0, 255,   0,   0,   0, 255,   0,   0 },
  { 255,   0,   0,   0, 255,   0, 255,   0,   0, 255,   0,   0,   0 },
  { 255,   0,   0,   0, 255,   0, 255,   0, 255,   0,   0,   0,   0 },
  { 255,   0,   0,   0, 255,   0, 255, 255,   0,   0,   0,   0,   0 },
  { 255,   0,   0,   0, 255,   0, 255, 255,   0,   0,   0,   0,   0 },
  { 255,   0,   0,   0, 255,   0, 255,   0, 255,   0,   0,   0,   0 },
  { 255,   0,   0,   0, 255,   0, 255,   0,   0, 255,   0,   0,   0 },
  {   0, 255, 255, 255,   0,   0, 255,   0,   0,   0, 255,   0,   0 }
};

// 2. "NG" bitmap (Connected & TILTED / Not Level)
const uint8_t frame_ng_gray[8][13] = {
  { 255,   0,   0,   0, 255,   0,   0, 255, 255, 255,   0,   0,   0 }, // N   N   GGG
  { 255, 255,   0,   0, 255,   0, 255,   0,   0,   0, 255,   0,   0 }, // NN  N  G   G
  { 255,   0, 255,   0, 255,   0, 255,   0,   0,   0,   0,   0,   0 }, // N N N  G
  { 255,   0, 255,   0, 255,   0, 255,   0, 255, 255, 255,   0,   0 }, // N N N  G GGG
  { 255,   0,   0, 255, 255,   0, 255,   0,   0,   0, 255,   0,   0 }, // N  NN  G   G
  { 255,   0,   0, 255, 255,   0, 255,   0,   0,   0, 255,   0,   0 }, // N  NN  G   G
  { 255,   0,   0,   0, 255,   0, 255,   0,   0,   0, 255,   0,   0 }, // N   N  G   G
  { 255,   0,   0,   0, 255,   0,   0, 255, 255, 255,   0,   0,   0 }  // N   N   GGG
};

// 3. "NC" bitmap (Not Connected / Scanning)
const uint8_t frame_nc_gray[8][13] = {
  { 255,   0,   0,   0, 255,   0,   0, 255, 255, 255,   0,   0,   0 }, // N   N   CCC
  { 255, 255,   0,   0, 255,   0, 255,   0,   0,   0, 255,   0,   0 }, // NN  N  C   C
  { 255,   0, 255,   0, 255,   0, 255,   0,   0,   0,   0,   0,   0 }, // N N N  C
  { 255,   0, 255,   0, 255,   0, 255,   0,   0,   0,   0,   0,   0 }, // N N N  C
  { 255,   0,   0, 255, 255,   0, 255,   0,   0,   0,   0,   0,   0 }, // N  NN  C
  { 255,   0,   0, 255, 255,   0, 255,   0,   0,   0,   0,   0,   0 }, // N  NN  C
  { 255,   0,   0,   0, 255,   0, 255,   0,   0,   0, 255,   0,   0 }, // N   N  C   C
  { 255,   0,   0,   0, 255,   0,   0, 255, 255, 255,   0,   0,   0 }  // N   N   CCC
};

void displayOK() {
  matrix.draw((const uint8_t*)frame_ok_gray);
#ifdef LED3_G
  digitalWrite(LED3_G, LOW);  // Active low -> ON (Green)
#endif
#ifdef LED3_R
  digitalWrite(LED3_R, HIGH); // OFF (Red)
#endif
}

void displayNG() {
  matrix.draw((const uint8_t*)frame_ng_gray);
#ifdef LED3_G
  digitalWrite(LED3_G, HIGH); // OFF
#endif
#ifdef LED3_R
  digitalWrite(LED3_R, LOW);  // ON (Red)
#endif
}

void displayNC() {
  matrix.draw((const uint8_t*)frame_nc_gray);
#ifdef LED3_G
  digitalWrite(LED3_G, HIGH); // OFF
#endif
#ifdef LED3_R
  digitalWrite(LED3_R, LOW);  // ON (Red indicator for not connected)
#endif
}

// Thread-safe target state: 2=NC, 0=NG, 1=OK
volatile int target_state = 2;
int rendered_state = -1;

// RPC handler callable via arduino-router from Linux (executes in 500-byte stack thread)
int set_state(int s) {
  target_state = s;
  return s;
}

void setup() {
  // 1. Initialize RouterBridge RPC and provide set_state method
  Bridge.begin();
  Bridge.provide("set_state", set_state);

  // 2. Initialize on-board LEDs
#ifdef LED3_G
  pinMode(LED3_G, OUTPUT);
#endif
#ifdef LED3_R
  pinMode(LED3_R, OUTPUT);
#endif

  // 3. Initialize 13x8 LED Matrix
  matrix.begin();
  matrix.setGrayscaleBits(8);

  // Default state on power-up: Show "NC" (Not Connected)
  target_state = 2;
  rendered_state = -1;
}

void loop() {
  // Render matrix updates from the main thread (full stack)
  if (target_state != rendered_state) {
    rendered_state = target_state;
    if (rendered_state == 1) {
      displayOK();
    } else if (rendered_state == 0) {
      displayNG();
    } else {
      displayNC();
    }
  }
  delay(10);
}
