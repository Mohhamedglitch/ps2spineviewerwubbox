# PS2 Spine Viewer (Spine 3.8 JSON)

Neither a PS2 nor PCSX2 has a file viewer, so this is a homebrew program (`.elf`) packed into an ISO with your skeleton.

## Build
1. Install ps2dev (easiest: `docker run -it -v $PWD:/src -w /src ps2dev/ps2dev`). Inside it install the tools: `apk add python3 py3-pillow cdrkit` (Debian-based image: `apt install python3 python3-pil genisoimage`). On Windows/macOS you can instead run step 2 of pack.py on the host: `python tools/pack.py ...`, then only `make` + ISO inside Docker.
2. `./build.sh Wubbox.json atlas.atlas atlas.png`  ->  `spineviewer.iso`

`tools/pack.py` converts the JSON to `SKEL.SPB` and the PNG to an 8-bit paletted `ATLAS.TEX` (the PS2 has 4 MB VRAM, so a 1024x1024 RGBA atlas cannot fit).
The PS2 never parses JSON; this keeps the loader small and fast.

## Run
- PCSX2: Boot ISO, or Boot ELF with the `data/` folder next to it (host: paths are tried).
- Real PS2: burn the ISO, or use OPL from USB/SMB. 

## Controls
Cross pause · L1/R1 prev/next animation · D-pad up/down zoom · D-pad left/right speed · Left stick pan · Square show bones · Triangle reset

## Supported
Region attachments, bones (all transform modes), 1- and 2-bone IK (compress/stretch), rotate/translate/scale/shear timelines (linear/stepped/bezier), attachment swapping, slot color. Not supported: meshes, deform, draw order, events, additive blend (drawn as normal), skins other than default.
`tools/hosttest.c` runs the same runtime on a PC for debugging.
