# Art-evaluation camera (temporary)

Used only by the Forgotten Crypt slice (`-ForgottenCrypt`). The production combat camera in `UpdateCamera` is unchanged for every other launch. The preset sits behind a ternary in `UpdateCamera` and in `AGoblinDenMode::CryptCameraOffset()` (`Source/MyProject2/RunesCrypt.cpp`).

| Value | Brief | Implemented | Where |
|---|---|---|---|
| Projection | perspective | perspective | — |
| Pitch | 45–55° | 45° | `CryptCameraOffset()` |
| Yaw | diagonal 30–45° | behind the champion: camera west of the hero looking east down the crypt, 30° toward the south (`CryptYaw = 60`) | `GoblinDen.h` |
| FOV | 35–45° | 40° | `UpdateCamera` |
| Distance | 900–1300 uu | **1600 uu** (× `CameraScale`, × `-CryptZoom=N`) | `CryptCameraOffset()` |
| Champion height | 16–22 % of screen | ≈25 % at 1600 (measured on 1280×720 captures) | — |

## The distance conflict

The brief's distance and height targets can't both be met. For a 180 cm champion at FOV 40, screen height ≈ 180 / (2·d·tan 20°):

- d = 1300 gives ≈ 19 % on paper. In practice the helmet, cape and pauldrons make the Ashen Knight read ≈ 30 % tall.
- d = 1600 measures ≈ 25 %.
- d ≈ 2000 (`-CryptZoom=1.25`) gives ≈ 20 %.

1600 is the compromise: it keeps the floor and armour readable at the target size. Matthew should judge 1600 vs 2000 from the captures. Changing it is one number.

## Controls

Movement keys and the gamepad sticks are rotated by `CryptYaw` (`ReadControls`), so "up" still means "away from the camera". Mouse aim deprojects into the world and needs no change.

## QA switches (slice only)

- `-CryptZoom=N` scales the distance. Use 2.6 for a layout overview.
- `-CryptX=N -CryptY=N` sets the start cell.
- `-CryptGod` makes the hero ignore damage, for screenshot runs.

## Revision log
- v0.1 (pitch 47, camera east of the hero): the hero walked toward the camera, so the view mostly showed his front.
- v0.2 (Matthew's feedback): camera moved behind the champion. Camera-side walls are now picked from the camera direction (`CamSide` in `MakeCrypt`), so the parapets follow any yaw change.
