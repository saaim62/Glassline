# Glassline — Repository Rules, Ownership & QA Handoff

## 1. Repository & Toolchain Rules

- **Engine & Platform:** Unreal Engine `5.8.4` (`/Users/Shared/Epic Games/UE_5.8`), `Xcode 27.2`, Apple Silicon MacBook Pro (M4 Pro, 48 GB RAM).
- **C++ Build Standards:** `BuildSettingsVersion.V7` and `EngineIncludeOrderVersion.Unreal5_8` (warnings-as-errors enabled: initialize all struct members, `: uint8` on `BlueprintType` enums with a `0` entry, `#include "*.generated.h"` always last in UObject headers).
- **Strict `\$0` Free-Only Asset Policy:** All external assets must come from free Fab / Quixel Megascans packs, CC0 Poly Haven assets, original Blender `5.3` source models, or locally generated 2D decals/UI. Every imported asset must be recorded in [Docs/AssetCredits.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/AssetCredits.md) with author, source URL or `.blend` path, license, modifications, allowed use, and scale/collision/LOD validation prior to integration.
- **Map & Packaging Hygiene:** Test and scratch maps (`Content/Glassline/Maps/Test/**`, `/Temp/**`) must never be added to the packaged map list; only `Content/Glassline/Maps/L_Glassline_Terminal.umap` (and menu map if separate) ships. Keep Blender source files under `ArtSource/Blender/` separate from imported `.uasset` files.
- **Single-Writer Binary & MCP Serialization:**
  - Strictly **one writer per binary `.uasset` or `.umap`** at any time.
  - Serialize all live Unreal Editor MCP tool calls against a single running editor instance.
  - When running headless `UnrealEditor-Cmd` automation tests while a GUI Unreal Editor is open on port `8000`, always pass `-ModelContextProtocolPort=8099` (plus `-NullRHI -Unattended -NoSplash -NoSound -NoP4`).
- **Legacy Folder Preservation:** Leave `CounterStrike/` untouched on disk (excluded via `.gitignore`).

---

## 2. Named Role Assignments & Exact Writable Paths

| Role | Conversation / Agent | Exact Writable Paths | Restrictions |
| --- | --- | --- | --- |
| **Project Lead & Integration Owner** | Main conversation *(executor acts as First-slice coder in Phase 2a)* | `Glassline.uproject`, `Config/**`, `Source/Glassline*.Target.cs`, `Source/Glassline/Glassline.Build.cs`, `Source/Glassline/GlasslineModule.*`, `Source/Glassline/Contracts/**`, `Source/Glassline/Tests/GlasslineRoundRulesTests.cpp`, `Content/Glassline/Maps/L_Glassline_Terminal.umap`, `Content/Glassline/Core/**`, `AGENTS.md`, `GLASSLINE.md`, `Docs/DesignDecisions.md`, `Docs/ImplementationPlan.md`, `Docs/PreflightReport.md` *(plus initial Phase 2a slice files in `Match/`, `Combat/`, `AI/`, `UI/` prior to Phase 3 Swarm)* | Owns shared contracts, main `.umap`, master materials/skeletons, branch merges, and packaging. |
| **Gameplay Coder** | `@gameplay` *(Phase 3 Swarm)* | `Source/Glassline/Match/**`, `Source/Glassline/Combat/**`, `Source/Glassline/Tests/Gameplay/**`, `Content/Glassline/Weapons/Data/**` | Read-only on `Contracts/`, `Config/`, `AI/`, `UI/`, `L_Glassline_Terminal.umap`. |
| **Bot Coder** | `@bots` *(Phase 3 Swarm)* | `Source/Glassline/AI/**`, `Source/Glassline/Tests/AI/**`, `Content/Glassline/Characters/AI/**` | Must use occluded sight/hearing only; no direct edits to `Match/` or `Combat/`. |
| **Presentation Coder** | `@presentation` *(Phase 3 Swarm)* | `Source/Glassline/UI/**`, `Source/Glassline/Tests/UI/**`, `Content/Glassline/UI/**`, `Content/Glassline/Audio/**`, `Content/Glassline/VFX/**`, `Content/Glassline/Weapons/Presentation/**` | Consumes read-only `IGlasslineHUDReadModel`; no edits to `Contracts/` or `Match/`. |
| **Environment Artist** | `@environment` *(Phase 3 Swarm)* | `ArtSource/Blender/**`, `Content/Glassline/Environment/**`, `Docs/AssetCredits.md` | Must NOT edit `L_Glassline_Terminal.umap` or `Content/Glassline/Core/**`; Project Lead places validated assets in the main map. |
| **Swarm Verifier** | `@verifier` *(Phase 3 Swarm)* | *(Read-only)* | Reviews worker diffs, runs scoped UBT builds & headless tests, and files failures back to the owning builder. |
| **Independent QA Tester** | `@qa` *(Separate conversation)* | `Source/Glassline/Tests/QA/**`, `Content/Glassline/Maps/Test/**`, `Scripts/Antigravity/**`, `Docs/QA/**` | Read-only across all shipping code & content; files defects back to the responsible builder; owns acceptance verdicts. |

---

## 3. QA Handoff Protocol & Verification Categories

### Handoff Payload (Project Lead → `@qa`)
Every handoff to `@qa` (Phase 2b slice, Phase 4 integrated build, Phase 6 release `.app`) must include:
1. Exact Git commit SHA (`git rev-parse HEAD`) and branch name.
2. Reproducible build command (`Build.sh GlasslineEditor Mac Development ...`) and automation test command.
3. Target level or packaged `.app` path (for Phase 6).
4. Explicit scope and known exclusions/unverified areas.

### Defect Report Format (`@qa` → Responsible Builder)
- Minimal reproduction steps (and fixed seed if deterministic).
- Actual result vs. expected result.
- Evidence path (log, screenshot, or trace file under `Docs/QA/` or `Saved/Logs/`).
- Severity (`Blocker`, `Major`, `Minor`) and owning role (`@gameplay`, `@bots`, `@presentation`, `@environment`, or Project Lead).

### Required Verification Distinction
All reports must explicitly separate:
1. **Compile:** UBT `Build.sh` exit code `0`.
2. **Unattended Headless Automation:** `UnrealEditor-Cmd -NullRHI -ExecCmds="Automation RunTests ...; Quit"`.
3. **Live-Editor PIE:** Interactive or scripted verification inside Unreal Editor.
4. **Packaged `.app`:** Standalone macOS build launched outside the editor.
5. **Human Playtest:** Owner hands-on check for aim feel, recoil, and enemy readability.
