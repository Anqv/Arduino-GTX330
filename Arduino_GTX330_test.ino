/*
 * GTX330 Transponder Display Emulator — Air Manager / X-Plane Edition
 * =====================================================================
 * Target  : Arduino Mega 2560
 * Display : SSD1322 OLED 256×64  (U8g2 library by olikraus)
 *
 * ──── DISPLAY WIRING ─────────────────────────────────────────────────────────
 *   Pin 47 → CS    Pin 48 → DC    Pin 49 → RES
 *   Pin 50 → SDA   Pin 51 → SCK
 *
 * ──── BUTTON WIRING (wire each pin to GND; INPUT_PULLUP, active LOW) ─────────
 *   Pin 22 → [OFF]      Pin 23 → [STBY]    Pin 24 → [ON]      Pin 25 → [ALT]
 *   Pin 26 → [IDENT]    Pin 27 → [VFR]     Pin 28 → [FLT/UTC] Pin 29 → [CLR FT]
 *
 * ──── ROTARY ENCODER — squawk digit editor ────────────────────────────────────
 *   Pin  2 → ENC_A  (INT4 on Mega — hardware interrupt)
 *   Pin  3 → ENC_B  (INT5 on Mega — hardware interrupt)
 *   Pin  4 → ENC_SW (push button — cycle through / confirm digit)
 *
 * ──── SERIAL PROTOCOL  (USB, 9600 baud) ──────────────────────────────────────
 *
 *  Air Manager → Arduino  (display update commands)
 *  ─────────────────────────────────────────────────
 *   MODE:<OFF|STBY|ON|ALT>        set transponder mode
 *   SQWK:<XXXX>                   set squawk display (4 octal digits)
 *   UTC:<HH>:<MM>:<SS>            set UTC clock
 *   FLTM:<HH>:<MM>:<SS>          set flight time counter
 *   DISP:<FT|UTC>                 select active time display
 *   IDENT:<0|1>                   IDENT active flag
 *
 *  Arduino → Air Manager  (event messages)
 *  ─────────────────────────────────────────
 *   READY                         sent on boot; triggers state sync
 *   BTN:<name>                    button press event
 *   SQWK:<XXXX>                   squawk changed by encoder
 *
 *  Button names: OFF  STBY  ON  ALT  IDENT  VFR  FLTUTC  CLRFT
 */

#include <U8g2lib.h>

// ══════════════════════════════════════════════════════════════════════════════
//  HARDWARE CONFIG
// ══════════════════════════════════════════════════════════════════════════════

// Display SPI
#define PIN_CS   47
#define PIN_DC   48
#define PIN_RES  49
#define PIN_SDA  50
#define PIN_SCK  51

// Rotary encoder
#define ENC_A    2    // INT4 on Mega
#define ENC_B    3    // INT5 on Mega
#define ENC_SW   4

// Push buttons
#define BTN_OFF      22
#define BTN_STBY     23
#define BTN_ON       24
#define BTN_ALT      25
#define BTN_IDENT    26
#define BTN_VFR      27
#define BTN_FLT_UTC  28
#define BTN_CLR_FT   29

#define BTN_COUNT 8
static const uint8_t  BTN_PINS [BTN_COUNT] = {
  BTN_OFF, BTN_STBY, BTN_ON, BTN_ALT,
  BTN_IDENT, BTN_VFR, BTN_FLT_UTC, BTN_CLR_FT
};
static const char* BTN_NAMES[BTN_COUNT] = {
  "OFF","STBY","ON","ALT","IDENT","VFR","FLTUTC","CLRFT"
};

// ══════════════════════════════════════════════════════════════════════════════
//  DISPLAY — software SPI, full framebuffer
// ══════════════════════════════════════════════════════════════════════════════

U8G2_SSD1322_NHD_256X64_F_4W_SW_SPI u8g2(
  U8G2_R0,
  /* clk */ PIN_SCK, /* data */ PIN_SDA,
  /* cs  */ PIN_CS,  /* dc   */ PIN_DC,  /* rst */ PIN_RES
);

// ══════════════════════════════════════════════════════════════════════════════
//  APPLICATION STATE
// ══════════════════════════════════════════════════════════════════════════════

