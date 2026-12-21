# Runes Forgotten: launching the Forgotten Crypt slice

Project: `D:\RunesForgetten\Game\MyProject2` (an independent copy; the original Goblin Den project is untouched).

## Play
- Double-click `D:\RunesForgetten\Tools\Launch\Runes - Forgotten Crypt.cmd`. It runs 1280×720 windowed with `-ForgottenCrypt`.
- The slice uses its own save slot (`RunesForgottenCryptDev`) and never reads or writes the campaign save.
- Without `-ForgottenCrypt` the game is the unchanged Goblin Den campaign.

Flow:
1. Descend the stair into the narrow corridor, then enter the burial chamber.
2. Pass through either round archway into the central hall.
3. Destroy the nest in the hall's north-west corner. The shrine portcullis rises.
4. Optional: take the side passage north to the collapsed hall. Interact (E / LB) at the teal-lit cracked wall to open the hidden treasure chamber and its reliquary.
5. In the shrine, light the oath fire and leave through the north exit arch. The slice restarts.

## Build
`D:\RunesForgetten\Game\MyProject2\BuildDen.cmd` (editor target). Close any running game window first, or the link fails with LNK1104.

## Asset pipeline (rerun only what changed)
1. Kit meshes:
   `blender --background --python-exit-code 1 --python D:\RunesForgetten\Tools\Blender\crypt_kit.py -- D:\RunesForgetten\Exports\FBX\Crypt D:\RunesForgetten\ArtSource\Architecture\Crypt D:\RunesForgetten\Textures\Optimized\Crypt`
2. Textures: `python D:\RunesForgetten\Tools\Optimization\pack_textures.py`
3. Unreal import: `UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<project>\Tools\Unreal\import_crypt.py`
   - Add `-MaterialsOnly` to retune material instances only.
   - Add `-VerifyOnly` to check the meshes without re-importing.

## QA
- `D:\RunesForgetten\Tools\Unreal\crypt_capture.ps1 -Name x [-Extra "-CryptX=19 -CryptY=29"]` captures frames to `Documentation\VisualQA\03_Unreal`.
- `D:\RunesForgetten\Tools\Unreal\crypt_perf.ps1` runs the horde benchmark A/B at 12/36/60 enemies and writes to `Documentation\Performance`.
- `-ForgottenCrypt -CryptQA` runs the automated objective-chain playthrough and writes `Saved\CryptQA.txt`.
- Slice-only switches: `-CryptGod`, `-CryptZoom=N`, `-CryptX=N -CryptY=N` (see `ArtDirection\Camera.md`).

## The Gauntlet (user FBX world)
- Desktop shortcut **Runes Forgotten - Hall of Three Fires** (D: copy, normal start). Choose a champion, then walk to the small portal at the hall's right-front and press R / A.
- The return portal stands just behind the arrival point. Exploration only, with no enemies yet.
- Pipeline: `Tools\Blender\gauntlet_prep.py` (chunks and walk mask), then `Tools\Unreal\import_gauntlet.py`. Code: `Source\MyProject2\RunesGauntlet.cpp`. Test: `-GauntletQA` writes `Saved\GauntletQA.txt` and screenshots.
