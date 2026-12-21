# Forgotten Crypt v0.1: known issues

## Visual
1. **Floor value patchwork.** Per-stone UV offsets sample very different parts of the Mossy Rock scan, so neighbouring slabs differ too much in value. In large rooms it reads slightly as a checkerboard. Fix in `M_RF_Stone`: compress per-stone albedo range (lerp toward the macro mean), or switch slabs to a less contrasted scan (Rock Tile Floor is already imported).
2. **Rooms are large for this camera.** In the 9×11-cell hall the back walls fall out of frame during combat and the shot becomes floor only. Consider a 7×8 hall, or more columns and rubble islands, to frame the action.
3. **Wet slabs read as tiles.** Damp slabs (vertex B) catch the rim light and stand out. DampRough was raised to .5; masks may need to be broader and softer.
4. **Storytelling props not built yet** (Phase 4): bones, chains, urns, roots, cobwebs, banners, blood trails.
5. **Existing Goblin Den assets:** the Ashen Knight, enemies, nest and HUD are unchanged and don't yet match the art direction (Phase 5).
6. **The camera is about 25 % champion height** at 1600 uu, against a brief target of 16–22 % (see `ArtDirection\Camera.md`).

## Technical
7. **Cursor's in-progress work.** The copy was taken while Cursor held the original project's claim, so `GoblinDen.cpp/.h` include Cursor's work as of 2026-12-19 18:06Z. Re-sync from the original once Cursor finishes (diff first; never write to the original).
8. **Kit axis convention.** Imported kit pieces face +Y with their length along X. `RunesCrypt.cpp` compensates with `KitYaw = -90`. Fixing it in the FBX export (`axis_forward`) would let the compensation be removed, but both must change together.
9. **Foreground fading is not implemented.** Camera-side walls are low parapets tagged `RF_Fade`. Fading would only matter if full-height walls are ever placed there.
10. **Wall corner piers** are approximate at T-junctions and next to the archways.
11. **Mesh distance fields and Lumen cards** are generated for the kit on first load (default import settings). That's harmless for runtime on Iris, which runs without Lumen, but it slows the first launch. Consider disabling distance fields on the kit.
