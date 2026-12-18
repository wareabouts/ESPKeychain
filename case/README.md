# ESPKeychain · Square case

**51 × 51 × 19.4 mm** with a 1.15 mm proud action cap. The 34 × 47 mm OLED board sits between two side rails. The upper right corner of the front holds the keyring. The window is centered horizontally and 2.87 mm above the shell center to follow the active pixels.

[Rotate the assembly](Preview.html) · [Print the full-size fit sheet](Fit-sheet.pdf) · [Open the four-part plate](print/ESPKeychain.3mf) · [Inspect the assembly in Blender](Assembly.glb)

![The modeled front, action button, top switch and left-side USB opening](Case.png)

## Check before printing

This is a **first fit** based on the [wiring layout](../Wiring.html). Print the [sheet](Fit-sheet.pdf) on US Letter at actual size. Check the 50 mm bar. Compare the glass-to-USB depth, switch, button and port centers and the two XIAO service buttons with the finished soldered stack. Keep the display header at the top. The rear view mirrors the front.

| Feature | Design allowance |
| --- | --- |
| PCB | 0.28 mm per edge. The front supports the exposed PCB ends and clears the header solder, flex and glass. |
| OLED | 26.86 mm square at the masking edge, 28.86 mm at the face. Nominal glass clearance is 0.35 mm. |
| USB-C | 15.1 × 7.7 mm rounded opening. Socket sits 6.73 mm inside the left edge. Checked with a 14 × 7 mm cable shoulder. |
| Action cap | Ø5.2 mm in a Ø5.8 mm split guide. Captive flange and 0.20 mm nominal gap to the plunger. |
| Slide | 5.64 × 2.8 mm slot with a flared approach for the 2 mm throw. The bare stem is nominally 0.1 mm below the edge. |
| Keyring | Ø4.4 mm bore and a shorter exit through the right side. A cord can use the full bore. |
| Rear service | Two Ø2.92 mm openings. Viewed from behind, RESET is above USB and BOOT below it. Verify the actual centers before using a blunt plastic probe. |

## Piezo on the back cover

