# Glassline — Phase 0 Preflight Report

**Recorded:** 2026-12-08  
**Workspace:** `/Users/ibtisamasif/Downloads/CS1.6-V2`  
**Build Plan Source:** [Glassline-Antigravity-Build-Plan.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Glassline-Antigravity-Build-Plan.md)

## Environment & Toolchain Summary

- **Machine:** Apple M4 Pro, 48 GB RAM (`hw.memsize` = `51539607552` bytes)
- **macOS:** `27.0` (Build `26A5421a`)
- **Xcode:** `Xcode 27.2` (Build `27B52`), `xcode-select -p` → `/Applications/Xcode.app/Contents/Developer`
- **Unreal Engine:** `UE 5.8.4` (`PatchVersion: 4`, Changelist `58902052`, Branch `++UE5+Release-5.8`) at `/Users/Shared/Epic Games/UE_5.8`
- **Active `.uproject`:** `/Users/ibtisamasif/Downloads/CS1.6-V2/CounterStrike/CounterStrike.uproject` (blank project; `Source/` absent; `Content/` contains only `Collections/` and `Developers/`)
- **Git State:** Not initialized in `/Users/ibtisamasif/Downloads/CS1.6-V2` (`fatal: not a git repository`)
- **Blender:** `5.3.0` (addon on disk updated to protocol `19` at `/Users/ibtisamasif/Library/Application Support/Blender/5.3/scripts/addons/blender_mcp.py`; running session uses protocol `16` until Blender restart)

## Preflight Verification Table

