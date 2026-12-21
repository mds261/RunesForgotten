# Runes Forgotten: asset credits and licences

Every third-party asset is recorded here before use. No paid assets, accounts or generation credits have been used.

## Third-party (all CC0 1.0, no attribution required; credited anyway)

| Asset | Creator | Source URL | Licence | Downloaded to | Modifications | Packed export | Unreal path |
|---|---|---|---|---|---|---|---|
| Mossy Rock (2K) | Rob Tuytel | https://polyhaven.com/a/mossy_rock | CC0 | `D:\RunesForgetten\AssetLibrary\PolyHaven\mossy_rock` | Packed to BC / N(DX) / ORM by `Tools\Optimization\pack_textures.py` | `Textures\Optimized\Crypt\T_RF_MossyRock_*` | `/Game/RunesForgotten/Textures/T_RF_MossyRock_*`: floor slabs and masonry |
| Stone Tiles 02 (2K) | Charlotte Baglioni | https://polyhaven.com/a/stone_tiles_02 | CC0 | `…\PolyHaven\stone_tiles_02` | same | `T_RF_StoneTiles02_*` | grout and dirt bed |
| Rock Tile Floor (2K) | Charlotte Baglioni | https://polyhaven.com/a/rock_tile_floor | CC0 | `…\PolyHaven\rock_tile_floor` | packed, not yet assigned | `T_RF_RockTileFloor_*` | imported, unused (reserve) |
| Large Sandstone Blocks 01 (2K) | Rob Tuytel | https://polyhaven.com/a/large_sandstone_blocks_01 | CC0 | `…\PolyHaven\large_sandstone_blocks_01` | packed, not yet assigned | `T_RF_LargeSandstoneBlocks01_*` | imported, unused (reserve) |

The Poly Haven API's `info.json` and `files.json` are stored next to each download as proof of source and licence.

## Original (made for this project, no third-party content)

| Asset | Made by | Source | Export | Unreal path |
|---|---|---|---|---|
| Gothic crypt kit: 23 meshes (floors A–D, walls A/B/Niche/Broken/Low, gothic and round arches, corner, column and broken column, sarcophagus and open sarcophagus, brazier, stairs, portcullis, door, platform, rubble, drain) | Claude (procedural Blender script) | `D:\RunesForgetten\Tools\Blender\crypt_kit.py`, `ArtSource\Architecture\Crypt\ForgottenCrypt_Kit.blend` | `Exports\FBX\Crypt\SM_RF_*.fbx` | `/Game/RunesForgotten/Kit` |
| M_RF_Stone, M_RF_Flat and 6 instances | Claude | `Game\MyProject2\Tools\Unreal\import_crypt.py` | — | `/Game/RunesForgotten/Materials` |

## User-supplied

| Asset | Supplied by | Original file | Licence | Stored | Modifications | Export | Unreal path |
|---|---|---|---|---|---|---|---|
| Gauntlet_DarkFantasy_Dungeon.fbx (dungeon level: 1,197 meshes, 21 flat-colour materials, 25 lights, 53 markers; no textures). SHA-256 `8ff5761b…a25f` | Matthew, 2026-12-19 (creator and licence not stated; confirm before any public release) | `C:\Users\mds88\Downloads\Gauntlet_DarkFantasy_Dungeon.fbx` | **Unconfirmed** | `D:\RunesForgetten\AssetLibrary\UserSupplied\GauntletDungeon` | `Tools\Blender\gauntlet_prep.py`: collision hulls, spawn-marker meshes and portcullis bars removed; joined into 23 chunks of 16 m; walk mask baked | `Exports\FBX\Gauntlet\SM_GD_Chunk_*.fbx`, `Content\RunesForgotten\Gauntlet\GauntletWorld.txt` | `/Game/RunesForgotten/Gauntlet` (materials: `MI_GD_*` from M_RF_Flat) |

Characters, enemies, the nest, the HUD and the VFX in the slice are existing Goblin Den assets. Their provenance is in `Game\MyProject2\GoblinDen-Credits.md`.
