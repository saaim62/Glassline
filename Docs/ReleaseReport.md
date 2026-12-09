# Glassline — Release Verification & Profiling Report

**Build Commit Base:** Branch `art/exchange-visual-benchmark` (built from `a9b9022`; `main` preserved untouched at `fc08729`, `stash@{0}` `wip-phase3-contracts` preserved untouched)  
**Toolchain:** Unreal Engine `5.8.4` (`/Users/Shared/Epic Games/UE_5.8`), `Xcode 27.2`, `BuildSettingsVersion.V7`, `EngineIncludeOrderVersion.Unreal5_8`  
**Host Hardware & Power:** Apple MacBook Pro (`Apple M4 Pro`, `48 GB RAM`), macOS Metal SM6, measured on **AC Power** (`pmset -g batt`: `Now drawing from 'AC Power'`)

---

## 1. Completed Scope Summary
- **Two-Site Photorealistic Night Transit Arena (`L_Glassline_Terminal.umap`):**
  - **Site A: Exchange** (`Street Market` warm amber stalls + threshold glass curtain wall + turnstiles + `Service Corridor` cyan entrance + `SM_RelayStation_Hero`).
  - **Site B: Array** (Elevated `Z = +140 cm` relay platform with 3 walkable entrances: `Maintenance Tunnel -> West Ramp` (`14°`), `Skybridge` elevated mid crossover with cover breaks, and `East Warden Ramp` (`14°`)).
  - Enclosed industrial ceiling trusses, dressed 5v5 Runner & Warden concourses, wet-asphalt multi-scale puddle shader (`M_Glassline_WetAsphalt`), wear/puddle decals, and culled hero/fill lighting.
- **Weapons, Combat & Audio (`$0` Free Assets Only):**
  - Three distinct rigged futuristic weapons bound to `SK_Weapon_Full`: `VX-79 Kestrel` (Rail Rifle, `30/90`), `KP-9 Viper` (Suppressed PDW SMG, `36/108`), and `S-4 Talon` (Smart Sidearm, `15/60`), with dual-slot inventory (`1`/`2`/`Q`), authoritative mid-reload swap cancellation preserving magazine/reserve counts, spread-reactive crosshair, hitmarkers, damage vignette, impact flash, and 12 procedural 48 kHz WAV cues.
- **5v5 Match Rules, Multi-Site Occluded Bots & UI/Persistence:**
  - `1` Human + `9` Bots (`5v5`), `10s` Prep / `105s` Live / `35s` Active-Relay / `5s` Intermission, first to `7`, halftime side swap after Round `6`, sudden-death Round `13` at `6–6`, both `Runners` and `Wardens` playable.
  - Main Menu, Preparation/`B` Loadout selector, `Tab` Scoreboard, `Esc`/`P` Pause & Live Settings Menu, 3D-to-2D site waypoints, live Killfeed, Halftime/Match Results screens, and persistent JSON settings (`Saved/GlasslineSettings.json`).

---

## 2. Verification Breakdown (Strictly Separated)

### A. Compile Verification
- **Command:** `"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" GlasslineEditor Mac Development -Project="/Users/ibtisamasif/Downloads/CS1.6-V2/Glassline.uproject" -WaitMutex`
- **Result:** **PASS** (Exit code `0`, `0` errors).

### B. Unattended Headless Automation (`UnrealEditor-Cmd -NullRHI`)
- **Command:** `"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "/Users/ibtisamasif/Downloads/CS1.6-V2/Glassline.uproject" -NullRHI -Unattended -NoSplash -NoSound -NoP4 -ModelContextProtocolPort=8099 -abslog="/Users/ibtisamasif/Downloads/CS1.6-V2/Saved/Logs/ReleaseAutomationTests.log" -ExecCmds="Automation RunTests Glassline.Rules+Glassline.Slice.ThreeConsecutiveRoundsAndReset+Glassline.Slice.TimerExpiryAndWeaponReloadRules+Glassline.QA.SliceIndependentAudit+Glassline.Art.CharacterAndWeaponProof+Glassline.Release; Quit"`
- **Evidence Log:** [ReleaseAutomationTests.log](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/ReleaseAutomationTests.log)
- **Result:** **9/9 executed suite tests PASS (`0` failures)** — plus `Glassline.Art.ImportCyberRifle` & `Glassline.Art.ImportAndBuildExchangeBenchmark` passed prior to cooking/saving all `.uasset`/`.umap` packages:
  - `Glassline.Rules.DeterministicRoundAndPrecedence` — **PASS**
  - `Glassline.Slice.ThreeConsecutiveRoundsAndReset` — **PASS**
  - `Glassline.Slice.TimerExpiryAndWeaponReloadRules` — **PASS**
  - `Glassline.QA.SliceIndependentAudit` — **PASS**
  - `Glassline.Art.CharacterAndWeaponProof` — **PASS**
  - `Glassline.Release.ThreeWeaponsSwapCancelAndSettings` — **PASS**
  - `Glassline.Release.TwoSiteHalftimeAndSuddenDeath` — **PASS**
  - `Glassline.Release.MapEntrancesAndNavMeshAudit` — **PASS** (verified non-partial Recast NavMesh paths to both `Exchange` and `Array` across 5 routes)
  - `Glassline.Release.TwentyFixedSeedBotRounds` — **PASS** (`20/20` unattended `5v5` rounds across `Recruit`/`Standard`/`Veteran`, `0` stalls)

