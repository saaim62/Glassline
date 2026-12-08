# Glassline — Implementation Plan

**Engine & Toolchain:** Unreal Engine `5.8.4` (`BuildSettingsVersion.V7`, `EngineIncludeOrderVersion.Unreal5_8`), `Xcode 27.2`, Apple M4 Pro (48 GB RAM)  
**Sources of Truth:** [GLASSLINE.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/GLASSLINE.md), [DesignDecisions.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/DesignDecisions.md), [AGENTS.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/AGENTS.md)

---

## 1. Match-State Transitions & Authoritative Same-Tick Precedence

```mermaid
stateDiagram-v2
    [*] --> WaitingToStart
    WaitingToStart --> Preparation : "Start Round 1"
    Preparation --> Live : "Prep Timer Ends (10s)"
    Live --> RelayActive : "Relay Activated (35s)"
    Live --> Intermission : "Elimination or Live Timer Expires (105s)"
    RelayActive --> Intermission : "Relay Completed, Disabled, or All Wardens Eliminated"
    Live --> HalftimeSwap : "Round 6 Complete (Not Yet Swapped)"
    RelayActive --> HalftimeSwap : "Round 6 Complete (Not Yet Swapped)"
    Intermission --> Preparation : "Next Round (Score < 7)"
    HalftimeSwap --> Preparation : "Swap Teams, Reset Loadout, Start Round 7"
    Intermission --> MatchComplete : "First to 7 (or Sudden-Death Round 13)"
    Live --> MatchComplete : "Winning Point Reached"
    RelayActive --> MatchComplete : "Winning Point Reached"
    MatchComplete --> [*]
```

### Authoritative Same-Tick Event Precedence (`Live` and `RelayActive`)

| Priority | Event | State & Score Effect | Notes |
| --- | --- | --- | --- |
| **1** | **Relay Timer Completion** | Runners `+1` (`RelayCompleted`) → `Intermission` / `HalftimeSwap` / `MatchComplete` | Wins even if disable completes or Runners die on the same tick |
| **2** | **Relay Disable Completion** | Wardens `+1` (`RelayDisabled`) → `Intermission` / `HalftimeSwap` / `MatchComplete` | Valid only during `RelayActive` |
| **3** | **Relay Activation Commit** | `Live` → `RelayActive` (`35s` timer) | Blocks pre-activation timeout and Runner-elimination loss on that tick |
| **4** | **Team Elimination** | All Wardens dead → Runners `+1`; all Runners dead in `Live` → Wardens `+1` | Active relay stays live if all Runners are eliminated during `RelayActive` |
| **5** | **Pre-Activation Live Timer Expiry** | Wardens `+1` (`LiveTimerExpired`) | Evaluated only in `Live` when remaining time `<= 0` |

Halftime swaps Runners ↔ Wardens cleanly after **6 completed rounds** (no loadout carryover). First to **7** wins strictly; a **6–6** tie plays a single decisive Sudden-Death Round 13.

---

## 2. Map Flow & Overhead Layout Sketch

```mermaid
flowchart LR
    RS["Runner Spawn (Protected)"] --> SM["Street Market (Warm Amber, Short-Range)"]
    RS --> MT["Maintenance Tunnel (Sheltered Lower Rotation)"]
    RS --> SB["Skybridge (Cool Cyan Upper Crossover)"]

    SM -->|"Benchmark Corner"| EX["Site A: Exchange (Lower Dispatch Floor)"]
    ST["Service Stairs"] --> EX
    MT --> ST
    MT --> ML["Maintenance Lift Landing"]
    SB --> AR["Site B: Array (Upper Relay Platform)"]
    SB --> ST
    ML --> AR

    WS["Warden Spawn (Protected)"] --> EX
    WS --> AR
    WS --> SB
```

- **Target timings:** `7–9s` protected opening approach before first contact; `11–14s` site-to-site rotation via `Skybridge` (exposed, informational) or `Maintenance Tunnel` (sheltered, audio-cued).
- **Phase 2a slice scope:** Graybox `Site A: Exchange` (`≥ 2` entrances: Street Market + Service Stairs), `Runner Spawn`, `Warden Spawn`, and 1 fictional rifle (`2v2`).
- **Color & readability rule:** Grounded industrial concrete/wet asphalt/brushed steel; **warm amber** in `Street Market`, **cool cyan** on transit platforms/`Skybridge`, and **magenta reserved strictly** for Relay objective zones, device, and active alerts.

---

## 3. Module Boundaries & Content Layout

