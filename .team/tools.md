# Local tools

Use paths relative to MyProject2 unless absolute. In PowerShell set

    $t="$HOME\Documents\Codex\tools\GoblinDen"
    $w="$HOME\Documents\Codex\2026-11-28\i-x20\work"
    $b="$w\blender-den"

- Claude Code, Codex and Cursor share AGENTS.md. Open the same local MyProject2 folder in each. Use team.cmd status even without MCP. The claim is cooperative, enforced by team.cmd only. After a crash verify the owner has stopped before recovering the ID from .team/active.lock and running finish with an interrupted-work note.
- C++ is in Source/MyProject2. Start with GoblinDen.cpp and .h for gameplay, DenHUD.cpp for UI, DenHazards.cpp and DenCollapse.cpp for hazards, DenStone.cpp and DenLayout.inl for environment. Unreal Python is enabled. Use C:\Program Files\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe and MyProject2.uproject.
- Use the Blender launcher for Blender 4.5.10, MCP localhost 9876, Poly Haven and Unreal Assets Exporter. One Blender session at a time. The shared MCP configuration uses safe mode. For repeatable jobs use "$b\blender-4.5.10-windows-x64\blender.exe" --background with a reviewed script. Original .blend files, scripts, models and import_*.py are under $b. Check hardcoded paths before running, especially staging outputs. Store new project scripts in Tools and source art in ArtSource. Keep the existing originals.
- Blender Python includes NumPy. For Pillow add "$b\trailer\lib" to sys.path. Three.js and motion processing live at "$w\arcade\dist\vendor\three.min.js" and "$w\unreal-port\den_mocap.cjs". Geometry tools are "$w\graphics-pass\meshopt-nmake5\gltfpack.exe" and "$w\graphics-pass\jolt-nmake4\jolt\Jolt.lib". Jolt is experimental.
- Load one relevant SKILL.md as needed. Blender skills are in "$HOME\.codex\skills\<name>". Game skills are in "$w\graphics-pass\skill-zips\expanded\gamedev\awesome-gamedev-agent-skills-main\skills\unreal\<name>". Scenario guides are in "$w\graphics-pass\scenario-skills\skills-main\skills" under dcc/blender and game-engines/unreal. Search .team/skills.tsv for full paths. Treat examples as references and check against UE 5.5.4.
- $t\repos has sparse reference checkouts. Use ActionRoguelike/Source for interaction and AI, GASDocumentation for abilities, ALS-Refactored 4.15 for locomotion, CommonValidators for validation and ue5-style-guide for naming. Check licenses before copying. No sample Content required. EngineWire development files are under Unreal_mcp, separate from project dependencies.
- In PowerShell use `& "$t\runtime\node_modules\.bin\ccusage.cmd" daily --offline` for local Claude usage estimates. rtk gain gives RTK statistics. Keep full diagnostic output in Saved/Logs. Query only relevant errors. Never store secrets or raw conversations in the log.

## Shared read-only MCP

Use goblin_status for recent handoffs, goblin_guides for skill paths and goblin_assets for counts or a short query. The Studio launchers connect the correct project. No EngineWire runtime is loaded. UE 5.5 compilation hit C2280 in McpEGraph.h with the standalone toolchain. The native Unreal Python registry script is the tested alternative. With the project still claimed after asset changes, close the editor normally and refresh the snapshot from the root with PowerShell.

    $t="$HOME\Documents\Codex\tools\GoblinDen"
    & "C:\Program Files\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\MyProject2.uproject" -run=pythonscript "-script=$t\registry.py" -unattended -nop4 -nosplash -nullrhi -nosound -stdout *> "$t\registry-run.log"

Check the exit code and Saved/GoblinAssets.json timestamp. The index is on disk, not live editor state. If MCP is unavailable, use team.cmd status and .team/skills.tsv directly.

Build the editor module with .\BuildDen.cmd from the project root with the editor closed. This selects the private UE 5.5 AutoSDK. Tools\Build\RestoreSDK.ps1 reconstructs it from matching local MSVC components.

## Blender and Unreal asset workflow

1. Search `goblin_assets`, `ArtSource` and `Documentation/AssetManifest` for reusable work. Preserve the existing source and check the latest handoff before duplicating a model or import.
2. Search the [free 3D asset catalog](../Documentation/Free3DAssets.md) by name or category. Read only the relevant entries. For example, run `rg -i 'Poly Haven|ambientCG' Documentation/Free3DAssets.md` from the project root.
   - For surfaces, lighting and scans, look up Poly Haven, ambientCG or Smithsonian.
   - For characters, rigging and animation, look up Quaternius, KayKit, Gobkit or Mixamo.
   - For props, dungeon kits and Blender assets, look up Fab, Sketchfab, Kenney, Poly Pizza, Polyfork or the Blender section.
3. Treat catalog license notes, APIs and availability as leads. Verify the exact item and current terms for modification, commercial game use and source redistribution before importing or committing third-party files. Record the source URL, creator, license, modifications and destination in `Documentation/AssetManifest`. Update `GoblinDen-Credits.md` with attribution and retain required notices. See the installed integrations below for this PC.
4. Match the realm's art direction and the existing Blender export pipeline. Check scale, pivots, materials, geometry cost and any rig or animation compatibility. Test changed assets at gameplay distance in Unreal. Confirm the asset index refreshed after import and include reusable paths and QA results in the handoff.

## Installed asset integrations on this PC

- In Codex, Claude Code and Cursor (Grok Build), use Gobkit `search_models` for rigged GLBs and Polyfork `search_assets` with `free=true` for props. Start with a short public query and a limit of 2 to 5. These are remote services. Keep project files, secrets and private names local. Use search and inspection for discovery. Do not purchase or submit content without explicit permission.
- Shared MCP servers are `goblin-den`, `blender`, `context-mode`, `gobkit` and `polyfork`. Check `codex mcp list`, `claude mcp list` or Grok Build Customize > Manage > MCPs for MyProject2. Cursor uses the local ignored `.cursor/mcp.json`. Context Mode in Cursor uses plain MCP with explicit tool calls. Use `ctx_execute` to summarize long logs. A new session may be needed after registration. A connected Blender server also needs a running add-on. Check `get_addon_status` before editing.
- For live Blender use the shared Goblin Den Blender launcher. Blender MCP can search Poly Haven (`search_assets`, source `polyhaven`). Poly Haven Assets 1.2.4, Blendkit 3.21.12, Blender MCP and the Unreal exporter are enabled in Blender 4.5.10. Blendkit uses a separate add-on, not the Poly Haven search tool.
- For a short Blendkit model search with Blender closed, use the following PowerShell command from the project root after setting $b above. Run only as a dedicated process. The helper exits that process, returns up to five free matches from the first page and imports nothing. Check the asset page and license before use.

    & "$b\blender-4.5.10-windows-x64\blender.exe" --python-exit-code 1 --python "$PWD\Tools\Blender\search_blendkit.py" -- "wooden barrel" | Select-String 'BLENDKIT_RESULTS|BLENDKIT_ERROR'