In [Exploded view](Preview.html), rotate toward the inside of the back half. The optional **27 mm × 0.4 mm** disc travels with the lid. The viewer hides the two leads while the halves are separated. Use [Sound in the wiring study](https://wareabouts.github.io/ESPKeychain/Wiring.html#sound) to see their route.

With the USB connector on the right in rear view, measure from the **OLED PCB's upper-left corner**. The disc centre sits 19.4 mm right and 33.45 mm down. Transfer the position to the inside of the back cover, accounting for the mirror when you flip the lid. The [full-size guide](../Fit-check.html) includes the outline. The printed shell is unchanged.

Use four 1.4 mm thick insulating pads around the brass rim. Face the ceramic and shallow solder joints toward the lid, leave the centre free and cover the pack-facing brass with smooth insulating film. The model assumes 0.1 mm film and leaves about 2.7 mm to the nominal pack. Only **0.33 mm** separates the rim from the lower wall and **0.35 mm** from a support. Check lead bends and insulation by R4, where the nominal gap to the film is under 0.2 mm.

Dry-fit with a dummy pack, route slack along the side and verify the lid seats without pressure. If anything touches the pouch or interferes with the required expansion space, reposition the assembly, deepen the lid or omit the disc. Keep the piezo supported entirely by the lid. [Wiring and USB test](../docs/hardware.md#optional-piezo) · [Cell clearance guidance](https://www.jauch.com/downloadfile/5c8fa8421814625c73ecb3a6beacac920/white_paper_guide_to_the_design_of_lipo_batteries_02-2019_en.pdf#page=7)

## Plate and hardware

Import the [3MF](print/ESPKeychain.3mf) as separate objects at **100%**. It contains geometry and placement only. Pick your Bambu Lab P1S and PLA preset in the slicer. For a 0.4 mm nozzle, my first trial would use 0.16 mm layers, four walls, five top and bottom layers, 20% infill and supports off. Inspect the screw counterbore bridges and the thin divider in layer preview. Use a calibrated first layer. Keep seams away from the button bore and PCB seats.

| Part | Face on bed | What to look for |
| --- | --- | --- |
| [Front](print/Front.stl) | Outer display face | Window opens out toward the bed. Two locating collars point up. |
| [Back](print/Back.stl) | Outer back | Support fingers point up. Two short bridge steps sit inside each screw seat. |
| [Button](print/Button.stl) | Wide flange | Button tip points up. Print separately in an accent color if desired. |
| [Divider](print/Divider.stl) | Smooth pack face | Four small feet point up. The finished web is 0.64 mm thick. |

Use **four M2 × 10 mm thread-forming screws for plastic**, measured under the head. Target a pan head up to Ø4.1 × 1.7 mm. The front has Ø1.75 mm blind pilots. Trial-fit a screw in the empty case by hand. If it binds or the PLA starts to whiten, stop and match the pilot to your screw and printer. No inserts are modeled.

## Fit the wired assembly

1. Dry-fit both empty halves and the cap. Clear seam bumps and burrs away from the electronics. With the front face down and header edge at the top, the eyelet is on your **left** and the USB opening is on your **right**.
2. Lay the button in the split guide with its wide flange inside. Hold the flange against the outer shoulder while seating the assembly. The cap must slide freely. The switch itself provides the return spring once fitted.
3. The case preview shows the printed battery divider. Use **one** separator. Its feet face the OLED PCB, the smooth surface faces the pack, and the notch clears the battery leads beside the button. Position it under the pack before lowering the wired assembly. Its ears sit on both case ledges. If the pack is already fixed over a separator, compare its thickness, insulation and support first. Stop if the printed plate would require prying on the cell.
4. Seat the PCB without pressing on the glass. Keep the pack leads in the side channel and both switch rows clear of the rear fingers. Check the [through-hole parts](../docs/battery.md#through-hole-fit) between the slide and button. C1 and the leads overhang the 8 × 5 mm base. The model leaves 0.55 mm between R3 and the lid. Insulate the BAT+ sense wire where it passes BAT− and dry-fit before connecting a battery. The model assumes the boards and controls are already supported at their wired heights. If a part floats, support it independently before relying on the rear stops.
5. Keep the pack secured against movement with a pack-approved attachment and leave the specified expansion clearance. The lid must sit down on its own without squeezing the pack or bending a board. Reopen it if it rocks. Look first at solder, lead loops, the divider and the XIAO stops. **Never pull a gap closed with screws.** See [Jauch's enclosure guidance, pages 7–8](https://www.jauch.com/downloadfile/5c8fa8421814625c73ecb3a6beacac920/white_paper_guide_to_the_design_of_lipo_batteries_02-2019_en.pdf#page=7).
6. Check the slide at both ends, cap return, screen perimeter and full USB insertion. With the rear aligned on its collars, install the screws gently in opposite corners. Retest the controls, then thread a cord or a thin split ring through the face and out the side. The modeled ring has 25 mm outside diameter and 1.6 mm wire. Check the printed web for cracks before carrying.

## If the first print needs adjustment

- **A row is hidden or a glass border shows.** Center the board on the paper mask. Adjust `PIXEL_X` and `PIXEL_Y` for measured offset. Keep the narrow opening matched to the active square.
- **The button stays pressed.** Check that the body is seated against its rear stop. Move `BUTTON_END` toward a more negative X to shorten the cap. If the cap slides freely but cannot click, lengthen it toward the button in small steps.
- **A port or switch misses its opening.** Adjust the matching Y or X and Z centers in [case.py](source/case.py) using the rear view. Z is measured from the back surface of the OLED PCB. Subtract 2.85 mm from glass-referenced depths for this stack. If a fixed rear stop also moves, update its footprint.
- **A corner will not close.** Look for a raised seam, misaligned collar or stray lead. Compare the open-back preview and the underside of the cover before changing a stop. Leave the battery pocket free of hard packing material.

## Files and validation

The still above uses the actual assembled triangles with illustrative sand pixels. The GLB includes electronics for inspection. Print only the files under `print/`.

Run from the ESPKeychain project root using Python 3 with the standard library. No CAD packages are needed.

```sh
/usr/bin/python3 -B -s case/source/case.py
/usr/bin/python3 -B -s case/source/validate.py
```

The first command rebuilds the assembly, offline viewer, paper template, four individual STLs and plate from the case parameters and [original board geometry](../design/build.py). The PNG is a static illustration. It checks connected closed meshes, winding, positive volume, STL round trips, 3MF geometry and plate spacing. The second tests the seated assembly against the modeled components, wires, moving controls, screen, cable, service probes, screw gauges and ring. The gauges are independent reference dimensions. For a different build, update the reference assembly and gauges to match the real measurements.

Digital checks do not establish physical fit, thread grip, keyring strength or battery clearances on the actual build. The assembled prototype, printer, filament and cable were not measured.
