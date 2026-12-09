# Glassline — Exchange Visual Benchmark Report (2v2 Scope)

> **Scope Isolation Notice:** All rendering, asset, and frame-timing measurements in this report cover the **2v2 Exchange Visual Benchmark slice** (Street Market Entrance → Threshold Turnstiles → Exchange Relay Platform) on branch `art/exchange-visual-benchmark`. Full-map **5v5** performance will be benchmarked separately once this visual direction is approved and extended across the remaining lanes.

---

## 1. Test Hardware, Build & Environment Conditions

- **Machine:** Apple Silicon MacBook Pro (**Apple M4 Pro**, 14-core CPU, 36864 MB reported VRAM, 48 GB unified RAM)
- **OS / SDK:** macOS 27.0 (`26A5421a`), Xcode `27.2`, Unreal Engine `5.8.4` (`58902052`)
- **Power State During Profiling (`pmset -g batt`):** `Battery Power` (`57%`, discharging — not plugged into AC during this capture pass)
- **Packaged Application Path:** [Glassline.app](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacExchangeBenchmark/Glassline.app) (`Development`, Apple Silicon `arm64`, Metal `SM6`)
- **Active Gameplay Context:** Live `2v2` round in `L_Glassline_Terminal.umap` with AI bots active; identical deterministic 4-leg route (`8.0s` warmup + `24.0s` measurement at `1920x1080` windowed, `-novsync`).

### Reproducible Packaging & Launch Commands
```bash
# 1. Cook, build, stage, pak, and archive standalone macOS Development build
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="/Users/ibtisamasif/Downloads/CS1.6-V2/Glassline.uproject" \
  -noP4 -platform=Mac -clientconfig=Development -target=Glassline \
  -cook -build -stage -pak -archive \
  -archivedirectory="/Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacExchangeBenchmark" \
  -map="/Game/Glassline/Maps/L_Glassline_Terminal" \
  -unattended -utf8output

# Sync complete staged app bundle (includes Contents/UE cooked .pak/.utoc)
rm -rf "/Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacExchangeBenchmark/Glassline.app"
ditto "/Users/ibtisamasif/Downloads/CS1.6-V2/Saved/StagedBuilds/Mac/Glassline.app" \
      "/Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacExchangeBenchmark/Glassline.app"
```

---

## 2. Profiling Results (2v2 Exchange Route, `1920x1080` Output)

| Preset | Output Res | Internal Scale (`r.ScreenPercentage`) | Internal Res | GI / Reflections | VSM | Nanite | Samples | Median FPS | Mean FPS | Median Frame (ms) | P95 Frame (ms) | Min / Max (ms) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **Visual** *(Software Lumen)* | `1920x1080` | `75.0%` (TSR) | `1440x810` | Software Lumen (`DGI=1`, `Refl=1`) | Yes | Yes | `568` | **25.62** | 23.74 | 39.032 | **60.883** | 20.276 / 137.792 |
| **VisualHWRT** *(Metal Hardware Lumen)* | `1920x1080` | `75.0%` (TSR) | `1440x810` | Hardware Lumen (`DGI=1`, `Refl=1`, `HWRT=1`) | Yes | Yes | `608` | **26.27** | 25.35 | 38.060 | **51.712** | 13.893 / 189.333 |
| **Performance** *(120 FPS Target)* | `1920x1080` | `67.0%` (TSR) | `1286x724` | Direct (`DGI=0`) + SSR (`Refl=2`) | No | Yes | `644` | **29.34** | 26.84 | 34.081 | **57.528** | 17.350 / 128.245 |

### Honest Assessment Against Targets
- **Visual Target (`60 FPS` at `1080p`):** **Shortfall (`25.62 FPS` median, `60.883 ms` p95)** under standalone Development build on Battery Power (`57%`). Notice that even `Performance` (`29.34 FPS`, `57.528 ms` p95) only gained `~3.7 FPS` over Software Lumen while disabling Lumen GI/VSM/Fog, indicating a shared bottleneck on this run (likely Battery Power GPU/CPU clocks + Development build debug/telemetry overhead + unpooled 4K textures / multi-light shadow cost + macOS WindowServer compositing).
- **Next Optimization Candidates (Before 5v5 Expansion):** Plug into AC power and profile in `Shipping` / Unreal Insights (`Metal` GPU counters) to separate Battery/Development overhead from shader/VSM/4K-mipmap cost, clamp Exchange texture streaming/mip bias (`2K` max runtime for secondary concrete/props), and audit shadow-casting light overlaps.

---

## 3. Metal Ray Tracing vs Software Lumen Path Verification

Both Software Lumen (`-noraytracing`) and isolated Metal Hardware Lumen (`VisualHWRT`) were verified directly from runtime `FGlasslineRenderingDiagnostics` JSON dumps and packaged Metal logs:

- **`Visual` (Software Lumen):**
  - `Profile_Visual_2v2.json`: `rhiName="Metal"`, `rhiAdapter="Apple M4 Pro"`, `lumenHardwareRayTracingCVar=0`, `rayTracingCVar=0`, `rhiSupportsRayTracing=false`, `runtimeRayTracingEnabled=false`.
  - `Packaged_Visual.log`: `LogRendererCore: Ray tracing is disabled. Reason: not supported by current RHI.` (due to `-noraytracing`).
- **`VisualHWRT` (Isolated Metal Hardware Lumen Test):**
  - `Profile_VisualHWRT_2v2.json`: `rhiName="Metal"`, `rhiAdapter="Apple M4 Pro"`, `lumenHardwareRayTracingCVar=1`, `rayTracingCVar=1`, `rhiSupportsRayTracing=true`, `runtimeRayTracingEnabled=true`.
  - `Packaged_VisualHWRT.log`: `LogRendererCore: Ray tracing is enabled (dynamic). Reason: r.RayTracing=1 and r.RayTracing.EnableOnDemand=1.` and `LogRendererCore: Ray tracing shaders are enabled.`
- **Comparison Finding:** With Metal Ray Tracing shaders cooked (`r.RayTracing=True` in `DefaultEngine.ini`), Apple M4 Pro genuinely executed Hardware Lumen on Metal (`RuntimeRTEnabled=true`) and outperformed Software Lumen mesh-SDF/surface-cache tracing on this route (**26.27 FPS / 51.712 ms p95** vs **25.62 FPS / 60.883 ms p95**), albeit with a slightly higher cold-frame spike (`189.33 ms` max vs `137.79 ms` max).

---

## 4. Nanite & Virtual Shadow Maps (VSM) Evaluation

- **Nanite (`r.Nanite=1`):** Enabled selectively on high-density opaque bespoke meshes (`SM_MarketStall_Hero`, `SM_TransitSignFrame_Exchange`, `SM_RelayStation_Hero`) and dense Poly Haven props (`caged_hanging_light`, `modular_airduct_rectangular_01`, `concrete_road_barrier`, `security_camera_01`, `utility_box_02`, `plastic_crate_02`), with `bUsedWithNanite` set on opaque master materials (`M_Glassline_WetAsphalt`, `M_Glassline_PBR_Surface`, `M_Glassline_Emissive`). Explicitly kept **disabled** on `SM_ExchangeGlassCurtainWall` (uses `BLEND_Translucent` glass, unsupported by Nanite) and `SM_modular_chainlink_fence` (thin masked silhouette). Zero Nanite fallback/default-material warnings remain in packaged logs.
- **Virtual Shadow Maps (`r.Shadow.Virtual.Enable`):** Enabled (`1`) with `ResolutionLodBiasLocal=1.0` on `Visual` and `VisualHWRT`, producing crisp grounded contact shadows under the turnstiles, market stalls, crates, and bots without shadow-map acne on wet asphalt. Disabled (`0`) on `Performance` to shed local-light shadow page cost.

---

## 5. Character, Weapon, Audio & Lighting Verification