enum Mode : uint8_t { MODE_OFF, MODE_STBY, MODE_ON, MODE_ALT };
Mode currentMode    = MODE_ALT;
char squawk[5]      = "1200";
bool showFlightTime = true;

// Local time — advanced by tickSecond(), synced from Air Manager / X-Plane
int           localUtcH  = 0, localUtcM  = 0, localUtcS  = 0;
unsigned long localFlightSec = 0;
bool          flightRunning  = false;

unsigned long prevSecMs = 0;   // 1-second tick base

// IDENT
bool          identActive  = false;
unsigned long identStartMs = 0;
#define IDENT_DURATION_MS  18000UL

// Reply blink (simulated transponder interrogation replies)
#define REPLY_INTERVAL_MS  4700UL
#define REPLY_FLASH_MS      150UL
bool          replyActive  = false;
unsigned long lastReplyMs  = 0;
unsigned long replyFlashMs = 0;

// Emergency squawk flash cadence (250 ms on/off)
#define EMRG_FLASH_MS  250UL

// ══════════════════════════════════════════════════════════════════════════════
//  SQUAWK DIGIT EDIT MODE
// ══════════════════════════════════════════════════════════════════════════════

bool    editMode   = false;
uint8_t editDigit  = 0;          // 0–3
unsigned long lastEditMs = 0;
#define EDIT_TIMEOUT_MS  5000UL  // auto-confirm after 5 s of inactivity

// ══════════════════════════════════════════════════════════════════════════════
//  ROTARY ENCODER  (interrupt-driven quadrature decode)
// ══════════════════════════════════════════════════════════════════════════════

volatile int8_t encDelta = 0;    // accumulated steps; ISR writes, loop reads

void ISR_encoder() {
  static bool aLast = HIGH;
  bool a = (bool)(PINE & (1 << PE4));   // Pin 2 on Mega = PE4
  bool b = (bool)(PINE & (1 << PE5));   // Pin 3 on Mega = PE5
  if (a != aLast) {
    aLast = a;
    // When A changes: A≠B → CW (+1), A==B → CCW (−1)
    if (a != b) encDelta++;
    else         encDelta--;
  }
}

// ══════════════════════════════════════════════════════════════════════════════
//  BUTTON DEBOUNCE
// ══════════════════════════════════════════════════════════════════════════════

#define DEBOUNCE_MS  50UL
static unsigned long btnLastMs[BTN_COUNT] = {};
static bool          btnState [BTN_COUNT] = {};

// ══════════════════════════════════════════════════════════════════════════════
//  SERIAL RX
// ══════════════════════════════════════════════════════════════════════════════

static String rxBuf;

// ══════════════════════════════════════════════════════════════════════════════
//  HELPERS
// ══════════════════════════════════════════════════════════════════════════════

static const char* modeLabel() {
  switch (currentMode) {
    case MODE_OFF:  return "OFF";
    case MODE_STBY: return "STBY";
    case MODE_ON:   return "ON";
    case MODE_ALT:  return "ALT";
  }
  return "";
}

static inline void sendMsg(const char* msg) { Serial.println(msg); }

static void sendSquawk() {
  char buf[12];
  sprintf(buf, "SQWK:%s", squawk);
  sendMsg(buf);
}

static bool isEmergencySquawk() {
  return (strcmp(squawk,"7700")==0 ||
          strcmp(squawk,"7600")==0 ||
          strcmp(squawk,"7500")==0);
}

// ══════════════════════════════════════════════════════════════════════════════
//  LOCAL TIME TICK  (smooth display between X-Plane updates)
// ══════════════════════════════════════════════════════════════════════════════

static void tickSecond() {
  if (++localUtcS >= 60) { localUtcS = 0;
    if (++localUtcM >= 60) { localUtcM = 0;
      if (++localUtcH >= 24) localUtcH = 0; } }

  if (flightRunning) localFlightSec++;
}

// ══════════════════════════════════════════════════════════════════════════════
//  SERIAL COMMAND HANDLER  (Air Manager → Arduino)
// ══════════════════════════════════════════════════════════════════════════════

