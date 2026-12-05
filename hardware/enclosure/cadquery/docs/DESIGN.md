# Design notes (Rev B)

Rev B changes from Rev A: the front panel layout now follows the team's DIY model. The LCD sits on the left and the existing indicator board is turned 90°, so the 4 LEDs form a vertical column on the right (L1 at the bottom, L4 at the top, read like a water gauge), with the buzzer below them. The enclosure grew from 134 × 124 to 152 × 114 mm to fit this landscape layout. Everything else (joint, mounting, sensor kit) is unchanged.

## Architecture

**Enclosure (152 × 114 × 68 mm, two printed shells split at Y = 34 mm)**

- **Front cover (FA-100).** It carries everything the user sees:
  - The 20×4 LCD sits on 4 printed stand-offs (M2.5 self-tappers) behind an 80 × 29 mm chamfered window.
  - An optional 1.5 mm clear lens is glued in a pocket behind the window.
  - The indicator board has no mounting holes, so it rests against 4 front stops and is held by 2 vertical printed clamp bars (FA-110 / FA-111). The 4 LEDs sit in ø5.4 windows in a vertical column, each with its level label to the right, and the buzzer faces a 13-hole grille below them.
  - Labels (FLOODALERT, FLOOD EARLY-WARNING MONITOR, WASPADA / SIAGA / S.TINGGI / BAHAYA, L1–L4, ALARM, SENSOR, USB 5V) are engraved 0.6 mm deep and filled by a white inlay. A cyan accent ring frames the LCD.
- **Rear base (FA-200).** It carries the ESP32 and the wall mounting:
  - The ESP32 sits on 4 stand-offs (6 mm), component side facing the back plate, with its USB-C port pointing down through a 14 × 8.5 mm floor slot. You can plug in without opening the box.
  - The bottom has a PG7 cable gland for the 5-core sensor cable and 3 condensation vents.
  - The back has 2 keyholes plus 2 anti-lift screw holes.
- **Joint.** A 1.2 × 3 mm tongue on the base sits inside the cover walls to form a labyrinth. An optional 1.5 mm cord gasket can go in the parting line. 4 × M3 × 35 socket-head screws run from the front into heat-set inserts in the base. Removing them lifts the whole front assembly off for service. Dupont jumpers with a service loop connect the two halves.

**Splash strategy (not a rating).** All openings face down. The labyrinth joint and the lens keep falling water out. The box mounts on a wall *above* the flood level, and the sensor cable runs downward and forms a drip loop before entering the gland. This is a design intent only: nothing has been tested and **no IP rating is claimed.**

**Water-level sensor (FA-300 kit)**

- The existing hand-etched 4-level PCB is kept unchanged (the brief says not to replace the sensor type).
- **Head (FA-310).** The top 18 mm of the board is captured in the head, which is filled with epoxy or neutral-cure silicone to seal the solder joints. A cable boss with strain-relief ribs takes the 5-core cable.
- **Guard (FA-320).** A slotted, open-bottom sleeve protects the electrodes from debris while letting water in. An L1 datum mark is moulded on the side.
- **Rail (FA-330).** A 60 × 220 mm plate with two M4 slots gives about ±60 mm of height adjustment. It fixes to the channel wall with 2 anchors and 8 mm spacers.

## Engineering validation (summary of `validation_results.md`)

`cad/validate.py` checks the real solids, not the drawings.

| Requirement | Result |
|---|---|
| ESP32 fits | PASS: 24.4 mm side margin, 0.35 mm module-to-stand-off clearance |
| LCD fits its opening | PASS: view area 76 × 25.2 < window 80 × 29 < bezel 97 × 40 (bezel edge hidden) |
| LED and buzzer mounting | PASS: LED domes 0.8 mm clear of the windows; buzzer 0.5 mm behind the front plate |
| USB access | PASS: plug overmould clears the floor slot by 0.8 / 0.95 mm per side |
| Wiring clearance | PASS: Dupont housings ≥ 24 mm from the LCD backpack; sensor cable 30.8 mm from the ESP32 and clear of all solid parts |
| PCB mounting | PASS: ESP32 on stand-offs; LCD on stand-offs; indicator board on stops + clamps |
| Lid opens | PASS: the cover with LCD and board pulls straight off over 35 mm with no collision |
| Cable exits safely | PASS: PG7 nut clears the walls (28.1 mm) and the tongue (8 mm); exit faces down |
| Separation from water | By design: openings face down, box mounted above the flood line, cable drip loop. **Not tested.** |
| Printability | PASS: cover 152 × 34 × 114 and base 152 × 37 × 114 fit a 220 × 220 bed; no supports on the main faces |
| Interferences | **0 unexpected** across the full assembly |

## Known limitations and recommendations

1. **Photo estimates.** Every [PH] value must be measured before the first print. See `REFERENCE-ANALYSIS.md`.
2. **LED colour order.** The board is fitted white, yellow, green, red for L1–L4 (bottom to top on the DIY model). Green on L3 (S.TINGGI) contradicts the usual "green = safe" reading. The renders show the board as built. Recommendation: refit as **green, yellow, orange, red** (or cyan, yellow, orange, red) for L1–L4. The enclosure does not change.
3. **No IP rating, no electrical-safety claim.** The design resists splashes. It has not been tested for water ingress, and the USB supply and wiring have not been assessed.
4. **No `.blend` file.** Blender was not available in the build environment. Use the GLB exports (Blender imports glTF) or the STEP files.
5. **Rocker switch.** It is visible in one photo but not in the hardware list, so it is not modelled. See `REFERENCE-ANALYSIS.md` for where a cutout would go.
6. **Sensor electrochemistry.** Bare copper electrodes corrode in floodwater and will drift over time. Tinning or a gold finish would help, but the sensor type itself is kept as specified.
7. **ESP32 clones vary.** Hole pitch and USB position can differ by about 1 mm. Check your board against sheet 3 of the drawings.
