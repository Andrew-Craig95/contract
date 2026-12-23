# Contract: Exchange — visual direction (v21 historical)

> v22 supersedes v21's box-only collision and cosmetic armour. See [movement and hit geometry](MOVEMENT_AND_HITBOXES.md). The following previews and batching counts describe v21.

**Professional competing crews, contemporary financial infrastructure, readable tactical silhouettes.** Rather than copy another shooter's visual identity, Exchange uses a restrained clearing-house and service-district palette: stone, steel, warm bronze, industrial cladding and desaturated team identifiers.

## v19–v21

| Pass | Implementation |
| --- | --- |
| v19 / world | Beveled existing cover; four original seamless material families (diffuse, normal, roughness); segmented wall and counter surfaces; opaque security glazing; contrasting Records and Loading districts; physical signage; canopy trim and fixture housings; exterior office wings, towers and existing credited free scenery. |
| v20 / operators | Original multi-piece armour, webbing, radios, pouches, helmet/visor and pads on the existing skinned CC0 body. Team accents; improved glove and sleeve material. |
| v21 / feel | Material-only gun finish overrides, blended reload finger curls, proxy pitch and directional movement animations, reduced muzzle and tracer intensity, original banking/contract sounds with client confirmation, structured first-launch briefing and clearer HUD accents. |

The v18 round, cash, investor, mercenary and weapons mechanics are not redesigned in this branch. Static collision shape/transform signature was recorded using v18's main and Exchange map scripts and matches exactly. New visual pieces are non-colliding; bevels are constrained to original cover dimensions. Architecture is grouped by material and 18-metre sector, with 4,504 modular pieces consolidated to 338 batches/unmerged pieces (excluding existing cover, labels and imported props); this is a geometry measure, **not** an FPS benchmark.

## Art previews

These images are offline renders of the actual game geometry and approximate its materials and lighting. They are not screenshots of the Godot runtime. They deliberately show a prototype that still uses simple cover geometry and the existing low-poly character mesh.

![Exchange central clearing hall, offline geometry preview](images/exchange-art-preview.jpg)

![Contractor kit on existing character rig, offline geometry preview](images/operator-art-preview.jpg)

## Reproduce or iterate

The game needs only Godot 4.8 and the committed files. Python with NumPy/Pillow regenerates the textures; Python's standard library regenerates the notification WAVs. Blender 4.x is optional for offline previews; no purchase or external assets required.

```sh
python tools/generate_exchange_materials.py
python tools/generate_feedback_audio.py
godot --headless --path . --editor --import --quit
godot --headless --path . --script tools/art_preview.gd -- --preview=/tmp/exchange.json
blender -b --python tools/render_art_preview.py -- /tmp/exchange.json /tmp/exchange.jpg 4,1.75,9.5 0,1.2,0
godot --headless --path . --script tools/art_preview.gd -- --operator-preview --preview=/tmp/operator.json
blender -b --python tools/render_art_preview.py -- /tmp/operator.json /tmp/operator.jpg 2.9,1.35,3.7 0,0.76,0 --studio
```

## Playtest and limits

- No paid assets. All new textures, part geometry and notifications are original; existing third-party sources remain listed in CREDITS.md.
- The character rig and base animations, weapon meshes and gunshot recordings are retained. A ground-up replacement rig, bespoke animation library and advanced audio design are future art work.
- Actual Godot rendering and audio could not be inspected interactively in the headless build environment; the external previews approximate the result. Hardware frame times, enemy contrast, animation alignment and positional audio need player feedback.
- The two-process ENet regression verifies purchase, movement, cash and damage replication. It does not establish ten-player internet latency, balance, anti-cheat, or production readiness.