### C. Packaged Standalone `.app` & Settings Persistence Across Relaunch
- **Bundle Path:** `/Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacRelease/Glassline.app` (`Development` Mac ARM64 `.app` with cooked `L_Glassline_Terminal.umap` only; `Maps/Test` and third-party demo maps excluded from cook).
- **Relaunch Persistence Proof:** [settings_relaunch_proof.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/settings_relaunch_proof.json) (`loadedFromDisk: true`, `persistedAcrossRelaunch: true` across separate `Write` and `Verify` invocations of the sandboxed `.app`).

### D. 5v5 (9-Bot) Metal Profiling Results *(Kept Separate from Prior `2v2` Exchange Benchmark)*
All runs executed on the standalone packaged `Glassline.app` at `1920x1080` windowed (`-novsync`, foreground-focused) with `1` Human + `9` active combat bots touring all 5 terminal sectors (`Street Market -> Exchange -> Skybridge -> Array -> Maintenance Tunnel`) on **AC Power**:

| Run / Preset | Measure Window | TSR Internal Scale | GI / Reflections / Shadows | Median FPS | Mean FPS | Median Frame Time | 95th-Percentile (`p95`) | Evidence JSON |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **CompetitiveLow** (`5v5`) | `30s` *(after 10s warmup)* | `58%` (`1114x626`) | GI Off / Refl Off / Shadows `0` | **`120.16 FPS`** | `119.83 FPS` | `8.323 ms` | **`8.794 ms`** | [competitive_low_5v5.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/competitive_low_5v5.json) |
| **Performance Run 1** (`5v5`) | `90s` *(after 12s warmup)* | `67%` (`1286x724`) | GI Off / SSR Refl / ShadowQ `1` | `82.25 FPS` | `70.25 FPS` | `12.158 ms` | `22.143 ms` | [perf_5v5_run1.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/perf_5v5_run1.json) |
| **Performance Run 2** (`5v5`) | `90s` *(after 12s warmup)* | `67%` (`1286x724`) | GI Off / SSR Refl / ShadowQ `1` | `76.41 FPS` | `65.68 FPS` | `13.087 ms` | `24.089 ms` | [perf_5v5_run2.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/perf_5v5_run2.json) |
| **Performance Run 3** (`5v5`) | `90s` *(after 12s warmup)* | `67%` (`1286x724`) | GI Off / SSR Refl / ShadowQ `1` | `79.56 FPS` | `68.88 FPS` | `12.569 ms` | `22.136 ms` | [perf_5v5_run3.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/perf_5v5_run3.json) |
| **Visual (Software Lumen)** (`5v5`) | `30s` *(after 10s warmup)* | `75%` (`1440x810`) | Software Lumen GI + Refl + VSM | `47.35 FPS` | `46.14 FPS` | `21.119 ms` | `27.021 ms` | [visual_lumen_5v5.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/Release5v5/visual_lumen_5v5.json) |

**Honest Target Evaluation:**
- **`CompetitiveLow` meets and exceeds the `120 FPS` / `<= 10.5 ms` p95 target** (`120.16 FPS` median, `8.794 ms` p95) with all 9 combat bots active.
- **`Performance` (`SSR + ShadowQ 1`)** improves dramatically over earlier unoptimized 2v2 battery numbers (`76.41–82.25 FPS` median vs `29.34 FPS`), though with SSR reflections enabled it remains below `120 FPS` (`22.1–24.1 ms` p95). Players wanting locked `120 FPS` in 5v5 can select `Competitive Low` directly in the Main Menu or Pause Settings.
- **`Visual (Software Lumen)`** averages `47.35 FPS` median across the full two-site 5v5 arena (`27.02 ms` p95), below the `60 FPS` aspirational target.

### E. Live-Editor PIE & Human Playtest
- **Live-Editor PIE:** Not separately tested in this release pass (covered via headless `FTestWorldWrapper` + packaged standalone `.app` Metal runs).
- **Human Playtest:** **Pending owner hands-on verification** for subjective mouse aim feel, recoil cadence, `KP-9` / `S-4` swap rhythm, and enemy silhouette readability during live play.
