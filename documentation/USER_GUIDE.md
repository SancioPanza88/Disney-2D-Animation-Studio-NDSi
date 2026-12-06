# User guide

## 1. Getting it onto your DSi

1. Download `Disney2DAnimationStudio.nds` from the GitHub Actions
   artifact `Disney2DAnimationStudio-ndsi` of a green build (or your
   own build).
2. Copy it to the root of a FAT32 SD card.
3. Launch it with a homebrew loader: **Twilight Menu++** (recommended;
   DSi mode), an Unlaunch/exploit-menu setup, or a compatible NDS
   flashcard. A stock DSi cannot boot `.nds` files from the SD card
   itself — that is a console restriction, not an app bug.
4. The app creates `/DisneyStudio/` (with `projects/` and `exports/`)
   on first SD access. Your pictures can live anywhere on the card.

## 2. Screens at a glance

- **Top:** live preview of the animation (guides and project info
  overlaid; status messages appear along the bottom edge).
- **Bottom tabs:** `DRAW` drawing canvas · `LAYR` layers · `SPRT`
  sprite parts · `KEYS` keyframes · `FILE` SD browser · `PROJ`
  project/export/settings. UNDO/REDO sit at the top-right.
- **Timeline (bottom strip, always visible):** frame thumbnails
  (tap to select), transport (`< PLAY PAUSE STOP > LOOP FPS FLIP`),
  and frame operations (`ADD DUP DEL MV< MV> DUR- DUR+`).
  `DUR±` sets how many beats the selected frame stays on screen, so a
  frame can be held longer than 1/fps seconds.

Physical buttons: START play/pause, SELECT next tab, L/R or ◀▶ change
frame, ▲▼ change layer (browse in FILE), X/Y undo/redo, A mode primary
action, B cancel.

## 3. Traditional animation (DRAW tab)

Tools (top strip): **PEN** pencil · **BRU** brush (size stepper on the
left, radius 1–12) · **ERA** eraser · **LIN** line · **REC** rectangle
· **OVL** oval · **FIL** flood fill · **PIC** eyedropper · **SEL**
selection box · **MOV** move selection (or pan when nothing is
selected) · **ZOM** tap to cycle zoom 1×–4×, drag to pan · UND/RED.

- Left panel: Undo/Redo, brush size, zoom, onion-skin toggle.
- Right panel: current colour, R/G/B steppers (±4, hold to repeat),
  16 standard swatches and 8 custom swatches. Tapping a custom swatch
  selects it; the R/G/B steppers then edit that slot live.
- Under the canvas: **COPY / CUT / PASTE / CLR** operate on the SEL
  box. After pasting, MOV drags the region; releasing stamps it down.
- **Onion skin** draws previous frames in red and next frames in blue
  under/over your drawing. Counts (0–4) and strength are in PROJ.
- Everything goes onto the **active layer**; locked layers refuse
  edits. `CLR` asks for confirmation; every stroke is one undo step.

## 4. Timeline and playback

`ADD` inserts a blank frame after the current one, `DUP` duplicates
it, `DEL` asks first, `MV<>` swaps it with its neighbour. `PLAY`
animates on the top screen at the project FPS (tap the FPS number to
cycle 8/12/24/30/60 presets, or step ±1). `LOOP` wraps at the end.
`FLIP` is a flipbook: it alternates the previous and current frame
while you work, redrawn each pass. L/R skip frames while paused.

## 5. Layers (LAYR tab)

