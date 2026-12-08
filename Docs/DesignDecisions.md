# Glassline — Phase 1a Design Decisions

**Recorded:** 2026-12-08  
**Target Hardware:** Apple Silicon MacBook Pro M4 Pro, 48 GB RAM (`macOS 27.0`)  
**Engine & Toolchain:** Unreal Engine `5.8.4`, `Xcode 27.2`  
**Asset Budget:** Strictly `\$0` (free-only assets & tooling)  
**Source References:** [Glassline-Antigravity-Build-Plan.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Glassline-Antigravity-Build-Plan.md), [PreflightReport.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/PreflightReport.md)

---

## 1. Agreed Consequential Design Decisions (Grill Me Q1–Q5)

### Q1. Movement, Recoil Feedback & Aim Feel — **Modern Hybrid Tactical FPS**
- **Movement feel:** Snappy ground acceleration and stopping without strict Counter-Strike counter-strafe accuracy gating. Controlled strafing remains accurate; sprinting and airborne states apply a clear movement spread penalty.
- **Weapon handling split:**
  - **Medium-range fictional rifle** *(Phase 2a slice primary)*: crisp aim-down-sights (ADS) zoom with a deterministic, learnable vertical and slight horizontal recoil kick pattern, responsive camera/crosshair feedback, and smooth recoil recovery.
  - **Short-range fictional SMG & compact sidearm** *(Phase 3)*: fast equip/swap handling, reliable close-range hip-fire, and distinct fire cadence and reload timings.
- **Shared authoritative combat:** Player and bots use the same C++ combat, damage, spread, and ammo contracts. Reloads use a single authoritative commit point driven by montage notify / timer with clean cancellation on weapon swap or sprint that preserves valid magazine and reserve counts.

### Q2. Side Switching, Match Resolution & Same-Tick Precedence — **Single Swap at Round 6 + Sudden-Death Round 13**
- **Match flow & timers (data-driven, overridable for automated tests):**
  - `10s` Preparation → `105s` Live Phase → `35s` Active-Relay Timer → `5s` Intermission (extended halftime banner after Round 6).
- **Halftime side swap:** After **6 completed rounds**, Runners and Wardens swap sides cleanly. Active weapons and loadout selections reset to round-start loadout selection (no economy/gear carryover), and bot objective roles re-seed for the swapped team.
- **Match point:** First to **7** wins strictly. At a **6–6** tie, Round 13 is a single decisive sudden-death match point (maximum 13 rounds per match).
- **Authoritative Same-Tick Event Precedence:**
  1. **Relay Timer Completion** → Runners win the round.
  2. **Relay Disable Completion** → Wardens win the round.
  3. **Relay Activation Commit** → Transitions round to Active-Relay state; blocks pre-activation timeout and Runner-elimination loss.
  4. **Team Elimination** → Resolves round only if objective state permits (all Wardens eliminated = Runners win; all Runners eliminated *before* relay activation = Wardens win; an active relay stays live if all Runners are eliminated).
  5. **Pre-Activation Live Timer Expiry** → Wardens win the round.

### Q3. Bot Difficulty & Team Symmetry — **Symmetric Team Scaling + Tactical-First Challenge**
- **Presets:** Three data-driven presets — **Recruit**, **Standard** *(default)*, and **Veteran** — applied **symmetrically** to both the 4 allied bots and 5 enemy bots (as well as 5v5 bot-only deterministic test matches).
- **Tactical-first scaling (no aimbot snaps):**
  - **Reaction delay floors:** `Recruit ~420 ms`, `Standard ~260 ms`, `Veteran ~170 ms`.
  - Scaling tightens burst length discipline, cone-based aim error (preserving human-like error floors), callout sharing delay, and site rotation/retake coordination speed.
- **Fair perception & navigation:** Bots rely strictly on game-world **sight (with line-of-sight occlusion)** and **hearing (occluded, distance-attenuated footsteps, gunfire, and relay audio)** — zero wallhack state reads. Explicit roles (Relay Carrier, Escort/Entry, Site Anchor, Rotator/Retake), dropped/inaccessible relay recovery with timeout fallback, and deterministic seeded PRNG for reproducible 20-round unattended tests.

### Q4. Tone of the Cyberpunk Transit Terminal & Asset Policy — **Grounded Industrial Transit Hub (Readability First, `\$0` Free Assets)**
- **Setting:** Late-night, rain-soaked municipal transit & cargo terminal under lockdown (`Exchange`, `Array`, `Street market`, `Skybridge`, `Maintenance tunnel`; benchmark corner: **Exchange entrance from Street market**).
- **Color & lighting discipline:** Wet asphalt, brushed steel, stained concrete, ceiling conduits, and bold painted sector wayfinding. **Warm amber** market stall practicals contrast against **cool cyan** transit platform signage; **magenta is reserved strictly for Relay objective zones, the relay device, and active objective alerts**.
- **Combat readability:** Restrained interior mist and lifted mid-tone bounce lighting keep Runner vs. Warden silhouettes readable across 30m+ sightlines without artificial character glow outlines.
- **Strict `\$0` Free Asset Policy:** Only free Fab / Quixel Megascans packs, CC0 Poly Haven textures/HDRIs/models, original Blender 5.3 models, and locally generated 2D signage/decals — all tracked in an asset credits manifest.

