# Ultimate Nature Life (Nintendo DS / DSi, BlocksDS)

## Build on GitHub
1. Upload everything in this folder to a new GitHub repo (keep `nitrofs/`, `audio/`, `source/`, `Makefile`).
2. The workflow file is `build.yml` (visible at the root). Because `.github` is a hidden folder on some systems,
   create it on the GitHub website: **Add file -> Create new file**, type the name `.github/workflows/build.yml`,
   paste the contents of `build.yml`, commit.
3. Open the **Actions** tab -> "Build NDS" -> download artifact `UltimateNatureLife-nds` (the .nds ROM).

## Play
Save: `fat:/natlife.sav` (SD/flashcart), autosaved every game day. D-pad+A/B or tap rows; Y = skip a day.
Ecosystem -> "Build / design (stylus)": tools Brsh/Terr/Water paint the tank, Plnt/Rock/Wood/Deco/Anml/Lght place items
(tap again on the tool to change variant), drag to move, Rot / Zm+ / Zm- on the selected item, Undo/Redo, Del, Exit (or B).

## Artwork
`tools/make_assets.py` renders the shaded (non-pixel) scenes, sprites, sound effects and the ambient MOD into
`nitrofs/` and `audio/`. To use real photos: make 256x192 images and convert to
`scene_<type>_<stage>.bin` (RGB555 | 0x8000, little-endian, 98304 bytes), types 0-9, stages 0-2.