### C++ Module (`Source/Glassline/`)
- **`Contracts/`** *(Project Lead exclusive)*: `GlasslineTypes.h`, `GlasslineCombatContract.h`, `GlasslineObjectiveContract.h`, `GlasslineMatchContract.h/.cpp`, `GlasslineHUDContract.h` — pure interfaces, value structs, and `FGlasslineRoundEvaluator`.
- **`Match/`** *(`@gameplay` in Phase 3)*: `AGameModeBase` / `AGameStateBase` round orchestration driving `FGlasslineRoundEvaluator`, spawn/reset, and halftime swap.
- **`Combat/`** *(`@gameplay` in Phase 3)*: Shared player/bot weapon component, firing/spread/recoil, authoritative reload commit/cancel, and `IGlasslineDamageable` hit handling.
- **`AI/`** *(`@bots` in Phase 3)*: Perception (occluded sight & hearing), `StateTree` tasks/evaluators, symmetric `Recruit / Standard / Veteran` tunables, role assignment, and dropped-relay recovery.
- **`UI/`** *(`@presentation` in Phase 3)*: Read-only HUD model consumer (`IGlasslineHUDReadModel`), loadout selector, scoreboard, pause/results, and persistent settings (`1080p` `120 FPS` default cap).
- **`Tests/` & `Tests/QA/`**: Project Lead deterministic contract tests (`GlasslineRoundRulesTests.cpp`), Swarm unit tests (`Tests/Gameplay/`, `Tests/AI/`, `Tests/UI/`), and `@qa` regression tests (`Tests/QA/`).

### Content Layout (`Content/Glassline/`)
- `Maps/L_Glassline_Terminal.umap` *(Project Lead only)* and `Maps/Test/` *(`@qa` only, excluded from packaged builds)*.
- `Core/` *(Project Lead only: shared skeletons & master materials)*, `Environment/` *(`@environment`)*, `Characters/`, `Weapons/`, `UI/`, `Audio/`, `VFX/`.
- Source art kept separate under `ArtSource/Blender/`, automation scripts under `Scripts/Antigravity/`, and QA/design docs under `Docs/`.

---

## 4. Milestones & Gates (Phases 0–6)

| Phase | Owner | Deliverable | Gate to Advance |
| --- | --- | --- | --- |
| **0. Preflight** | Project Lead | Toolchain & MCP proof (`PreflightReport.md`) | Verified (done; Arena template bypassed via pure C++ scaffold) |
| **1a. Grill Me** | Project Lead + Owner | Consequential choices (`DesignDecisions.md`) | Verified (done; `120 FPS` `Performance` preset & `$0` constraint locked) |
| **1b. Scaffold** | Project Lead | `Glassline.uproject`, contracts, `AGENTS.md`, baseline test | `GlasslineEditor` compiles; `Glassline.Rules.DeterministicRoundAndPrecedence` passes; scaffold committed |
| **2a. Playable Slice** | Project Lead + Executor | Graybox `Exchange`, 1 rifle, `2v2` match + reset | 3 consecutive playable rounds pass; top-down image + human playtest checklist |
| **2b. Slice QA** | `@qa` (fresh chat) | Independent 3-round + bot relay verification | `@qa` signs off on exact Phase 2a commit |
| **3. Full Match** | Swarm (`@gameplay`, `@bots`, `@presentation`, `@environment`, `@verifier`) | Both sites, `5v5`, 3 weapons, menus/settings, 3 AI presets, Blender/Fab-free intake | Verified worker commits ready for Project Lead integration |
| **4. Integration & Art** | Project Lead | Integrated `5v5`, `Exchange` benchmark corner, full terminal art, weapon anims/VFX/audio | Routes remain usable; target silhouettes clean; pre-audit `@qa` handoff passes |
| **5. Release Audit** | `@qa` (`/run-workflow`, optional `/boost`) | Parallel 4-area audit + 20 fixed-seed bot rounds | Zero blocking rules/bot/asset failures; high-priority bugs fixed and retested |
| **6. Package & Handoff** | Project Lead → `@qa` | Apple Silicon `.app`, `1080p Performance` (`120 FPS` target) & `Visual` traces, credits | Packaged `.app` launches locally, passes full match & settings persistence, verified by `@qa` |

---

## 5. Role & Path Ownership Summary

Full rules and exact writable paths are enforced in [AGENTS.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/AGENTS.md): Project Lead exclusively owns `Contracts/`, `Config/`, `Glassline.uproject`, `Core/`, and `L_Glassline_Terminal.umap`; Swarm builders write strictly to their assigned `Source/` and `Content/` subfolders; `@verifier` is read-only; and `@qa` writes exclusively under `Source/Glassline/Tests/QA/**`, `Content/Glassline/Maps/Test/**`, `Scripts/Antigravity/**`, and `Docs/QA/**`.
