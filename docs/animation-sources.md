# Animation sources

`assets/claude-desktop-pet/` holds 34 top-level SVG animations copied from the
local Claude Desktop Pet checkout. `assets/mascot-studio/` holds 62 copied from
the local Mascot Studio checkout. Their original NOTICE files are alongside
the assets. Three compatible SVGs from Mascot Studio’s `reference` directory are bundled as well. The converter accepts these 99 discrete rectangle
animations and removes 31 exact duplicates after rendering, leaving 68 unique
scenes in `firmware/src/pet_animations.h`.

The nine original Pocket scene names remain stable. Other scenes are named
after their source and SVG filename. While Clawd is content or happy, the
firmware rotates through calm idle scenes every 12 seconds. Walking and other active scenes are excluded from idle. Sleeping Clawd
rotates through sleep and nap scenes. Feed, pet, and chase interactions take
priority over that rotation. The existing Clawd animation catalog also
supplies `walking` for chase and `jumping happy` for a completed game.

Regenerate the bundled catalog with:

```sh
python3 tools/convert_pet_svg.py
```

The copied source projects' notices do not establish redistribution rights
for the character artwork. Keep this repository private until those rights
are clarified. The converter itself uses only Python's standard library.

The original SVGs use CSS visibility animation over authored rectangle frame groups. LVGL on this MCU does not play those CSS animations directly. The converter samples the rectangles on a 2.5-unit grid, twice the previous resolution, keeping matching eyes and hands symmetric in the compiled frames. The source SVGs remain bundled for reference.
