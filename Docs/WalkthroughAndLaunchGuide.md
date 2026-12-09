# Glassline — Walkthrough & Launch Guide

## Play the current source on macOS

From the checkout containing this PR, run `bash Scripts/PlayMac.sh`. This compiles the current source and opens a standalone game window. Set `UE_ROOT` if Unreal is installed elsewhere. A previously packaged `Glassline.app` contains the code it was built with.

The main menu shows Terminal, Freight Yard, Cooling Works and Sunbreak District. Select a map and press **Enter**. During a match, press **P**, select a map, then click **Start new match**. The match header shows the deployed arena. All four layouts use the Terminal world package. The editor's Maps folder therefore has one shipping level file.

Press **B** to equip a weapon from the six categories. For the heavy sniper, choose **M-50 Titan** under **Snipers**, then hold the right mouse button to use its scope.

## 1. Quick Launch (Standalone Packaged macOS Build)

Launch the Apple Silicon packaged release directly from Finder or Terminal:
```bash
open "/Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacRelease/Glassline.app"
```
Or launch directly in Terminal (e.g. `1920x1080` windowed with unlocked VSync):
```bash
"/Users/ibtisamasif/Downloads/CS1.6-V2/Build/MacRelease/Glassline.app/Contents/MacOS/Glassline" -ResX=1920 -ResY=1080 -windowed -novsync
```
- **Main Menu:** Opens over the live night transit terminal. Choose **Team** (`RUNNERS` or `WARDENS`), **Primary Loadout** (`VX-79 Kestrel` or `KP-9 Viper`), **Bot Difficulty** (`Recruit`, `Standard`, `Veteran`), **Video Preset** (`Competitive Low`, `Performance 120`, `Visual Lumen`), **FPS Cap** (`60`, `120`, `Uncapped`), **Sensitivity / FOV / Master Volume**, and click **`DEPLOY 5v5 MATCH`** (or press `Enter`).
- **Settings Persistence:** Saved automatically to `~/Library/Containers/com.YourCompany.Glassline/Data/Library/Application Support/Epic/Glassline/Saved/GlasslineSettings.json` and restored across `.app` relaunches.

---

## 2. Controls & Tactical Rules (5v5)

| Action | Key / Mouse |
| --- | --- |
| Move / Strafe | `W A S D` |
| Sprint | `Left Shift` *(cancels reload cleanly)* |
| Crouch / Jump | `Ctrl` or `C` / `Space` |
| Fire / Aim Down Sights (ADS) | `Left Click` / `Right Click` |
| Reload | `R` |
| Swap Weapon (`Primary <-> S-4 Talon`) | `1`, `2`, or `Q` *(cancels active reload cleanly without losing reserve ammo)* |
| Open Armory | `B`, or press `F1` (`VX-79 Kestrel`) / `F2` (`KP-9 Viper`) |
| Activate / Disable Relay | Hold `E` or `F` near `[A] EXCHANGE` or `[B] ARRAY` |
| Scoreboard | Hold `Tab` |
| Pause & Live Settings Menu | `Esc` or `P` |

### Match Rules & Map Sectors
- **Format:** `5v5` (`1` Human + `9` Occluded Tactical Bots), first to `7` rounds; **Halftime Side Swap** after Round `6` (teams swap, loadouts reset); **Sudden Death** Round `13` at `6–6`.
- **Two Sites:**
  - **`[A] Exchange`:** Ground-level concourse reached via **Street Market** (amber stalls + threshold turnstiles) or **Service Corridor**.
  - **`[B] Array`:** Elevated relay platform (`Z = +140 cm`) reached via **Maintenance Tunnel → West Ramp**, **Skybridge** (elevated mid crossover), or **East Warden Ramp**.
- **Objective Precedence:** Relay completion wins even if all Runners are eliminated post-activation; pre-activation carrier deaths drop the Relay for teammate recovery.

---

## 3. Reproducible Build & Headless Test Commands

```bash
# Compile GlasslineEditor (Apple Silicon, UE 5.8.4)
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" GlasslineEditor Mac Development \
  -Project="/Users/ibtisamasif/Downloads/CS1.6-V2/Glassline.uproject" -WaitMutex

# Run all headless automation tests (Rules, Slice, QA, Character/Weapon, Two-Site NavMesh, 20-Round Bot Soak)
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "/Users/ibtisamasif/Downloads/CS1.6-V2/Glassline.uproject" \
  -NullRHI -Unattended -NoSplash -NoSound -NoP4 -ModelContextProtocolPort=8099 \
  -abslog="/Users/ibtisamasif/Downloads/CS1.6-V2/Saved/Logs/ReleaseAutomationTests.log" \
  -ExecCmds="Automation RunTests Glassline.Rules+Glassline.Slice.ThreeConsecutiveRoundsAndReset+Glassline.Slice.TimerExpiryAndWeaponReloadRules+Glassline.QA.SliceIndependentAudit+Glassline.Art.CharacterAndWeaponProof+Glassline.Release; Quit"

# Run Phase 5 Release Audit
python3 /Users/ibtisamasif/Downloads/CS1.6-V2/Scripts/Antigravity/glassline_release_audit.py
```
