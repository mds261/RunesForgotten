# Forgotten Crypt materials and lighting (v0.1)

## Materials (`/Game/RunesForgotten/Materials`, built by `Game/MyProject2/Tools/Unreal/import_crypt.py`)

**M_RF_Stone** is the master for all masonry.
- Packed textures: BC, N, and ORM (R = AO, G = roughness, B = height).
- Per-stone UV offset and rotation are baked into the kit's UVs by `crypt_kit.py`, so no two slabs repeat.
- World-space macro variation: albedo resampled about 15 m wide, desaturated (`MacroScale`, `MacroGain`, `MacroStrength`).
- Vertex colour masks painted by the kit generator:
  - R grime: multiplies by `GrimeColor`; strongest at stone bases and bevels.
  - G moss: `saturate(G·MossSpread − (1 − height))`, so moss fills crevices first.
  - B damp: darkens (`DampDarken`) and lowers roughness toward `DampRough`.

**M_RF_Flat** is for iron, timber and flame: Color, Metallic, Roughness, Emissive × Glow, plus vertex grime.

| Instance | Parent | Texture set | Key values (current) |
|---|---|---|---|
| MI_RF_FloorSlab | Stone | MossyRock | Desat .9, Tint (.5,.5,.47), MossSpread 1.05, DampRough .5 |
| MI_RF_Masonry | Stone | MossyRock | Desat .85, Tint (.48,.47,.43), MossSpread 1.2 |
| MI_RF_Grout | Stone | StoneTiles02 | Tint (.12,.12,.1), MossSpread 1.6 |
| MI_RF_BlackIron | Flat | — | Metallic 1, Rough .45 |
| MI_RF_RottenTimber | Flat | — | Rough .85 |
| MI_RF_Flame | Flat | — | Emissive (1,.55,.18) × Glow **0.22** |

To retune quickly, edit the values in `import_crypt.py`, then run it with `-MaterialsOnly`. That run updates the instances only, in about 1 minute.

**Exposure note:** the game uses fixed exposure (AutoExposure min = max = 0, in `BeginPlay`). In this dark scene that means a large gain, so emissive above about 0.3 clips to white.

## Lighting (`LightCrypt()` in `RunesCrypt.cpp`; FastProfile-safe, no Lumen, Nanite, RT or volumetric fog)

| Element | Value | Palette role |
|---|---|---|
| Cold fill (directional, no shadow) | 2.3, (.38,.43,.46), pitch −62 from the camera side | #183334 / #31504C shadows |
| Cold rim (directional, no shadow) | 0.8, (.24,.46,.5), from the back | #35BDB5 edge light |
| Braziers (13 point lights) | 5200 / radius 980, (1,.5,.19); 3 cast shadows (corridor, hall, shrine) | #D68B42 / #FFD494 |
| Oath fire | 1500 / 560, (.21,.74,.71) | #35BDB5 bioluminescence |
| Cracked-wall draught | 420 / 260, teal: the only hint of the treasure room | — |
| Height fog | density .035, falloff .2, inscatter #091416, start 950 | #091416 |
| Grade | shadow gain (.93,1,1.04), highlight gain (1.07,1,.9), saturation .9, contrast 1.08 | teal shadows, warm highlights |

Maximum of 3 shadowed point lights. Their 980-unit radii overlap at most about 3 deep in the hall.
