# Runes Forgotten — Visual Style Guide (v0.1, 2026-12-19)

Benchmark: `References/ConceptArt/gauntlet-concept.jpg`. It is an art-direction target only. All layouts, models and textures are original.

## 1. What the concept does that the baseline does not

| Aspect | Goblin Den baseline (`VisualQA/00_Baseline`) | Runes Forgotten target |
|---|---|---|
| Enclosure | Open floor fields, walls mostly off-screen | Room is a *box with a lid missing*: walls, arches and piers frame 3 sides of every shot |
| Value | Mid-grey/brown floor fills 70% of frame, high key | 60–70% of frame below 15% luminance; light exists in pools |
| Light | Even key light, little falloff | Cold teal ambient + 3–5 warm amber torch pools + one crimson accent |
| Floor | One tiling cobble texture, flat | Large irregular flagstones, broken edges, height offset, roots and moss in the gaps |
| Focal point | Character only | Character + corruption (nest) as the warm/red counterweight |
| Detail density | Uniform | Clustered at walls and bases of piers; combat lanes clean |

## 2. Palette (linear-ish targets, sRGB hex)

| Role | Hex | Use |
|---|---|---|
| Deep shadow | `#091416` | Fog inscatter far, crushed shadow floor, voids |
| Cold ambient | `#183334` | Sky light / ambient tint, rim on stone |
| Stone reflection | `#31504C` | Wet stone spec tint, damp floor sheen |
| Torch amber | `#D68B42` | Point lights 2400–2800 K equivalent |
| Flame highlight | `#FFD494` | Flame emissive core, ember sparks |
| Bioluminescence | `#35BDB5` | Mushroom caps only (emissive ≤ 4) |
| Corruption crimson | `#A51D2D` | Nest light, veins, blood trails |
| Antique gold | `#B99B67` | UI frames, rare engraved trim. Never on architecture |

Rule of thumb per frame: teal dominant (≈70%), amber secondary (≈25%), crimson accent (≤5%) placed on the objective.

## 3. Materials

- Stone albedo stays in 35–90 sRGB (dark). Nothing architectural above 120 sRGB.
- Roughness: dry stone 0.75–0.9, damp stone 0.45–0.6 in a vertex/height mask, puddles 0.08.
- Floor = 3 layers: flagstone base (ambientCG/Poly Haven CC0 scan), macro variation (world-space low-frequency noise ×0.7–1.0 albedo), grime/moss blend by height map and vertex colour. Tile size ≥ 2 m so repetition is hidden; per-slab rotation + hue jitter via instance random.
- Metal: blackened steel base `#1E1F20`, metallic 1, roughness 0.35–0.55, edge wear brighter `#6A6A66`.
- Organic: SSS-free fake (Iris Xe): crimson base `#5A0D14`, wet roughness 0.2, emissive vein mask pulse ≤ 6.
- Gameplay textures 1K–2K, source scans kept at full res in `Textures/Source`.

## 4. Lighting (Iris Xe budget)

- No Lumen, no Nanite, no RT. Forward-friendly: Movable sky light at low intensity tinted `#183334`, *no* directional sun in crypts.
- Torches: point lights, radius 700–900, intensity tuned for visible falloff; **max 4 overlapping** per pixel region; shadows on at most 2 hero torches per room.
- Contact shadow on the hero only (blob decal + capsule shadow cheap path already in FastProfile).
- Height fog: density 0.02–0.04, inscatter `#091416`, start 600 cm, so distant passages fall to black.
- Post: exposure fixed (no auto-exposure pumping), slight teal shadows / amber highlights split-tone, vignette 0.45, bloom 0.4 threshold 1.5 so only flames and nest bloom.

## 5. Architecture language

- Grid: existing game cell = 330 cm (`Step` in GoblinDen.cpp). Kit modules are 330 cm long (half pieces 165 cm), wall thickness 90 cm, wall height 560 cm with ribbed vault springers at 400 cm.
- Every wall run is broken by piers every 330 cm (one cell); arches between piers; niches or sarcophagi in bays.
- Foreground (camera-side) walls are separate actors tagged `RF_Fade` and stop at 160 cm (low parapet) or are omitted, so the player is never hidden.
- No floating decor, no gold on stone, no glowing geometry except flame, fungus and corruption.

## 6. Characters & creatures (from gameplay camera)

- Silhouette first: read at 120 px tall on a 720p frame.
- Ashen Knight: blackened plate, charcoal torn cape, greatsword ≈ 150 cm. Warm rim from torches, no glow.
- Crypt ghoul (primary enemy): pale `#B8B2A2` desaturated skin, hunched, long forearms; must contrast against dark floor (value gap ≥ 40 sRGB).
- Elites/guardians: darker, larger, armoured — never pale, so the crowd reads distinct from leaders.

## 7. Camera (art evaluation preset, see `Documentation/ArtDirection/Camera.md`)

Perspective, behind the champion (camera west, looking east; CryptYaw 60, a 30° diagonal), pitch 45°, FOV 40, distance 1600 uu. This is outside the brief's 900–1300 range on purpose: at FOV 35–45 the 180 cm champion only lands in the 16–22 % height band at ≈1500–1700 uu (see Camera.md).
