--[[
  GTX330 Transponder — Air Manager 4.x Instrument
  =================================================
  Bridges X-Plane datarefs ↔ Arduino Mega via USB serial.

  SETUP IN AIR MANAGER
  ────────────────────
  1. In Air Manager, create a new instrument and load this Lua script.
  2. In the panel designer, add a "Serial" hardware component.
  3. Set its COM port to the Arduino's USB port (e.g. COM3 / /dev/ttyUSB0).
  4. Set baud rate: 9600.
  5. Set the component label to "GTX330"  ← must match hw_serial_add() below.
  6. Resize the instrument tile to minimal size (it has no visual; it is a
     pure logic bridge).

  X-PLANE DATAREFS USED
  ──────────────────────
  Read/subscribed:
    sim/cockpit/radios/transponder_mode       INT  (0=OFF 1=STBY 2=ON 3=ALT)
    sim/cockpit/radios/transponder_code       INT  (squawk integer, e.g. 1200)
    sim/time/zulu_time_sec                    FLOAT (UTC seconds since midnight)
    sim/time/total_flight_time_sec            FLOAT (total flight time seconds)

  Written:
    sim/cockpit/radios/transponder_mode       INT
    sim/cockpit/radios/transponder_code       INT

  Commands executed:
    sim/transponder/transponder_ident
--]]

-- ── Serial port ───────────────────────────────────────────────────────────────
-- Component label set in Air Manager panel designer
local serial = hw_serial_add("GTX330")

-- ── State cache (avoid resending unchanged values) ───────────────────────────
local cache = {
  mode      = "",
  squawk    = "",
  utcSec    = -1,
  flightSec = -1,
  dispMode  = "FT",
}

-- X-Plane integer → GTX330 mode string
local XP_TO_MODE = { [0]="OFF", [1]="STBY", [2]="ON", [3]="ALT", [4]="ALT" }
-- GTX330 mode string → X-Plane integer
local MODE_TO_XP = { OFF=0, STBY=1, ON=2, ALT=3 }

-- IDENT tracking (18-second window after trigger)
local ident_end_utc = nil    -- UTC second when IDENT expires

-- ── Serial send helper ────────────────────────────────────────────────────────
local function send(msg)
  hw_serial_write(serial, msg .. "\n")
end

-- ── State sync helpers ────────────────────────────────────────────────────────

local function push_mode(m)
  if cache.mode ~= m then
    cache.mode = m
    send("MODE:" .. m)
  end
end

local function push_squawk(xp_int)
  -- X-Plane stores squawk as plain integer (1200, 7700, etc.)
  local s = string.format("%04d", math.floor(xp_int))
  if cache.squawk ~= s then
    cache.squawk = s
    send("SQWK:" .. s)
  end
end

local function push_utc(sec_float)
  local s = math.floor(sec_float) % 86400
  if cache.utcSec ~= s then
    cache.utcSec = s
    local h  = math.floor(s / 3600)
    local m  = math.floor((s % 3600) / 60)
    local ss = s % 60
    send(string.format("UTC:%02d:%02d:%02d", h, m, ss))

    -- Check IDENT expiry against current UTC second
    if ident_end_utc and s >= ident_end_utc then
      ident_end_utc = nil
      send("IDENT:0")
    end
  end
end

local function push_flighttime(sec_float)
  local s = math.floor(sec_float)
  if cache.flightSec ~= s then
    cache.flightSec = s
    local h  = math.floor(s / 3600)
    local m  = math.floor((s % 3600) / 60)
    local ss = s % 60
    send(string.format("FLTM:%02d:%02d:%02d", h, m, ss))
  end
end

-- Force full re-sync (called on Arduino READY or X-Plane reconnect)
local function full_sync()
  cache.mode      = ""
  cache.squawk    = ""
  cache.utcSec    = -1
  cache.flightSec = -1
  -- Dataref callbacks will fire within ~1 s and push all values automatically.
  -- Explicitly push display mode so Arduino knows the toggle state.
  send("DISP:" .. cache.dispMode)
end

-- ── X-Plane dataref subscriptions ────────────────────────────────────────────

xpl_dataref_subscribe(
  "sim/cockpit/radios/transponder_mode", "INT",
  function(value)
    local m = XP_TO_MODE[value] or "OFF"
    push_mode(m)
  end
)

xpl_dataref_subscribe(
  "sim/cockpit/radios/transponder_code", "INT",
  function(value)
    push_squawk(value)
  end
)

xpl_dataref_subscribe(
  "sim/time/zulu_time_sec", "FLOAT",
  function(value)
    push_utc(value)
  end
)

xpl_dataref_subscribe(
  "sim/time/total_flight_time_sec", "FLOAT",
  function(value)
    push_flighttime(value)
  end
)

-- ── Incoming serial data from Arduino ────────────────────────────────────────

hw_serial_subscribe(serial, function(data)
  -- Strip whitespace / line endings
  data = data:match("^%s*(.-)%s*$")
  if data == "" then return end

  -- ── READY: Arduino booted; force re-sync ─────────────────────────────
  if data == "READY" then
    full_sync()
    return
  end

  -- ── BTN:<name> — hardware button press ───────────────────────────────
  if data:sub(1,4) == "BTN:" then
    local btn = data:sub(5)

    if btn == "OFF" then
      xpl_dataref_write("sim/cockpit/radios/transponder_mode", "INT",
                        MODE_TO_XP.OFF)

    elseif btn == "STBY" then
      xpl_dataref_write("sim/cockpit/radios/transponder_mode", "INT",
                        MODE_TO_XP.STBY)

    elseif btn == "ON" then
      xpl_dataref_write("sim/cockpit/radios/transponder_mode", "INT",
                        MODE_TO_XP.ON)

    elseif btn == "ALT" then
      xpl_dataref_write("sim/cockpit/radios/transponder_mode", "INT",
                        MODE_TO_XP.ALT)

    elseif btn == "IDENT" then
      -- Trigger IDENT in X-Plane
      xpl_command_once("sim/transponder/transponder_ident")
      -- Tell Arduino IDENT is active; schedule expiry via UTC tick
      send("IDENT:1")
      -- ident_end_utc = current UTC + 18 s
      -- We calculate from the last known cached UTC second
      ident_end_utc = (cache.utcSec >= 0)
                      and ((cache.utcSec + 18) % 86400)
                      or  nil

    elseif btn == "VFR" then
      -- Squawk 1200 (VFR)
      xpl_dataref_write("sim/cockpit/radios/transponder_code", "INT", 1200)

    elseif btn == "FLTUTC" then
      -- Toggle flight time / UTC display
      if cache.dispMode == "FT" then
        cache.dispMode = "UTC"
      else
        cache.dispMode = "FT"
      end
      send("DISP:" .. cache.dispMode)

    elseif btn == "CLRFT" then
      -- Reset the Arduino's local flight counter
      -- (X-Plane's total_flight_time_sec is not writable in standard datarefs)
      send("FLTM:00:00:00")
      cache.flightSec = 0
    end

    return
  end

  -- ── SQWK:<code> — squawk changed by hardware encoder ─────────────────
  if data:sub(1,5) == "SQWK:" then
    local code = data:sub(6)
    local n = tonumber(code)
    if n and n >= 0 and n <= 7777 then
      -- Validate: all digits must be 0-7
      local valid = code:match("^[0-7][0-7][0-7][0-7]$")
      if valid then
        xpl_dataref_write("sim/cockpit/radios/transponder_code", "INT", n)
        -- Update cache so we don't echo it back immediately
        cache.squawk = code
      end
    end
    return
  end
end)
