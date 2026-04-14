--[[
  Air Manager 4.x instrument manifest
  Place this file together with instrument.lua in the same folder,
  then import the folder as a custom instrument in Air Manager.
--]]

return {
  name        = "GTX330 Transponder",
  description = "Garmin GTX330 Mode-C transponder emulator. "
             .. "Drives an Arduino Mega 2560 + SSD1322 OLED 256x64 panel.",
  version     = "1.0",
  author      = "",
  sim         = "xplane",    -- change to "all" to show for other sims too
}