static void executeCommand(const String& raw) {
  String cmd = raw;
  cmd.trim();
  if (!cmd.length()) return;
  String up = cmd;
  up.toUpperCase();

  // MODE:<OFF|STBY|ON|ALT>
  if (up.startsWith("MODE:")) {
    String m = up.substring(5);
    if      (m == "OFF")  currentMode = MODE_OFF;
    else if (m == "STBY") currentMode = MODE_STBY;
    else if (m == "ON")   currentMode = MODE_ON;
    else if (m == "ALT")  currentMode = MODE_ALT;
    flightRunning = (currentMode == MODE_ON || currentMode == MODE_ALT);
    return;
  }

  // SQWK:<XXXX>
  if (up.startsWith("SQWK:")) {
    String code = up.substring(5);
    if (code.length() == 4) code.toCharArray(squawk, 5);
    return;
  }

  // UTC:<HH>:<MM>:<SS>  — note colons as separators
  if (up.startsWith("UTC:")) {
    String t = up.substring(4);    // "HH:MM:SS"
    if (t.length() == 8) {
      localUtcH = t.substring(0,2).toInt();
      localUtcM = t.substring(3,5).toInt();
      localUtcS = t.substring(6,8).toInt();
    }
    return;
  }

  // FLTM:<HH>:<MM>:<SS>
  if (up.startsWith("FLTM:")) {
    String t = up.substring(5);
    if (t.length() == 8) {
      localFlightSec =
          (unsigned long)t.substring(0,2).toInt() * 3600UL
        + (unsigned long)t.substring(3,5).toInt() * 60UL
        +               t.substring(6,8).toInt();
    }
    return;
  }

  // DISP:<FT|UTC>
  if (up.startsWith("DISP:")) {
    showFlightTime = (up.substring(5) == "FT");
    return;
  }

  // IDENT:<0|1>
  if (up.startsWith("IDENT:")) {
    identActive = (up.substring(6) == "1");
    if (identActive) identStartMs = millis();
    return;
  }
}

static void pollSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (rxBuf.length()) { executeCommand(rxBuf); rxBuf = ""; }
    } else if (rxBuf.length() < 40) {
      rxBuf += c;
    }
  }
}

// ══════════════════════════════════════════════════════════════════════════════
//  BUTTON HANDLER
// ══════════════════════════════════════════════════════════════════════════════

static void handleButtons() {
  const unsigned long now = millis();
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    bool pressed = (digitalRead(BTN_PINS[i]) == LOW);
    if (pressed && !btnState[i] && (now - btnLastMs[i] > DEBOUNCE_MS)) {
      btnState[i]  = true;
      btnLastMs[i] = now;

      // Report event to Air Manager
      char buf[16];
      sprintf(buf, "BTN:%s", BTN_NAMES[i]);
      sendMsg(buf);

      // Local side-effects (optimistic update, Air Manager confirms via MODE:/SQWK:)
      switch (BTN_PINS[i]) {
        case BTN_OFF:
          currentMode  = MODE_OFF;
          flightRunning = false;
          break;
        case BTN_STBY:
          currentMode  = MODE_STBY;
          flightRunning = false;
          break;
        case BTN_ON:
          currentMode  = MODE_ON;
          flightRunning = true;
          break;
        case BTN_ALT:
          currentMode  = MODE_ALT;
          flightRunning = true;
          break;
        case BTN_IDENT:
          identActive  = true;
          identStartMs = now;
          break;
        case BTN_VFR:
          memcpy(squawk, "1200", 5);
          sendSquawk();
          break;
        case BTN_FLT_UTC:
          showFlightTime = !showFlightTime;
          break;
        case BTN_CLR_FT:
          localFlightSec = 0;
          break;
      }
    }
    if (!pressed && btnState[i]) {
      btnState[i]  = false;
      btnLastMs[i] = now;
    }
  }
}

// ══════════════════════════════════════════════════════════════════════════════
//  ENCODER HANDLER — squawk digit editing
// ══════════════════════════════════════════════════════════════════════════════