### Q5. Graphics Presets & M4 Pro Frame-Rate Target — **Software Lumen + `120 FPS` `1080p Performance` Preset**
- **`Performance` (`1080p 120 FPS` — Default & Release Gate Preset):**
  - `1920×1080` output tuned for M4 Pro 120 Hz ProMotion, default frame-rate cap **`120 FPS`** (`bSmoothFrameRate=False`, `FrameRateLimit=120.0`, user-selectable `60 / 120 / Uncapped`).
  - **Target:** **120 FPS median (`≤ 8.33 ms` frame time)** and **`≤ 10.5 ms` p95** with 9 bots.
  - **Rendering budget:** TSR temporal upscaling (`67%–80%` screen percentage tuned via GPU trace), **Software Lumen GI** (performance probe gather budget) + hybrid SSR / roughness-gated Software Lumen wet-floor reflections, strict dynamic shadow-caster budget (only key hero lights cast shadows; accent neons non-shadowing), bounded GPU Niagara rain, and staggered bot perception/StateTree ticks (`20 Hz` / `0.05s`) keeping Game Thread `< 3.5 ms`.
- **`Visual` (`Quality Showcase` Preset):**
  - `100%` render scale (`1080p` / `1440p`), High Software Lumen or Metal HWRT Lumen reflections (measured on M4 Pro), Virtual Shadow Maps on hero lights, richer volumetric fog shafts, and denser rain surface FX — evaluated against **`≥ 60 FPS` median (`≤ 16.67 ms`) / `≤ 20 ms` p95**.
- **`Competitive / Low` Preset:**
  - Non-Lumen fallback (SkyLight + SSR + low shadow/FX cost) available in settings for maximum locked frame headroom.

---

## 2. Changed Defaults vs. `GLASSLINE.md` Baseline

| Area | `GLASSLINE.md` Baseline | Agreed Glassline Default | Rationale |
| --- | --- | --- | --- |
| **Performance Target (`Performance` Preset)** | `1080p`, 9 bots, `60 FPS` median, `≤ 20 ms` p95 | `1080p` TSR, 9 bots, **`120 FPS` median (`≤ 8.33 ms`)**, **`≤ 10.5 ms` p95** (still log actual figures & any miss honestly) | Leverages Apple M4 Pro & 120 Hz ProMotion for crisp tactical FPS responsiveness |
| **Visual Showcase Target (`Visual` Preset)** | Separate quality preset evaluated with measurements | **`≥ 60 FPS` median (`≤ 16.67 ms`) / `≤ 20 ms` p95** | Preserves high-reflection / VSM / volumetric showcase option separately |
| **Default Frame Rate Cap** | Unspecified (UE defaults to 60 FPS smooth cap) | **`120 FPS` default cap** (`60 / 120 / Uncapped` in settings) | Prevents engine default 60 FPS cap from masking 120 FPS target |
| **Asset Sourcing Constraint** | Original or properly licensed assets | **Strictly `\$0` free-only** (Fab free, Quixel Megascans, Poly Haven CC0, Blender 5.3, built-in 2D gen) | Enforces zero-cost build requirement |

---

## 3. Routine `GLASSLINE.md` Defaults Retained

- **Match structure:** 1 human + 9 bots (5v5) for release; 2v2 (1 human + 3 bots) on 1 site (`Exchange`) and 1 firearm (rifle) for the Phase 2a playable slice.
- **Loadout:** Round-start loadout choice across 3 fictional firearms (medium-range rifle, compact sidearm, short-range SMG); movement, crouch, jump, fire, reload, ADS/aim, and swap.
- **Spectating & match controls:** Teammate spectator camera while eliminated between rounds; clean pause, resume, restart, rematch, and exit flows.
- **Settings persistence:** Mouse sensitivity, FOV, audio levels, video preset / FPS cap / render scale, and keyboard bindings persist across packaged `.app` relaunch.
- **Architecture & content layout:** Round transitions, combat state, and contracts in C++; Blueprints/DataAssets for tunables, animation graphs, and assembly; assets organized under `Content/Glassline/`.

---

## 4. Affected Acceptance Cases (Updates to Release Acceptance Matrix)

| Matrix Area | Concrete Adjustment / Addition |
| --- | --- |
| **Rules** | Automated tests explicitly exercise same-tick precedence (`Completion > Disable > Activation > Elimination > Pre-Activation Timeout`), halftime swap at Round 6 with loadout reset, and sudden-death Round 13 at `6–6`. |
| **Bots** | Fixed-seed 20-round unattended tests cover symmetric presets (`Recruit`, `Standard`, `Veteran`) with zero stuck rounds, plus occluded hearing/sight and dropped-relay recovery. |
| **Map & Presentation** | Benchmark corner & full-map captures verify magenta is restricted to Relay objective language and Runner/Warden silhouettes remain readable without outline glows. |
| **Performance** | Three 90-second warmed runs with 9 bots on `Performance` (`1080p` TSR) record actual median FPS & p95 frame time against **`120 FPS` (`≤ 8.33 ms`) / `≤ 10.5 ms` p95** (and separately measure `Visual` against `60 FPS / ≤ 20 ms` p95), keeping any miss visible with exact trace data. |
| **Assets** | Package & credits audit verifies every external asset is `\$0` free/CC0/Fab-free with recorded source URL, license, and modifications, and excludes scratch/test maps. |