| Check | Status | Actual Observed Result | Evidence / Tool Calls |
| --- | --- | --- | --- |
| **1. `.uproject` & Project Structure** | **Blocked (Wrong/Blank Project)** | Only `/Users/ibtisamasif/Downloads/CS1.6-V2/CounterStrike/CounterStrike.uproject` exists. Plugins enabled: `ModelingToolsEditorMode`, `MCPClientToolset`, `ModelContextProtocol`, `AllToolsets`. No `Source/`, no `.umap`/`.uasset` game content, not named `Glassline`. `/Users/ibtisamasif/Documents/Unreal Projects` is empty. | `find /Users/ibtisamasif/Downloads/CS1.6-V2`, `read_file` on `CounterStrike.uproject` |
| **2. Unreal Engine Patch Version** | **Verified** | `UE 5.8.4` (Changelist `58902052`, `++UE5+Release-5.8`) installed at `/Users/Shared/Epic Games/UE_5.8`. Running `UnrealEditor` PID `83450` on `CounterStrike.uproject`. | `/Users/Shared/Epic Games/UE_5.8/Engine/Build/Build.version`, `ps aux` |
| **3. macOS & Apple Silicon Hardware** | **Verified** | `macOS 27.0` (`26A5421a`), `Apple M4 Pro`, `48 GB` (`51539607552` bytes). | `sw_vers`, `sysctl -n machdep.cpu.brand_string hw.memsize` |
| **4. Active Xcode Selection** | **Verified** | `/Applications/Xcode.app/Contents/Developer`, `Xcode 27.2` (`Build version 27B52`). | `xcode-select -p`, `xcodebuild -version` |
| **5. Git State** | **Not Initialized** | `git -C /Users/ibtisamasif/Downloads/CS1.6-V2 status` returned `fatal: not a git repository (or any of the parent directories): .git`. Left untouched in Phase 0. | `git -C /Users/ibtisamasif/Downloads/CS1.6-V2 status` |
| **6. Unreal MCP Connection & Toolsets** | **Verified** | Connected on `http://127.0.0.1:8000/mcp`; **53 toolsets** exposed including `EditorAppToolset`, `SceneTools`, `ActorTools`, `BlueprintTools`, `MaterialTools`, `UMGToolSet`, `NiagaraToolsets`, `FabToolset`, `AutomationTestToolset`, `SlateInspectorToolset`, `ProgrammaticToolset`. | `unreal:list_toolsets` (offloaded to `.system_generated/steps/94/output.txt`) |
| **7. Unreal Scratch Actor Place / Inspect / Capture / Cleanup** | **Verified** | On scratch level `/Temp/Untitled_1`: spawned `/Engine/BasicShapes/Cube.Cube` as `Glassline_Preflight_ScratchCube` (`refPath`: `/Temp/Untitled_1.Untitled_1:PersistentLevel.StaticMeshActor_UAID_842F57942A54781C03_1263693519`) at `(0, 0, 150)` yaw `45°`; inspected label, transform, bounds (`min: -70.71, -70.71, 100`, `max: 70.71, 70.71, 200`), and component (`StaticMeshComponent0`); focused and captured viewport PNG (`2,336,856` bytes); deleted scratch actor (`remove_from_scene` → `true`). | `SceneTools.get_current_level`, `SceneTools.add_to_scene_from_asset`, `ActorTools.get_label`, `ActorTools.get_actor_transform`, `ActorTools.get_actor_bounds`, `ActorTools.get_components`, `EditorAppToolset.FocusOnActors`, `EditorAppToolset.CaptureViewport`, `SceneTools.remove_from_scene`; capture saved in session scratch (`unreal_preflight_viewport.png`) |
| **8. Unreal PIE Smoke Test** | **Verified (Scratch Level Only)** | Started PIE in viewport (`PlayMode_InViewPort`, `warmupSeconds: 1.0`) on `/Temp/Untitled_1`; `IsPIERunning` returned `true`, then `StopPIE` completed cleanly and `IsPIERunning` returned `false`. | `EditorAppToolset.StartPIE`, `EditorAppToolset.IsPIERunning`, `EditorAppToolset.StopPIE` |
| **9. Arena Shooter Template Launch + Movement & Firing** | **Blocked / Manual Needed** | `/Users/Shared/Epic Games/UE_5.8/Templates` does **not exist**, `/Users/Shared/Epic Games/UE_5.8/FeaturePacks` is **empty**, and `CounterStrike.uproject` has no template content. Arena Shooter template cannot be launched or tested for movement/firing until installed (or replaced by a clean C++ project scaffold). | `ls -la "/Users/Shared/Epic Games/UE_5.8"`, `ls -la "/Users/Shared/Epic Games/UE_5.8/FeaturePacks"` |
| **10. Blender MCP Connection & Status** | **Verified** | Blender `5.3.0` live with 12 MCP tools (`execute_blender_code`, `get_scene_info`, `look`, `get_addon_status`, etc.). `polyhaven: on`, `hyper3d: on` (free trial). Disk addon updated to protocol `19`; live Blender session still on protocol `16` until Blender restarts. | `blender:get_addon_status`, `uvx mcp-for-blender install-addon` |
| **11. Blender Scratch Prop Create / Inspect / Visual `look` / Cleanup** | **Verified** | Created scratch collection `Glassline_Preflight_Scratch` and prop `Glassline_Scratch_RelayBeacon` at `(3.0, 0.0, 0.5)` (`0.56 x 0.56 x 0.71 m`, `48` verts, `30` polys, materials `Glassline_Scratch_DarkSlate` & `Glassline_Scratch_CyanGlow`), inspected via `get_scene_info` and 4-angle `look` render, then deleted collection, mesh, and materials and verified clean scene (`Cube`, `Light`, `Camera` only). | `blender:execute_blender_code`, `blender:get_scene_info`, `blender:look` |

## Manual / Human Steps Required Before Phase 1b / 2a

1. **Resolve Missing Arena Shooter Template (or Choose Clean C++ Scaffold):**
   - **Option A (Use Arena Shooter template as planned):** Open **Epic Games Launcher → Library → UE 5.8.4 → Options**, check **Templates and Feature Packs**, click **Apply**, then create `Glassline` using **Games → First Person → Arena Shooter** (and enable `ModelContextProtocol` + `AllToolsets` in the new project).
   - **Option B (Skip Epic template):** Stay in the current workspace, rename/replace `CounterStrike` with a clean C++ `Glassline` UE 5.8.4 project scaffold (Enhanced Input, First Person character, weapon & HUD contracts built directly in C++).
2. **Project Hygiene (once project folder is final):**
   - Save a copy of `Glassline-Antigravity-Build-Plan.md` next to the chosen `.uproject` as `GLASSLINE.md`.
   - Initialize Git (`git init` + `.gitignore` / `.gitattributes` for Unreal binaries) when entering Phase 1b.
3. **Hands-On Playtest:** Once the first-person pawn and rifle exist (from the Arena Shooter template or Phase 2a slice), perform a brief human playtest in PIE for mouse look, movement, and firing feel.
