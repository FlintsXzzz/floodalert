# Printing and assembly

## Print settings (FDM, 0.4 mm nozzle)

| Setting | Value |
|---|---|
| Material | ASA (outdoors, UV-stable) or PETG (sheltered). PLA only for test fits |
| Layer height | 0.2 mm (0.16 mm for the cover if you want crisper labels) |
| Walls / top / bottom | 6 perimeters (2.4 mm) / 5 / 5 |
| Infill | 30 % gyroid |
| Supports | None needed in the stated orientations |

| Part | Orientation |
|---|---|
| Cover | Front face on the bed: labels and the window chamfer print cleanly |
| Base | Back plate on the bed: keyhole channels and tongue print without supports |
| Clamp bars | Flat side down |
| Sensor head | Cable boss up |
| Sensor guard | Upright, open end down |

**Two colours.** Either print the label and accent inlays as separate white and cyan parts and press or glue them into the 0.6 mm engraving, or use a multi-material printer (swap filament for the first 0.6 mm of the cover), or paint-fill the engraving and wipe the face.

**Do a test print first.** Print a thin slice of the cover's LED/LCD area in PLA and hold it against the real boards before printing the full parts.

## Assembly

1. **Inserts.** Press the 4 M3 heat-set inserts into the base corner bosses with a soldering iron at about 230 °C.
2. **Lens (optional).** Glue the 1.5 mm lens into the pocket behind the LCD window with a thin bead of clear silicone.
3. **LCD.** Fasten it to the 4 cover stand-offs with M2.5 × 6 self-tappers. The I²C backpack faces the wall.
4. **Indicator board.** Push the LEDs into their windows (adjust the LED lead length so the domes sit just behind the front face), rest the board on its 4 stops, then fit the top and bottom clamp bars with M3 × 8 self-tappers. Do not over-tighten: the bars only need to stop the board moving.
5. **ESP32.** Fasten it to the base stand-offs, component side towards the back plate, USB-C pointing down into the floor slot.
6. **Gland.** Fit the PG7 gland in the bottom hole and tighten the lock-nut from inside.
7. **Sensor.**
   1. Solder the 5-core cable to the sensor PCB pads: green L1, yellow L2, orange L3, red L4, brown COM.
   2. Slide the board into the head, pass the cable through the boss and fill the cavity with potting.
   3. Let it cure, then clip on the guard.
8. **Wiring.** Pass the sensor cable through the gland, leaving a drip loop outside. Connect the sensor cable, LCD and indicator board to the ESP32 with the Dupont jumpers, leaving a 60–80 mm service loop. Tighten the gland.
9. **Close.**
   1. Lay the optional gasket cord around the tongue.
   2. Fit the cover straight on (it is guided by the tongue).
   3. Tighten the 4 × M3 × 35 screws evenly.
10. **Mount.**
    1. Fix 2 wall screws at an 80 mm spacing and hang the box on the keyholes.
    2. Add the 2 lower anti-lift screws.
    3. Mount the box **above** the highest expected water level.
11. **Sensor height.**
    1. Fix the rail to the channel wall with the spacers.
    2. Set the head height with the M4 thumbscrews so the L1 tip sits at the chosen warning level (in the installation scene, 60 mm above the channel floor).
    3. Record the four resulting alarm heights.
12. **Power.** Plug the USB-C cable in from below, again with a drip loop.
