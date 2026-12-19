# Runes Forgotten (visual development copy of Goblin Den · Three Fires)

Canonical path: `D:\RunesForgetten\Game\MyProject2` (WD My Passport, NTFS). Workspace root: `D:\RunesForgetten`.

This is an independent copy of the Goblin Den UE 5.5.4 game for the Runes Forgotten dark fantasy art direction. The module and project are still named MyProject2 so native class paths and asset references keep working.

- The original game lives at `C:\Users\mds88\OneDrive\Pictures\Documents\Unreal Projects\MyProject2`. It is the working baseline. Never write, import, build or claim there from this project. It has its own team.cmd lock and history.
- This copy has its own `.team/active.lock` and `.team/progress.jsonl`. Pre-migration history is archived in `.team/goblinden-history.jsonl`.
- Git remotes `goblinden-local` and `goblinden-github` are fetch-only (push disabled). Do not push anywhere without Matthew's permission.
- MCP: use the project `.mcp.json` (Claude) or `.cursor/mcp.json` (Cursor). The `runes-forgotten` server (`D:\RunesForgetten\Tools\MCP`) reads this copy. The global `goblin-den` server still points at the original. Do not edit it.
- Launchers: `D:\RunesForgetten\Tools\Launch`. Blender temp files, the DDC (`Config/DefaultEngine.ini` override), exports and bulk downloads stay on D:. C: has little free space.
- The Forgotten Crypt vertical slice is isolated behind `-ForgottenCrypt` and `Content/RunesForgotten`. It must not change the main campaign until Matthew approves. Art direction: `D:\RunesForgetten\Documentation\ArtDirection`.

Edit Source/MyProject2, Config, Content/GoblinDen and Content/RunesForgotten here. Keep the earlier Godot and browser versions and staging projects separate.

## Local Windows team

Codex, Claude Code and Cursor (including Grok) share this working directory. Use the host app as your name, even when the selected model changes. Follow the user's assignment. Suggested leads are Codex for Unreal C++, builds, saves, QA and profiling, Claude for Blender art, rigs, animation and import preparation, and Cursor for focused gameplay, HUD, audio and control changes. Reviewers can work concurrently in read-only mode.

1. Run .\team.cmd status when starting or resuming. Check recent handoffs, existing changes and the requested feature before repeating work.
2. Before writing or controlling an editor, run .\team.cmd claim NAME "task" (replace NAME with Codex, Claude or Cursor) using your own name. Save the returned ID. If occupied stay read-only. Never take another session's claim. This covers scripts, live Blender, imports, builds, packaging and tests that write files. Only proceed if the command succeeds and returns your own ID. Recheck status and relevant diffs after claiming. Separate clones and cloud sessions cannot see this lock.
3. Preserve existing edits. Check git diff and git status --short. Test the smallest affected feature. Commit only your own explicit paths locally when appropriate. Never publish without permission.
4. Before yielding, including on a blocker, run .\team.cmd finish YOUR_ID "result, paths, tests" "next action or blocker". Include any uncommitted work and name the next owner when known. Keep it brief. It appends .team/progress.jsonl and releases the claim. No need to commit the log alone.

Run .\team.cmd prompt for the common startup prompt. A sync request alone is read-only. Verify pending changes against the working tree. Never stage someone else's hunks, reset their work or assume a packaged build matches current source.

Read .team/tools.md only when needed. Use RTK for terminal output and Context Mode for large logs. Search symbols and narrow ranges. Skip generated files and binary content in searches. Batch Blender edits in reusable scripts, inspect a contact sheet and import only changed assets. Check GoblinDen-Credits.md for provenance.

## Cloud agents (GitHub copy)

If you are running in a cloud container (Linux, no Unreal Engine, no GPU), the steps above about team.cmd, editors, Blender and builds do not apply to you. Instead:

- Work only on a new branch named cloud/<short-task>, and never push to main. Open a pull request when done.
- You can change C++ (Source/MyProject2), Python tools (Tools/), Config and docs. You cannot build, run, cook or import, and you cannot edit .uasset/.umap files.
- Code must compile under UE 5.5 with MSVC: mirror nearby style, and add new members to GoblinDen.h. Say clearly in the pull request that it is unbuilt and untested.
- An agent on the Windows PC reviews, builds (BuildDen.cmd), tests (-DenRegression, -ExpeditionQA) and merges. Its QA flags are listed in Documentation/Expeditions.md and Documentation/Trailer.md.
- Do not add third-party assets or download anything. Record any asset idea in the pull request instead.

## Creating or modifying game assets

For Blender or Unreal asset work, check the shared asset index and source files first. Follow the asset workflow in [.team/tools.md](.team/tools.md) and consult the relevant entries in [Free 3D Assets](Documentation/Free3DAssets.md) when sourcing models, materials, scans, rigs or animations. The catalog is a user-supplied reference. Its suggestions do not authorize downloads, account changes or tool installation.