Top of the stack is drawn on top. Each row: name, visibility (VIS/HID),
lock (LOCK/OPEN — locked layers still draw but can't be edited),
opacity (OPA cycles 100/75/50/25%). Buttons: ADD (max 4), DEL, DUP
(copies content), UP/DN reorder, REN rename (on-screen keyboard),
CLR clear the current frame of that layer.

## 6. Importing pictures (FILE tab)

The browser lists folders and `.png`/`.bmp`/`.d2a` files, with a live
preview and size/dimensions for images.

- **IMP** imports the selected picture as an image asset (embedded in
  the project on save). Oversized pictures are scaled down to fit
  256×256; alpha is thresholded to opaque/transparent (the canvas is
  1-bit alpha) — soft semi-transparent edges become hard edges.
- **IMP+PL** imports and immediately places it as a sprite part on the
  current frame.
- **SEQMDE** toggles sequence mode: tap pictures to tick them, then
  **SEQ** turns each ticked picture (sorted A→Z by filename) into a
  new frame carrying it as a sprite; **SEQDRW** stamps each into a new
  drawn frame instead. Reorder afterwards with the timeline `MV<>`
  buttons (this is the manual ordering tool).
- Original files are never modified or deleted by importing.

## 7. Sprite sheets (FILE → SHEET)

Select a PNG, tap **SHEET**. Adjust COLS/ROWS (frame size
auto-follows), FW/FH, MARG (outer margin) and S(pacing) with the
steppers (hold to repeat). Tap cells in the preview to toggle them
on/off (accent = cursor, red X = excluded). **FRAMES** creates one
animation frame per selected cell; **ASSETS** only stores the cells
as images for manual placement in SPRT. There is no automatic grid
detection beyond the sensible starting guess (4×2 landscape / 2×4
portrait) — set the grid manually, it's exact.

## 8. Sprite studio (SPRT tab)

Build characters from separately imported parts (head, torso, limbs,
eyes, …):

1. Pick an image on the left, tap **ADD** to place a part on the
   current frame. DEL/DUP manage parts; part order = slot order
   (0, 1, 2, …) and is also the draw order.
2. Select a part, then edit X/Y, rotation, scale X/Y, opacity and
   anchor X/Y with the right-hand steppers. **STEP** toggles ×1/×10
   (rotation steps 1°/15°). Anchor = the pivot for rotation/scale.
3. To move a part, drag inside the **DRAG HERE** box (bottom-left)
   while watching the top screen; the part follows the stylus delta.
4. **PAR** cycles the parent slot (−1, 0, 1, …). With a parent, X/Y
   become offsets from the parent's anchor and inherit its rotation
   and scale — attach a hand to a forearm, etc.

## 9. Keyframes (KEYS tab)

1. In SPRT, select a part, switch to KEYS, tap **NEW** (creates a
   track driving that slot), then **ADDKEY** at the current frame.
2. Move to another frame, change the pose (either by editing the
   steppers here — they edit the key at the current frame — or by
   moving the part in SPRT and pressing ADDKEY again to overwrite).
3. Set **INTERP** on a key: how values travel *to the next key*
   (LIN/IN/OUT/INOUT). Playback interpolates smoothly; frames without
   a part instance still show the track between its first/last key.

## 10. Projects, saving and exporting (PROJ tab)

- **NEW** (confirm + keyboard name), **SAVE**, **SAVEAS**, **OPEN**
  (jump to FILE, pick a `.d2a`, LOAD), **RENAME**, **AUTOSAVE** writes
  `/DisneyStudio/autosave.d2a` (load it after an interruption — there
  is no crash prompt, by design).
- Projects save to `/DisneyStudio/projects/<name>.d2a` by default.
  The path and unsaved-changes flag are shown in the tab.
- **BMP / PNG** export every composited frame to
  `/DisneyStudio/exports/f001.bmp` … `fNNN.png` (160×120, transparent
  pixels flattened onto paper colour). **D2A** saves the project file.
  There is **no GIF exporter** in this version — it is not claimed.
- Settings: onion count/alpha, guides (grid + safe area on the top
  preview), loop, preview zoom/pan, and live memory-budget readouts.

## 11. Limits you should know

- Canvas 160×120, 1-bit alpha, max 64 frames / 4 layers / 48 images /
  16 tracks / 64 keys per track; bitmap+image memory budgets are
  enforced with on-screen messages instead of crashes.
- PNG decoding uses libpng (interlaced files supported) but pixels are
  sampled down to fit; BMP import is 24/32-bit uncompressed only.
- Testing status: builds are verified in GitHub Actions (compile +
  host-side format/header tests). The author has **not** run this on a
  physical DSi — please treat the first on-hardware session as the
  real-world smoke test (touch calibration, SD access via your
  loader) and report what you find.