static void handleEncoder() {
  // Safely snapshot and clear the ISR-accumulated delta
  int8_t delta = 0;
  noInterrupts();
  delta    = encDelta;
  encDelta = 0;
  interrupts();

  const unsigned long now = millis();

  // ── Encoder push button: cycle digit / exit edit ───────────────────────
  static bool   swLast = HIGH;
  static unsigned long swMs = 0;
  bool swNow = (digitalRead(ENC_SW) == LOW);

  if (swNow && !swLast && (now - swMs > DEBOUNCE_MS)) {
    swMs = now;
    if (!editMode) {
      editMode  = true;
      editDigit = 0;
    } else {
      editDigit++;
      if (editDigit > 3) {
        editMode = false;
        sendSquawk();   // commit new code to Air Manager / X-Plane
      }
    }
    lastEditMs = now;
  }
  swLast = swNow;

  // ── Encoder rotation: change active digit ─────────────────────────────
  if (delta != 0) {
    if (!editMode) {
      editMode  = true;
      editDigit = 0;
    }
    lastEditMs = now;
    int d = squawk[editDigit] - '0';
    // Squawk digits are octal (0–7); wrap around
    d = ((d + (int)delta) % 8 + 8) % 8;
    squawk[editDigit] = '0' + (char)d;
    // Do NOT send to Air Manager yet — wait for confirmation (push or timeout)
  }

  // ── Edit-mode timeout: auto-commit ────────────────────────────────────
  if (editMode && (now - lastEditMs > EDIT_TIMEOUT_MS)) {
    editMode = false;
    sendSquawk();
  }
}

// ══════════════════════════════════════════════════════════════════════════════
//  DISPLAY RENDERER
// ══════════════════════════════════════════════════════════════════════════════
//
//   256×64 layout:
//
//   ┌────────────┬──────────────────────────┬──────────────────┐
//   │  MODE      │  SQUAWK       [VFR/EMRG] │  FL TIME / UTC   │
//   │  ────────  │  ────────────────────────│  ──────────────  │
//   │            │                          │                  │
//   │  [ ALT ]   │       1  2  0  0         │   00:00:00       │
//   │            │                          │                  │
//   │  REPLY □   │                          │   GTX 330        │
//   └────────────┴──────────────────────────┴──────────────────┘
//   x:0         58                         186               255

// Calculate pixel x-offsets of each squawk digit (proportional font varies)
static void squawkDigitOffsets(int16_t* offsets, int16_t* totalW) {
  u8g2.setFont(u8g2_font_logisoso32_tn);
  *totalW = 0;
  for (uint8_t i = 0; i < 4; i++) {
    offsets[i] = *totalW;
    char tmp[2] = { squawk[i], '\0' };
    *totalW += (int16_t)u8g2.getStrWidth(tmp);
  }
}

