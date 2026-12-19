# Three Fires expeditions

Enter the left portal from the Hall to start Forgotten Abbey. Each realm has five deterministic expeditions. The first four end in a three-wave vault defense and the fifth ends with the realm guardian. Defeat it, pick up its artifact and take the eastern exit. Cleared realms can be revisited. The standard campaign now uses these maps. The menu diorama, reel and legacy art captures retain the compact maps.

## Controls and rewards

- Tab / View opens the atlas. Large gold squares mark keys. Red marks nests. A gate turns teal when unlocked. Use the mouse wheel to change zoom.
- R / A opens chests, inspects fractured walls, uses paired waystones, lights the oath fire and trades 25 gold for a tonic at the statue in the middle hall. E / left shoulder drinks a tonic.
- Collect both keys and break 7 to 11 of 14 nests depending on floor. Extra nests are optional. Watch for red crystals on cursed hoards. Food restores 45 health. Kills give one gold.
- Clearing a vault and walking through its exit checkpoints the next floor. Death retries the current floor. Gold, keys, consumables and room state reset on floor entry. Relics and the saved floor per realm survive a continue. Existing saves without floor data default to floor one.

## Implementation and regression

DenExpedition.cpp builds 80 x 60 layouts from room modules, route masks and fixed seeds. DenStone.cpp renders them. DenHazards.cpp spawns packs. GoblinDen.cpp handles movement, combat, gates, checkpoint saves and camera. DenHUD.cpp draws both maps. No new asset imports.

Build with BuildDen.cmd. Launch the development game with -game -ExpeditionQA -RenderOffscreen -ResX=1280 -ResY=720 -nosound -unattended -log=ExpeditionQA.log. The test bypasses save writes. Check Saved/Logs/ExpeditionQA.log for EXPEDITION QA completed with 0 errors and inspect Saved/Abbey.png, ExpeditionAtlas.png and VaultRush.png. The test checks all 15 route plans in memory and stages Rootvein gameplay. It forces damage, positions and wave timing. It does not measure normal play balance or frame rate.

Next tests should cover a full campaign run with each class, real save/resume on a disposable profile and frame time on Iris Xe. Focus on frame spikes while spawning groups and long sessions with many dead actors. The floor variants share kits and encounter rules. Distinct level-specific set pieces, new enemy families and additional side quests remain future work.

## Camera and frame pacing

The follow target uses travel velocity independently of aim. F8 toggles reduced motion, disabling lead, impact shake, boss framing and crowd zoom. Wheel zoom still works. Ordinary attacks no longer pause the game on hit. Nest packs spawn at most one rig per frame across all nests.

Standalone play on Iris graphics uses a session-only performance preset with 77% scene resolution, FXAA, cheaper shadows and no volumetric fog, motion blur, screen-space reflections or ambient occlusion. Use -DenNative to bypass the preset or -DenFast to opt in on another GPU. The preset does not apply to the editor viewport.

For a repeatable development test use -game -MotionQA -RenderOffscreen -ResX=1280 -ResY=720 -nosound -unattended -log=MotionQA.log. Compare with -DenNative on the same map. Look for DEN MOTION and DEN Iris in the log. The script reverses aim at fixed simulation rates and runs a 120-frame moving melee sample after warmup. The sample includes one screenshot and uses a fixed simulation delta for repeatability. Reported FPS measures wall time, not an interactive playthrough.

## Combat feedback and accessibility

Floating combat text marks damage, healing and gold; F9 toggles it. Kills build a six-second chain that multiplies a run score, shown with the slain tally above the ability bar, and the death and victory panels report slain, best chain, time and score (the best score is kept in the save). Hits show a direction chevron toward the source, health below a third pulses a red edge vignette, and F10 reduces all screen flashes. The controller rumbles on heavy blows, parries, kills and the guardian's fall. The music stays on the authored .31 bed, lifts slightly as alerted enemies close in, and ducks behind menus. Repeated hits vary pitch slightly, and the atlas marks alerted enemies with small red squares. Alt-tabbing out of a live run pauses it; camera shake remains on F8.

A pulsing gold chevron on the frame edge points at the current objective: keys first, then nests, then the vault, the guardian or the exit. The death panel names what landed the final blow. The chain window drains as a thin bar under the chain counter, melee champions see their three-step combo lit beneath the Fury bar (the third step is the finisher), and the guardian bar shows a percentage. Quitting to the title from a live run keeps a new best score.

## Floor identity and cover
DenRealms.cpp gives each of the 15 floors a mood (wall and ground tint, lamp colour, key light, fog), a prop theme and a boss-arena ring. `StampSolids()` turns lattice cells in rooms into cover (cell value 8: floor with a prop, not walkable) without touching objectives or narrowing any route. Last floors add a signature piece. See Documentation/AssetManifest/Realm.md.

## Forgotten Abbey (handmade floor 1-1)
`PlanAbbey()` in DenAbbey.cpp replaces the room grid on Rootvein floor 1 with eight hand-placed places: Ruined Entrance, Monastery Courtyard, Abandoned Barracks, Goblin Encampment, Flooded Catacombs, the Great Chasm (ledges, an island and four plank bridges over open drop), Forgotten Treasury with its sealed vault, and the Corrupted Cathedral (boss and exit). `FDenLayout::Zones` tags every cell so DenStone builds water, bridges and chasm void, and DressRealm furnishes walls per place. `FDenLayout::Props` holds hand-placed props; solid ones become cover cells.

Each run rolls `RunSeed` in LoadStage. On the Abbey it picks one of three reliquary walls, one of three waystone pairs and one mimic among the four ordinary chests. Generated floors swap the reliquary and vault corners, move their waystones and hide a mimic in one run of three. New finds: Hoard (24-40 gold, removed when taken), Mimic (45 gold and an ambush; its glow is a shade redder), Gilded (90 gold, two tonics, full health and Fury). Every chest opening now kicks the camera and throws a larger burst.

ExpeditionQA checks eight Abbey seeds and three seeds of every other floor, and logs an ASCII map of the Abbey (`ABBEY|` lines). `-FloorQA=0` captures one shot per place plus courtyard and chasm overviews. See Documentation/AssetManifest/Abbey.md.