- **Distinct Team Silhouettes (`Paragon: Wraith` `$0`):** Runners deploy in `Wraith` (`SM_Wraith`, dark red armored silhouette) and Wardens deploy in `Wraith_LunarOps` (matte-white/titanium EVA helmet + glowing cyan dorsal thrusters).
- **Third-Person Bot Proof:** `Glassline.Art.CharacterAndWeaponProof` verified rigged non-T-pose states across `Idle_Combat`, directional 4-way jog (`Jog_Fwd`, `Jog_Right`), `BeginCrouchInput`, and `Idle_Ability_RMB` / `Ability_RMB_Walk_*` ADS aiming; bots appear mid-combat in [02_MovingBot_MixedLight.png](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/02_MovingBot_MixedLight.png).
- **First-Person Arms, Rifle & Timing Proof:** Gloved first-person arms (`SKM_FirstPersonHand_Male` dressed in dark matte `MI_Tactical_Sleeve` + leather `SKM_GlovesFull_Male` via `SetLeaderPoseComponent`) and futuristic HD **`SKM_VX79_CyberRifle`** (`/Game/Glassline/Weapons/SKM_VX79_CyberRifle`, derived from Epic's `$0` 4K `M_Wraith_Gun` rifle chassis with CNC beveled glowing cyan rail conduits, shroud cooling fins, digital scope telemetry bar, holographic reticle glass, and detachable cyan power-cell magazine rigged to `mag01` on `SK_Weapon_Full`) mounted on `hand_r` matching `BP_DemoCharacter` transforms; `Equip` (`Draw`), `ADS`, `Fire`/`ADS_Fire` (cyan-white muzzle flash), and `2.1s` time-synced `Reload` (`Reload_MagOut`, `Reload_MagIn`, `Reload_Bolt` WAVs) plus wet-asphalt footstep audio proved live in [03_Rifle_Reload_FP.png](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/03_Rifle_Reload_FP.png).
- **Environment & Fixture-Motivated Night Lighting:** 4K Poly Haven wet asphalt with organic `Noise` puddle mask (`0.038` roughness inside puddles, flattened puddle normals, darkened porous edges), bespoke Blender 5.3 market stalls, cyan transit gantry, glass curtain wall, Relay station, `NY_Subway` turnstiles/vending/help point, `ModularSubwayTunnels` structural panels/conduits/halogens + `MI_Dirt_1..7` grime decals, lit from visible warm `2800K` stall troughs, `6500K` cyan gantry lights, and overhead caged/halogen lamps.

---

## 6. Proof Deliverables & Asset Manifest

- **Screenshot 1 — Street Market Entrance:** [01_StreetMarket_Entrance.png](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/01_StreetMarket_Entrance.png)
- **Screenshot 2 — Moving Bots Under Mixed Light:** [02_MovingBot_MixedLight.png](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/02_MovingBot_MixedLight.png)
- **Screenshot 3 — First-Person Rifle Reload at Relay:** [03_Rifle_Reload_FP.png](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/03_Rifle_Reload_FP.png)
- **Gameplay Capture Video (MP4, 1920x1080):** [Exchange_GameplayCapture.mp4](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/Exchange_GameplayCapture.mp4)
- **Raw Profiling Data (JSON + CSV):** [Profile_Visual_2v2.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/Profile_Visual_2v2.json), [Profile_VisualHWRT_2v2.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/Profile_VisualHWRT_2v2.json), [Profile_Performance_2v2.json](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/Evidence/ExchangeBenchmark/Profile_Performance_2v2.json)
- **Complete `$0` Asset Manifest & Gaps:** [Docs/AssetCredits.md](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Docs/AssetCredits.md)
  - *Honest Free-Asset Gaps Recorded:* `Paragon: Murdock` cancelled mid-queue during Fab download (replaced with `$0` `Wraith` vs `Wraith_LunarOps` distinct armored/EVA silhouettes); two Quixel Megascans leak decals (`Leakage`, `Industrial Decal Leak 18`) failed Fab Megascans transfer (replaced with `$0` `ModularSubwayTunnels` `MI_Dirt_1..7` + `M_Glassline_WetAsphalt` puddle shader + `M_Glassline_WetPuddleDecal`).

---

## 7. Verification Status (Distinguished by Category)

1. **Compile (`GlasslineEditor` & `Glassline`):** **PASS** — UE `5.8.4` (`Build.sh` & `RunUAT.sh BuildCookRun`) exited `0`, 0 errors.
2. **Unattended Headless Automation (`UnrealEditor-Cmd`):** **PASS**
   - `Glassline.Art.ImportAndBuildExchangeBenchmark`: `Result={Success}` ([ReimportBenchmark.log](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Saved/Logs/ReimportBenchmark.log))
   - `Glassline.Art.ImportCyberRifle`: `Result={Success}` ([ImportCyberRifle.log](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Saved/Logs/ImportCyberRifle.log)) — verified `SKM_VX79_CyberRifle` bounds (`BoxExtent=(43.523, 2.400, 13.420)` cm vs `SKM_Weapon_Full (43.886, 2.795, 12.931)` cm) and material slots (`M_Wraith_Gun`, `MI_Emissive_Cyan`, `MI_Dark_Steel`, `M_Glassline_ArchitecturalGlass`).
   - `Glassline.Rules.DeterministicRoundAndPrecedence`: `Result={Success}` ([ArtSuiteVerification.log](file:///Users/ibtisamasif/Downloads/CS1.6-V2/Saved/Logs/ArtSuiteVerification.log))
   - `Glassline.Slice.ThreeConsecutiveRoundsAndReset`: `Result={Success}`
   - `Glassline.Slice.TimerExpiryAndWeaponReloadRules`: `Result={Success}`
   - `Glassline.QA.SliceIndependentAudit`: `Result={Success}`
   - `Glassline.Art.CharacterAndWeaponProof`: `Result={Success}`
3. **Packaged `.app` Metal Execution (`Glassline.app`):** **PASS** — Ran all 5 passes (`Visual`, `Performance`, `VisualHWRT`, `ProofShots`, `VideoFrames`) cleanly at `1920x1080` on Apple M4 Pro Metal.
4. **Live-Editor PIE:** Not separately re-captured after packaged `.app` validation (all runtime verification conducted directly in packaged `.app` Metal + headless automation).
5. **Human Playtest:** **PENDING OWNER REVIEW** — Ready for owner hands-on testing of aim feel, recoil, visual grading, and approval before expanding this art pass to the rest of `L_Glassline_Terminal`.