static void drawDisplay() {
  const unsigned long now = millis();
  u8g2.clearBuffer();

  // ── Power-off ─────────────────────────────────────────────────────────────
  if (currentMode == MODE_OFF) {
    u8g2.setFont(u8g2_font_helvB18_tr);
    u8g2.drawStr(93, 42, "OFF");
    u8g2.sendBuffer();
    return;
  }

  // ══ LEFT: Mode box (x 1..57) ═════════════════════════════════════════════
  u8g2.drawRFrame(1, 1, 57, 62, 3);

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(15, 12, "MODE");

  {
    const char* ml = modeLabel();
    u8g2.setFont(u8g2_font_helvB14_tr);
    int16_t mw = u8g2.getStrWidth(ml);
    u8g2.drawStr(1 + (57 - mw) / 2, 40, ml);
  }

  // STBY: no reply/ident area — dim the box slightly (draw nothing)
  if (currentMode != MODE_STBY) {
    if (identActive) {
      // Flash "IDENT" text at 4 Hz
      if ((now / 250) % 2 == 0) {
        u8g2.setFont(u8g2_font_helvB12_tr);
        u8g2.drawStr(5, 56, "IDENT");
      }
    } else {
      // Reply indicator
      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.drawStr(10, 57, "REPLY");
      if (replyActive) u8g2.drawBox(3, 50, 5, 5);
      else             u8g2.drawFrame(3, 50, 5, 5);
    }
  }

  // ══ Vertical separator ═══════════════════════════════════════════════════
  u8g2.drawVLine(60, 1, 62);

  // ══ CENTRE: Squawk section (x 62..185, 124 px) ═══════════════════════════

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(88, 11, "SQUAWK");
  u8g2.drawHLine(62, 13, 123);

  // Badge: VFR / emergency
  if (strcmp(squawk, "1200") == 0) {
    u8g2.drawRFrame(148, 2, 22, 11, 2);
    u8g2.drawStr(151, 11, "VFR");
  } else if (isEmergencySquawk()) {
    // Flash emergency badge
    if ((now / EMRG_FLASH_MS) % 2 == 0) {
      u8g2.drawBox (148, 2, 26, 11);       // filled = inverted
      u8g2.setDrawColor(0);
      u8g2.drawStr(149, 11, "EMRG");
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(149, 11, "EMRG");
    }
  }

  // Squawk digits — large font
  {
    int16_t offsets[4], totalW;
    squawkDigitOffsets(offsets, &totalW);
    int16_t baseX = 62 + (123 - totalW) / 2;

    u8g2.setFont(u8g2_font_logisoso32_tn);

    if (!editMode) {
      // Normal: draw whole string at once
      u8g2.drawStr(baseX, 60, squawk);
    } else {
      // Edit mode: draw each digit; invert (highlight) the selected one
      for (uint8_t i = 0; i < 4; i++) {
        char tmp[2] = { squawk[i], '\0' };
        int16_t dx = baseX + offsets[i];
        int16_t dw = u8g2.getStrWidth(tmp);
        if (i == editDigit) {
          u8g2.setDrawColor(1);
          u8g2.drawBox(dx, 27, dw + 2, 34);   // highlight box
          u8g2.setDrawColor(0);                 // black glyph on white box
          u8g2.drawStr(dx, 60, tmp);
          u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(dx, 60, tmp);
        }
      }
    }
  }

  // ══ Vertical separator ═══════════════════════════════════════════════════
  u8g2.drawVLine(187, 1, 62);

  // ══ RIGHT: Time section (x 189..255, 66 px) ══════════════════════════════

  char      timeBuf[10];
  const char* timeLabel;

  if (showFlightTime) {
    unsigned long h = localFlightSec / 3600UL;
    unsigned long m = (localFlightSec % 3600UL) / 60UL;
    unsigned long s = localFlightSec % 60UL;
    sprintf(timeBuf, "%02lu:%02lu:%02lu", h, m, s);
    timeLabel = "FLTIME";
  } else {
    sprintf(timeBuf, "%02d:%02d:%02d", localUtcH, localUtcM, localUtcS);
    timeLabel = "  UTC";
  }

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(192, 11, timeLabel);
  u8g2.drawHLine(188, 13, 67);

  u8g2.setFont(u8g2_font_profont12_tr);
  {
    int16_t tw = u8g2.getStrWidth(timeBuf);
    u8g2.drawStr(189 + (66 - tw) / 2, 36, timeBuf);
  }

  // Branding
  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(191, 58, "GTX 330");

  u8g2.sendBuffer();
}

// ══════════════════════════════════════════════════════════════════════════════
//  SETUP & LOOP
// ══════════════════════════════════════════════════════════════════════════════

void setup() {
  Serial.begin(9600);

  for (uint8_t i = 0; i < BTN_COUNT; i++)
    pinMode(BTN_PINS[i], INPUT_PULLUP);

  pinMode(ENC_A,  INPUT_PULLUP);
  pinMode(ENC_B,  INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  // Hardware interrupt on encoder A (CHANGE catches both edges)
  attachInterrupt(digitalPinToInterrupt(ENC_A), ISR_encoder, CHANGE);

  u8g2.begin();
  u8g2.setContrast(220);

  prevSecMs   = millis();
  lastReplyMs = millis();

  // Announce to Air Manager — triggers full state sync from Lua side
  sendMsg("READY");
}

void loop() {
  const unsigned long now = millis();

  // ── 1-second tick ─────────────────────────────────────────────────────────
  if (now - prevSecMs >= 1000UL) {
    prevSecMs += 1000UL;
    tickSecond();
  }

  // ── IDENT auto-expire ─────────────────────────────────────────────────────
  if (identActive && (now - identStartMs >= IDENT_DURATION_MS))
    identActive = false;

  // ── Simulated reply blink ─────────────────────────────────────────────────
  if ((currentMode == MODE_ON || currentMode == MODE_ALT) &&
      (now - lastReplyMs >= REPLY_INTERVAL_MS)) {
    lastReplyMs  = now;
    replyFlashMs = now;
    replyActive  = true;
  }
  if (replyActive && (now - replyFlashMs >= REPLY_FLASH_MS))
    replyActive = false;

  handleButtons();
  handleEncoder();
  pollSerial();
  drawDisplay();

  delay(40);   // ~25 fps
}
