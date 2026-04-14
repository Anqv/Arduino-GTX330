# GTX330 Transponder Panel — Setup Guide

Step-by-step instructions to go from an empty bench to a fully working panel connected to X-Plane. Follow the sections in order.

---

## Step 1 — Install software prerequisites

### Arduino IDE

1. Download **Arduino IDE 2.x** from [arduino.cc/en/software](https://www.arduino.cc/en/software)
2. Install and launch it

### U8g2 display library

1. In Arduino IDE open **Sketch → Include Library → Manage Libraries…**
2. Search for **U8g2**
3. Select the entry by **olikraus** and click **Install**

### Air Manager

1. Download **Air Manager 4.x** from [siminnovations.com](https://www.siminnovations.com)
2. Install and activate your licence

### X-Plane plugin (if not already installed)

Air Manager ships with an X-Plane plugin. If you have never connected Air Manager to X-Plane before:

1. In Air Manager go to **Settings → Simulators → X-Plane**
2. Click **Install plugin** and follow the instructions
3. Restart X-Plane — the plugin loads automatically on each subsequent launch

---

## Step 2 — Wire the hardware

Work through each subsection before powering anything on.

### 2a — Display (SSD1322 OLED 256×64)

| Display pin | Arduino Mega pin |
|---|---|
| CS | 47 |
| DC | 48 |
| RES | 49 |
| SDA (MOSI) | 50 |
| SCK | 51 |
| VCC | **3.3 V** (check your module datasheet — do not use 5 V if marked 3.3 V) |
| GND | GND |

### 2b — Rotary encoder

| Encoder pin | Arduino Mega pin |
|---|---|
| A (CLK) | **2** (must be pin 2 — hardware interrupt) |
| B (DT) | **3** (must be pin 3 — hardware interrupt) |
| SW (push) | 4 |
| + / VCC | 5 V |
| GND | GND |

### 2c — Push buttons

Wire each button with one leg on the Arduino pin and the other leg on GND.  
No resistors are needed — the firmware uses the built-in pull-up resistors.

| Button label | Arduino Mega pin |
|---|---|
| OFF | 22 |
| STBY | 23 |
| ON | 24 |
| ALT | 25 |
| IDENT | 26 |
| VFR | 27 |
| FLT / UTC | 28 |
| CLR FT | 29 |

### 2d — Wiring checklist

Before connecting USB, verify:

- [ ] All display SPI lines are connected (5 wires)
- [ ] Display VCC is on the correct voltage rail for your module
- [ ] Encoder A and B are on pins 2 and 3 specifically
- [ ] All 8 button second legs are connected to GND (not to each other)
- [ ] No bare wire ends that could short to the Arduino board

---

## Step 3 — Upload the firmware

1. Connect the Arduino Mega to your PC with a USB cable
2. Open **`Arduino_GTX330_test.ino`** in the Arduino IDE
3. Go to **Tools → Board** and select **Arduino Mega or Mega 2560**
4. Go to **Tools → Processor** and select **ATmega2560**
5. Go to **Tools → Port** and select the COM port that appeared when you plugged in the Arduino  
   *(Windows: Device Manager → Ports; macOS/Linux: `/dev/cu.usbmodem…` or `/dev/ttyUSB0`)*
6. Click the **Upload** button (→)
7. Wait for "Done uploading" in the status bar

### Verify the upload

The OLED display should turn on and show:

```
┌──────────┬──────────────┬────────────┐
│  ALT     │    1200      │  00:00:00  │
│  REPLY □ │    [VFR]     │  GTX 330   │
└──────────┴──────────────┴────────────┘
```

If the display stays dark, see the Troubleshooting section of the User Guide.

---

## Step 4 — Test buttons and encoder (no X-Plane needed)

Before setting up Air Manager, confirm all controls work.

1. Open **Tools → Serial Monitor** in the Arduino IDE (baud rate: **9600**)
2. Press each mode button — the mode box on the display should change and the Serial Monitor should show lines like:
   ```
   BTN:ALT
   BTN:STBY
   ```
3. Press **VFR** — squawk should change to 1200 and Serial Monitor shows `BTN:VFR` then `SQWK:1200`
4. Turn the encoder — the display enters edit mode with the first digit highlighted
5. Push the encoder four times — the code is committed and `SQWK:XXXX` appears in the Serial Monitor
6. Press **IDENT** — "IDENT" flashes in the mode box for 18 seconds
7. Press **FLT/UTC** — the right display panel toggles between FLTIME and UTC
8. Press **CLR FT** — the flight timer resets to 00:00:00

Close the Serial Monitor before proceeding. Air Manager cannot open the COM port while it is held by another program.

---

## Step 5 — Import the Air Manager instrument

1. Open Air Manager
2. Go to **Library** (left sidebar)
3. Click **Import instrument** (folder icon or menu)
4. Navigate to and select the **`GTX330_AirManager`** folder  
   *(the folder containing `instrument.lua` and `manifest.lua`)*
5. The instrument **GTX330 Transponder** now appears in your library under Custom

---

## Step 6 — Create or open a panel and add the instrument

1. Go to **Panels** in Air Manager
2. Create a new panel or open an existing one
3. Drag **GTX330 Transponder** from the library onto the panel canvas
4. The tile can be small — it has no graphical display of its own

---

## Step 7 — Configure the serial connection

This step links Air Manager to the Arduino's USB serial port.

1. Click the **GTX330 Transponder** tile to select it
2. Open the **Hardware** tab (or Properties → Hardware, depending on AM version)
3. Click **Add hardware component** → select **Serial**
4. Configure the serial component:

   | Setting | Value |
   |---|---|
   | **Label / Name** | `GTX330`  ← must be exactly this, case-sensitive |
   | **Port** | The Arduino's COM port (same one used in Step 3) |
   | **Baud rate** | `9600` |

5. Click **OK** / **Save**

---

## Step 8 — Connect to X-Plane and verify

1. Start **X-Plane** and load any aircraft on any airport
2. In Air Manager click **Fly** to activate the panel
3. Watch the OLED display — within 1–2 seconds it should update to show:
   - The transponder mode that X-Plane currently has set
   - The squawk code from X-Plane
   - The current X-Plane Zulu (UTC) time
4. In X-Plane go to the transponder (or use the **Equipment → Transponder** dialog if your aircraft has one) and change the squawk code — the OLED display should update immediately
5. Press the **ALT** button on the panel — X-Plane's transponder should switch to ALT mode

If the display updates correctly in both directions, setup is complete.

---

## Step 9 — Save the Air Manager panel

1. In Air Manager click **Save** (or **File → Save panel**)
2. Name the panel (e.g. "GTX330 Panel")
3. Next time you launch Air Manager this panel will be available in the **Panels** list

---

## Quick-start checklist (summary)

- [ ] Arduino IDE installed
- [ ] U8g2 library installed
- [ ] Air Manager installed and licensed
- [ ] X-Plane plugin installed in Air Manager
- [ ] Display wired (pins 47–51 + power)
- [ ] Encoder wired to pins 2, 3, 4
- [ ] All 8 buttons wired to pins 22–29 with other leg to GND
- [ ] Firmware uploaded (board = Mega 2560)
- [ ] Display shows ALT / 1200 after upload
- [ ] Button and encoder tests pass in Serial Monitor
- [ ] Serial Monitor closed before opening Air Manager
- [ ] GTX330_AirManager folder imported into Air Manager library
- [ ] GTX330 Transponder tile added to panel
- [ ] Serial component added: label `GTX330`, correct COM port, 9600 baud
- [ ] Panel active in Fly mode with X-Plane running — bidirectional sync confirmed
