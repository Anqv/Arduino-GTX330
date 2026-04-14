# GTX330 Transponder Panel — User Guide

Hardware replica of the Garmin GTX330 Mode-C transponder, driven by an Arduino Mega 2560 and a 256×64 OLED display. Sim Innovations Air Manager connects the panel to X-Plane so every control and display element mirrors the simulator in real time.

---

## Table of contents

1. [What you need](#1-what-you-need)
2. [Hardware assembly](#2-hardware-assembly)
3. [Software installation](#3-software-installation)
4. [Air Manager setup](#4-air-manager-setup)
5. [Display overview](#5-display-overview)
6. [Controls reference](#6-controls-reference)
7. [Normal operation](#7-normal-operation)
8. [Squawk entry](#8-squawk-entry)
9. [Special squawk codes](#9-special-squawk-codes)
10. [Time display](#10-time-display)
11. [IDENT function](#11-ident-function)
12. [Standalone mode (no X-Plane)](#12-standalone-mode-no-x-plane)
13. [Troubleshooting](#13-troubleshooting)

---

## 1. What you need

### Hardware
| Item | Notes |
|---|---|
| Arduino Mega 2560 | Standard board or clone |
| SSD1322 OLED 256×64 | 4-wire SPI interface (e.g. NHD-3.12-25664UCB2) |
| Rotary encoder with push button | KY-040 or similar, 5V tolerant |
| 8 × momentary push buttons | Normally open, to GND |
| USB cable (A to B) | Arduino to PC |
| Breadboard / PCB + wiring | |

### Software
| Item | Where to get |
|---|---|
| Arduino IDE 2.x or Arduino CLI | arduino.cc |
| U8g2 library (by olikraus) | Arduino Library Manager |
| Sim Innovations Air Manager 4.x | siminnovations.com |
| X-Plane 11 or 12 | x-plane.com |

---

## 2. Hardware assembly

### 2.1 Display wiring

The display uses software SPI. Connect the five display signals to the Arduino Mega as follows.

```
SSD1322 pin    Arduino Mega pin
───────────────────────────────
CS             47
DC             48
RES            49
SDA (MOSI)     50
SCK            51
VCC            3.3 V  (check your module — some accept 5 V)
GND            GND
```

> If your display module has a dedicated VCC pin labelled 3.3 V, do not connect it to the 5 V rail. Verify your specific module's datasheet.

### 2.2 Button wiring

All eight buttons are wired identically: one leg to the Arduino pin, the other leg to GND. The firmware uses internal pull-ups — no external resistors are needed.

```
Button          Arduino Mega pin
────────────────────────────────
OFF             22
STBY            23
ON              24
ALT             25
IDENT           26
VFR             27
FLT / UTC       28
CLR FT          29
```

### 2.3 Rotary encoder wiring

```
Encoder pin     Arduino Mega pin
─────────────────────────────────
A (CLK)         2
B (DT)          3
SW (push)       4
VCC             5 V (or 3.3 V if module requires)
GND             GND
```

> Pins 2 and 3 on the Mega are hardware interrupt pins (INT4 / INT5). Do not swap them with non-interrupt pins or the encoder will miss steps.

### 2.4 Recommended panel layout

```
┌──────────────────────────────────────────────────┐
│  [OFF]  [STBY]  [ON]  [ALT]      OLED display   │
│                                  ─────────────── │
│  [IDENT]  [VFR]  [FLT/UTC]  [CLR FT]            │
│                                                  │
│                    ◯ encoder knob                │
└──────────────────────────────────────────────────┘
```

---

## 3. Software installation

### 3.1 Install the U8g2 library

1. Open Arduino IDE → **Sketch → Include Library → Manage Libraries**
2. Search for **U8g2**
3. Install the entry by **olikraus** (version 2.x)

### 3.2 Upload the firmware

1. Open `Arduino_GTX330_test.ino` in the Arduino IDE
2. Set **Tools → Board** to **Arduino Mega or Mega 2560**
3. Set **Tools → Processor** to **ATmega2560**
4. Select the correct **Tools → Port** (the COM port your Arduino is on)
5. Click **Upload**

The display should light up and show "ALT / 1200" immediately after upload.

### 3.3 Verify with the serial monitor (optional)

Open **Tools → Serial Monitor**, set baud rate to **9600**. You should see:

```
READY
```

Type commands to test without Air Manager running (see section 12).

---

## 4. Air Manager setup

### 4.1 Import the instrument

1. Open Air Manager
2. Go to **Library → Import instrument**
3. Select the `GTX330_AirManager/` folder
4. The instrument **GTX330 Transponder** will appear in your library

### 4.2 Add to a panel

1. Create or open a panel in Air Manager
2. Drag **GTX330 Transponder** onto the panel canvas
3. Resize it to a small tile — it has no visual of its own; it is a pure logic bridge

### 4.3 Configure the serial port

1. With the instrument selected, open the **Hardware** tab
2. Add a **Serial** component
3. Set **Port** to the COM port of your Arduino (e.g. `COM3` on Windows, `/dev/ttyUSB0` on Linux)
4. Set **Baud rate** to `9600`
5. Set the component **Label** to exactly `GTX330` (case-sensitive — it must match the Lua script)

### 4.4 Connect to X-Plane

1. Start X-Plane
2. In Air Manager, click **Fly** to activate the panel
3. The Arduino will send `READY` on startup; Air Manager will push the current X-Plane transponder state to the display within one second

---

## 5. Display overview

```
┌──────────────┬──────────────────────────────┬──────────────────┐
│  MODE        │  SQUAWK              [badge]  │  FLTIME / UTC    │
│  ──────────  │  ────────────────────────────│  ──────────────  │
│              │                              │                  │
│   [ ALT ]    │          1  2  0  0          │   01:23:45       │
│              │                              │                  │
│  REPLY  □    │                              │   GTX 330        │
└──────────────┴──────────────────────────────┴──────────────────┘
```

| Area | Content |
|---|---|
| **Mode box** (left) | Current transponder mode: OFF / STBY / ON / ALT |
| **REPLY indicator** | Small square that blinks to simulate ATC interrogation replies |
| **IDENT indicator** | Replaces REPLY; text "IDENT" flashes at 4 Hz for 18 seconds |
| **SQUAWK** (centre) | Large 4-digit squawk code. Digit being edited is shown inverted |
| **Badge** (top right of squawk area) | **VFR** box when squawk is 1200; flashing **EMRG** for emergency codes |
| **Time** (right) | Either FL TIME (flight timer) or UTC — switchable |
| **GTX 330** | Branding label, bottom right |

---

## 6. Controls reference

| Control | Action |
|---|---|
| **OFF** button | Sets transponder to OFF. Display dims to show only "OFF". Flight timer stops. |
| **STBY** button | Standby — transponder is powered but not replying to ATC. Timer stops. |
| **ON** button | Active — transponder replies to interrogations. Flight timer runs. |
| **ALT** button | Altitude encoding active — transponder includes Mode-C altitude in replies. Flight timer runs. |
| **IDENT** button | Sends a special ident pulse to ATC. "IDENT" flashes on the display for 18 seconds. |
| **VFR** button | Instantly sets squawk to **1200** (standard VFR code). Writes to X-Plane. |
| **FLT/UTC** button | Toggles the time display between flight timer and UTC clock. |
| **CLR FT** button | Resets the flight timer to 00:00:00. |
| **Encoder — turn** | Enters squawk edit mode and changes the highlighted digit (0–7). |
| **Encoder — push** | Advances to the next squawk digit. After the 4th digit the new code is committed. |

---

## 7. Normal operation

### Typical flight sequence

| Phase | Setting | Notes |
|---|---|---|
| Before engine start | **STBY** | Transponder powered but silent |
| Taxi / ready to depart | **ON** or **ALT** | As required by local ATC procedures |
| Airborne | **ALT** | Standard — provides altitude to ATC |
| Inbound / parking | **STBY** or **OFF** | As required by ATC |

### Mode indicator

The current mode is always shown in the left box:

- **STBY** — standby, receiver on, no transmissions
- **ON** — replies to Mode A/C interrogations, no altitude
- **ALT** — replies to Mode A/C interrogations with altitude (Mode C)
- **OFF** — display shows only "OFF", all other areas blank

### Squawk 1200

When squawk 1200 is set (standard VFR code in the USA), a **VFR** badge appears in the squawk area as a visual reminder that you are on the VFR code.

---

## 8. Squawk entry

The rotary encoder is used to enter a new squawk code one digit at a time.

### Step-by-step

1. **Turn** the encoder in either direction  
   → Edit mode activates automatically. The **first digit** is highlighted (white box, black digit).

2. **Turn** clockwise to increase the digit (0 → 1 → … → 7 → 0)  
   **Turn** counter-clockwise to decrease (0 → 7 → 6 → … → 0)  
   Digits wrap around; valid values are **0 through 7** only (octal transponder code).

3. **Push** the encoder to accept the current digit and move to the **next** one.  
   The highlight moves right.

4. Repeat for digits 2, 3, and 4.

5. **Push** after the 4th digit to **commit** the code.  
   The new squawk is sent to X-Plane immediately.

### Auto-commit

If you stop interacting with the encoder for **5 seconds**, the code is committed automatically at whatever state it is in. This prevents the display from staying in edit mode indefinitely.

### Cancelling

There is no explicit cancel. If you want to revert, wait for auto-commit and then re-enter the original code, or let X-Plane push the correct code back (it will on the next dataref update).

---

## 9. Special squawk codes

| Code | Meaning | Display |
|---|---|---|
| **1200** | VFR (USA standard) | **VFR** badge |
| **7700** | Emergency | **EMRG** badge flashing |
| **7600** | Radio failure | **EMRG** badge flashing |
| **7500** | Hijacking | **EMRG** badge flashing |

The flashing EMRG badge alternates every 250 ms. It is purely a visual reminder on the panel — the appropriate squawk code is still transmitted to ATC through X-Plane.

---

## 10. Time display

The right section of the display shows one of two timers. Press **FLT/UTC** to switch between them.

### FL TIME — flight timer

- Counts up in HH:MM:SS format
- Runs only when mode is **ON** or **ALT**
- Pauses automatically when switching to STBY or OFF
- Resumes when returning to ON or ALT
- Resets to 00:00:00 with the **CLR FT** button
- Sourced from X-Plane's `sim/time/total_flight_time_sec` dataref when connected

### UTC — Zulu time

- Shows current UTC (Zulu) time in HH:MM:SS
- Sourced from X-Plane's `sim/time/zulu_time_sec` dataref (X-Plane simulated time, not wall clock)
- Updates every second

### Time smoothing

Between X-Plane updates the Arduino advances both timers locally using its own 1-second tick. This keeps the display smooth even if Air Manager is busy or momentarily disconnected.

---

## 11. IDENT function

IDENT causes the transponder to transmit a special pulse that makes your return distinct on the ATC radar scope for approximately 18 seconds.

### To trigger IDENT

Press the **IDENT** button.

- In X-Plane the command `sim/transponder/transponder_ident` is executed
- "IDENT" replaces the REPLY indicator in the mode box and flashes at 4 Hz
- After **18 seconds** the IDENT indication extinguishes automatically

> IDENT is only effective when mode is ON or ALT. If pressed while in STBY or OFF, the display will still show the IDENT indication locally but no ATC transmission occurs in X-Plane.

---

## 12. Standalone mode (no X-Plane)

The panel works without X-Plane and Air Manager running. In standalone mode:

- The display operates normally at the last known or default state
- Mode buttons, VFR, CLR FT, FLT/UTC, and the encoder all work
- The flight timer and UTC clock advance using the Arduino's internal tick
- Changes are **not** synced to any simulator

You can also control the panel directly via the USB serial port at 9600 baud using a terminal program (Arduino Serial Monitor, PuTTY, etc.):

| Serial command | Effect |
|---|---|
| `MODE:ALT` | Set mode to ALT |
| `MODE:ON` | Set mode to ON |
| `MODE:STBY` | Set mode to STBY |
| `MODE:OFF` | Set mode to OFF |
| `SQWK:7000` | Set squawk to 7000 |
| `UTC:14:30:00` | Set UTC time |
| `FLTM:01:15:00` | Set flight timer to 1h 15m |
| `DISP:FT` | Show flight time |
| `DISP:UTC` | Show UTC |
| `IDENT:1` | Activate IDENT indicator |
| `IDENT:0` | Deactivate IDENT indicator |

All commands are newline-terminated. The Arduino echoes nothing in response — changes appear immediately on the display.

---

## 13. Troubleshooting

### Display stays blank after upload

- Check VCC wiring — SSD1322 modules often require 3.3 V, not 5 V
- Verify all five SPI pins (47–51) are connected and not swapped
- Confirm the U8g2 library is installed (Library Manager)
- If your display is not the NHD variant, try changing the constructor in the `.ino` to `U8G2_SSD1322_ZJY_256X64_F_4W_SW_SPI`

### Display shows garbled content

- CS or DC line is floating or connected incorrectly
- Swap CS and DC if they appear reversed

### Encoder direction is inverted

- Swap the A and B wires at the Arduino (pins 2 and 3)
- Alternatively, change `encDelta++` and `encDelta--` in `ISR_encoder()` in the sketch

### Encoder skips digits or is erratic

- Add 100 nF decoupling capacitors between each encoder output and GND
- Keep encoder wires short and away from power lines

### Air Manager does not connect to the Arduino

- Confirm the COM port is correct (Device Manager on Windows, `ls /dev/tty*` on Linux)
- Confirm the Serial component label in Air Manager is exactly `GTX330`
- Close any other program that may be holding the COM port (Arduino Serial Monitor)
- Unplug and replug the Arduino USB cable to reset the connection

### X-Plane changes do not appear on the display

- Confirm X-Plane is running and a flight is loaded (datarefs are inactive on the main menu)
- Click **Reload** on the instrument in Air Manager's panel designer to restart the Lua script
- Open Air Manager's developer console (if available) and look for Lua errors

### Squawk committed to X-Plane is wrong after encoder entry

- Ensure you push the encoder after the 4th digit, or wait 5 seconds for auto-commit
- If digits show values above 7, the encoder may be bouncing — add debounce capacitors (see above)

### IDENT does not expire

- Verify X-Plane is running and connected to Air Manager; IDENT expiry is tracked via the UTC dataref tick
- In standalone mode, IDENT expires after exactly 18 seconds based on Arduino uptime regardless of X-Plane

### Flight timer does not run

- Ensure mode is **ON** or **ALT** — the timer is paused in STBY and OFF
- If connected to X-Plane, the timer is sourced from `sim/time/total_flight_time_sec`; it will only advance while a flight is active in the simulator
