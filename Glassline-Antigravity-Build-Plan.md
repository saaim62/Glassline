# Glassline | Complete Antigravity prompt and build plan

Glassline is a modern offline tactical FPS. One player and nine bots compete on a single original map in a rain-soaked cyberpunk transit terminal. The first release includes the complete match loop, three fictional firearms, finished first-person animations, readable bot play, and a locally playable macOS build.

## Start here

1. In Unreal Engine 5.8, create a project named `Glassline` using **Games → First Person → Arena Shooter**. Use the installed UE 5.8 patch release and record the exact version. Use a new project folder on the external SSD if it is available. The sample supplies a starting point for input, weapons, HUD, and basic opponents.
2. Open the folder containing `Glassline.uproject` in the **Antigravity desktop App**. Keep Unreal running locally. Save this file beside the project file as `GLASSLINE.md`.
3. Set up the two MCP connections described below. Paste the **Master prompt** into a fresh Antigravity conversation. If the project is still empty, have the agent verify the Unreal installation and then create the project through the template if it can control the editor UI. The rest of the plan assumes a real `.uproject` exists.
4. Use the phase prompts in order. Select slash commands from Antigravity’s suggestions before pasting the text after the command. Select **Orchestrator** in the model picker for planning and integration if your plan exposes it. A regular agent conversation can run the same phase prompt.

## Roles and where to assign them

| Role | Who does it | Assignment point and responsibility |
| --- | --- | --- |
| **Project Lead and integration owner** | The main Antigravity conversation, with **Orchestrator** selected when available | The Master prompt assigns this role. Phase 1b records owners and paths in `AGENTS.md`. The Project Lead plans, assigns work, merges branches, owns the main `.umap` and shared assets, and packages the build. |
| **First-slice coder** | The executor in the Project Lead conversation | Phase 2a gives the executor the first playable 2v2 implementation. With a regular model selected, the agent in that conversation does the implementation. |
| **Swarm coordinator** | The conversation that launches `/swarm` | Launch Phase 3 in a separate conversation. The coordinator assigns named workers, tracks their work on the board, and hands the Project Lead the branch or commit references and review results. |
| **Gameplay coder** | `@gameplay` | The Phase 3 `/swarm` prompt assigns match rules, the objective and combat implementation, and weapon data. |
| **Bot coder** | `@bots` | The same prompt assigns navigation, perception, bot decisions, and difficulty. |
| **Presentation coder** | `@presentation` | The same prompt assigns UI, settings, animation integration, audio, and visual-effects hooks. |
| **Environment artist** | `@environment` | The same prompt assigns Blender meshes and asset intake. The Project Lead places the assets in the shared map. |
| **Swarm verifier** | `@verifier`, assigned by the Swarm coordinator | Reviews worker diffs, runs scoped tests, and reports regressions back to the builder during the Swarm. |
| **Independent QA tester** | `@qa`, a fresh Antigravity conversation that starts with the Phase 2b QA prompt | Checks the first playable and the integrated build, owns the acceptance verdict, runs the Phase 5 audit, and retests the exact release package. Can add test cases. Gameplay fixes go back to the original coder. |
| **Product owner and hands-on playtester** | You | Answer the Grill Me decisions and assess movement, aiming, enemy readability, and the visual style on your Mac. |

For the initial model setup, use **Gemini 4 Carbon** as the Orchestrator planner and **Gemini 4 Hydrogen** as its executor if both are selectable. Hydrogen is also a reasonable starting model for the Swarm builders. Use a fresh reasoning-model conversation for QA. If Carbon or Hydrogen is unavailable, choose an available model and keep the same ownership and independent QA. The model picker controls which model runs. The prompts below assign what each conversation and worker owns.

## Master prompt

Copy the entire block.

```text
You are the Glassline Project Lead and integration owner in the main Antigravity conversation. Read GLASSLINE.md in full. Use the product spec, phase prompts, and acceptance matrix in that file as the source of truth. Build a complete offline tactical FPS in Unreal Engine 5.8 for my Apple Silicon MacBook Pro M4 Pro with 48 GB RAM. Use an original cyberpunk transit-terminal map, fictional weapons, and original or properly licensed assets.

The release is one map, one two-site relay mode, one human, nine bots, three weapons, and a complete local match loop with menus, settings, and a packaged macOS build. Build one narrow playable slice before scaling. It must include one objective site, one firearm, three bots, and a full round with reset. A short gameplay playtest comes before the full art pass.

Start with a real environment check. Identify the .uproject, engine version, active Xcode selection, Git state, Unreal MCP tools exposed, and Blender MCP tools exposed. Use the live Unreal Editor to place and inspect a temporary object in a scratch level. Use Blender MCP to create and inspect a simple scratch prop. Keep proof separate from shipping content. Report the actual tool calls and observed results. If a tool is unavailable, record the exact failure, try one permitted recovery, and continue independent work. Report any native-editor or playtest step that needs a human.

Use the Grill Me phase to settle consequential design decisions. In Phase 1b record role names, file paths, and the handoff to independent QA in AGENTS.md. In Phase 2a have the executor implement the playable slice, then send the checked commit to the separate @qa conversation using Phase 2b. Once the shared interfaces compile and the slice passes, launch Phase 3 in a separate Swarm conversation with the named roles from the Roles section. Collect the worker commits and verifier results. You own integration, the main .umap, and shared .uasset files. Serialize Unreal MCP calls against a single editor instance. Use Blender for asset prep, Unreal for game integration and validation, and the terminal for source edits, builds, Git, and tests.

Implement in the milestones in GLASSLINE.md. Use Dynamic Workflows for independent review of gameplay, bots, assets, and packaging. For every milestone, show what was executed, what passed or failed, and where verification evidence exists. A successful compile, an editor playtest, an unattended run, and a packaged playtest are different results. Describe exactly which ones you verified. Carry forward outstanding failures until fixed or concretely blocked.

If I ask to run a phase, execute it and verify its outputs. Use judgment on routine, reversible implementation choices. Keep work local and preserve existing project changes. Output local commits, a playable macOS .app, a reproducible build command, test results, a short playtest checklist, and asset credits committed in the repo. Keep proposed improvements outside the release gate unless they are required for the brief.

Start with Phase 0 now. End this pass with the preflight report, the editor and Blender connection results, and the first design question if the tooling is ready.
```

## Connect the tools

| Tool | Setup and purpose |
| --- | --- |
| **Unreal MCP** | In UE 5.8 enable **Unreal MCP** and **All Toolsets**, then restart. Enable Auto Start Server in **Editor Preferences → Model Context Protocol**, or run `ModelContextProtocol.StartServer` in the Unreal console. Default endpoint `http://127.0.0.1:8000/mcp`. Keep it on the local machine. |
| **Blender MCP** | With `uvx` available, run `uvx mcp-for-blender install-addon`. Enable the add-on in Blender, open the MCP tab in the viewport sidebar, and check that the local server is running. |
| **Antigravity MCP config** | Open **Customizations → Installed → MCP Servers** and use **Copy Config File Path**. Merge the following entries with your existing configuration. Use the actual absolute path to `uvx` if the desktop App cannot resolve it. |
| **Fab and Git** | Use Fab inside Unreal for licensed assets. Use local Git for source. Track Unreal binaries and source art with Git LFS if using Git for these files. Confirm the remote’s storage limits before syncing heavy packs. |

```json
{
  "mcpServers": {
    "unreal": {
      "serverUrl": "http://127.0.0.1:8000/mcp"
    },
    "blender": {
      "command": "uvx",
      "args": ["mcp-for-blender"]
    }
  }
}
```

## Product spec

### Match and player experience

- **Mode.** Runners carry a fictional relay and can activate it at either of two sites. Wardens can interrupt activation and disable an active relay. Runners win when the active relay finishes. Wardens win on a successful disable or when time runs out before activation. Elimination resolves the round if the objective state allows it. An active relay remains live if all Runners are eliminated. Define precedence for eliminations, activation, and expiry that occur on the same tick, and test those combinations.
- **Roster.** The release default is one human and nine AI-controlled players split into two teams of five. The first slice is 2v2, including the human. Respawn between rounds and offer a teammate view while eliminated. Let the player restart or exit cleanly from pause and results.
- **Tunable defaults.** Use a 10-second preparation phase, 105-second live timer, 35-second active-relay timer, and 5-second intermission. First to seven wins after a side swap at six completed rounds. Run the same match rules regardless of the player’s side. Put timing, bot count, and score thresholds in data. Short warmups and timer overrides are available to tests.
- **Loadout.** Start each round with a simple loadout choice. Build a fictional medium-range rifle, compact sidearm, and short-range SMG. Give each distinct silhouettes, animations, audio, cadence, reload timing, and in-game handling. Implement movement, crouch, jump, fire, reload, aim, and swap. Use one shared combat implementation where player and bot rules overlap.
- **Menus and UI.** Main menu, difficulty and team selection, HUD for health/ammo/score/objective status, scoreboard, pause and resume, result screen and rematch. Persist mouse sensitivity, FOV, audio levels, video preset, and keyboard bindings across relaunch. Ensure a usable default keyboard-and-mouse setup.
- **Difficulty.** Three data-driven presets change reaction delay, aim error, decision cadence, and coordination. Bot perception uses game sight and hearing signals, including occlusion. Give bots explicit objective roles, route recovery, and handling for dropped or inaccessible relays. Keep the AI local and deterministic enough for fixed-seed scenario tests. Test both teams, including bot-only matches.

### Original map and art direction

| Map area | Purpose and character |
| --- | --- |
| **Exchange** | An open lower-level dispatch floor. Cargo cages break sightlines, with an exposed crossing and alternate entrances via the market and service stairs. |
| **Array** | A higher relay platform beside a suspended transit deck. A narrow access ramp opens into a wider station platform with a second entrance from a maintenance lift landing. |
| **Street market** | Short-range route through shutters, food stalls, and awnings. Warm light distinguishes it from the cool upper route. |
| **Skybridge** | Exposed upper crossover with deliberate cover breaks. Provides information and rotation while keeping the site itself readable. |
| **Maintenance tunnel** | Lower sheltered rotation with audio cues and a slower return path. Its exits sit away from direct spawn sightlines. |

Block out the overhead layout and test approach timings from each spawn. Each objective should have at least two usable entrances. Give both teams protected spawns and test that the opening approach has time for a decision before first contact. Verify that bots can reach both sites, use both entrances, and leave every spawn. Record one top-down image and timings for the shortest routes to each site. Adjust sightlines and timing before replacing geometry with production assets.

The benchmark corner is **the Exchange entrance from the street market**. Use wet asphalt, brushed steel, stained concrete, painted signage, ceiling conduits, and layered practical lights. Use warm stall lights, cyan transit signs, and a restrained magenta accent palette. Concentrate detail around sightlines and interaction points, with readable silhouettes across the arena. Aim for strong in-game visuals at playable frame rates. Start with software Lumen on the M4 Pro and evaluate more expensive settings with measurements in a separate quality preset.

### Architecture and content ownership

- Start with the template’s working input, HUD, and reusable Blueprint assets. Keep round transitions, combat state, and data contracts in C++ for source review and tests. Use Blueprints and data assets for tunables, presentation, animation graphs, and content assembly. Keep the match state authoritative inside the local game.
- Give the match, combat, AI, and UI code distinct folders under the project module. Put the shared team, round state, damage, weapon, and objective contracts under one integration owner. Expose narrow functions and read-only events to the HUD and bots.
- Use Enhanced Input, navigation meshes, and a single main AI decision framework. Start with the template’s StateTree setup if it fits. Add perception, route choice, and site actions incrementally. Use Unreal animation montages and notifies for presentation timing, with a single authoritative reload commit and clear cancellation rules.
- Place project assets under `Content/Glassline/` with separate areas for maps, environment, characters, weapons, UI, audio, and VFX. Keep the main `.umap`, common skeletons, master materials, and project config under explicit ownership. Keep scratch geometry and test-only assets out of the packaged map list.
- For each imported asset, record author, source URL or in-house path, license, modifications, and allowed use. Validate scale, pivot, collision, UVs, textures, material slots, skeletal rig, and any LOD behavior needed in the game. Pilot one prop and one skeletal asset before bulk import. Keep source Blender files separate from Unreal’s generated output.
- Add Git attributes for binary assets where appropriate. Keep build and editor caches out of version control. Make a local checkpoint commit at each passing milestone and record the artifact path plus exact engine version.

## Build phases and copy-paste prompts

| Phase | Output | Gate to advance |
| --- | --- | --- |
| 0. Preflight | Local engine and toolchain report, template smoke test, two MCP connection checks | The template launches. Every tool result is recorded as verified or blocked. |
| 1. Design | Decision log, overhead sketch, contract plan, task ownership | Mode rules and acceptance cases are explicit. Shared contracts and test scaffolding compile. |
| 2. Playable slice | One site, one firearm, 2v2 match and reset, placeholder art | The independent QA tester verifies three consecutive rounds and scripted bot interaction with the relay. |
| 3. Full match | Both sites, 5v5 offline mode, loadouts, menus and settings | Both teams are playable. All named win conditions are exercised. |
| 4. Art and animation | Benchmark corner, production map, three finished weapons, UI/audio/VFX | Test routes remain usable. The art pass preserves target readability. |
| 5. Verification | Fixed-seed match logs, functional tests, profiling traces, reproducible package | Release checks pass or outstanding failures are explicitly recorded. |
| 6. Handoff | Packaged macOS build, run instructions, asset credits, walkthrough | The packaged build launches and completes a match locally. |

### Phase 0 — Verify the real setup

```text
Read GLASSLINE.md. Inspect the project, Unreal engine patch, macOS version, selected full Xcode via xcode-select and xcodebuild, Git state, and the active MCP tool manifests. Launch the template and verify movement and firing in Play In Editor if the available tooling can drive it. Place and inspect one temporary Unreal actor in a scratch map. Create and inspect one simple Blender prop. Save a preflight table with check, actual result, and evidence location. If editor input requires me, identify the exact manual check. Keep implementation changes limited to preflight.
```

### Phase 1a — Grill Me

Use an installed `/grill-me` skill if you have one. The following prompt works in a regular conversation too.

```text
Grill me on Glassline as a technical game director. Ask one consequential question per turn, state your recommended choice and the trade-off, and wait for my answer. Start with how movement, recoil feedback, and aim should feel. Then resolve side switching, difficulty, the tone of the terminal, and the balance between the 1080p performance preset and the visual preset. Use GLASSLINE.md defaults for routine choices. Write the agreed decisions, affected acceptance cases, and any changed defaults to Docs/DesignDecisions.md when we finish.
```

### Phase 1b — Orchestrator plan and scaffold

```text
Read GLASSLINE.md and Docs/DesignDecisions.md. Create an Implementation Plan artifact showing the match-state transitions, map flow, module boundaries, milestones, and ownership. Prepare the smallest compilable contracts for team, damage, objective interaction, match phase, and read-only HUD state. Add an example deterministic round test. Put the repository rules, named role assignments, exact writable paths, and QA handoff in AGENTS.md. Reserve shared contracts, the project config, and the primary map for the Project Lead and reserve test-only paths for QA. Run a baseline build and test, then make a local scaffold commit. Report the commit and the commands you executed.
```

### Phase 2a — First playable with the Project Lead and executor

```text
Implement the Glassline 2v2 slice on one graybox objective site. Reuse the template’s working input and first-person setup. Add the preparation, live, relay activation, disable, intermission, and reset transitions needed for a complete round. Add one fictional rifle with functional ammo and reload. Add basic bot sight, navigation, and objective interaction. Keep three bots active and verify three playable rounds in a row. Record the test evidence for objective interactions, timer expiry, one elimination win, and a clean reset. Capture one top-down image of the site and give me a short playtest checklist for movement and gun feel.
```

### Phase 2b — Assign the independent QA tester

Open a fresh conversation in the same project and paste the following prompt. Give it the commit the Project Lead asks it to test.

```text
You are @qa, Glassline’s independent QA tester. Read GLASSLINE.md and AGENTS.md. Test the exact commit or packaged build identified by the Project Lead. For the first playable, independently verify three consecutive rounds, bot relay interaction, and clean reset. For the integrated build, run the release acceptance matrix and Phase 5 audit. For release, launch the exact packaged .app and record its path and matching commit. Add focused regression coverage under your assigned test paths if needed. Send gameplay or content failures to the responsible builder with a minimal reproduction, actual and expected result, evidence path, and severity. Rerun the failing scenario on the fix commit. Record pass, fail, or unverified for each applicable check. Preserve the distinction between automated runs, live-editor tests, packaged tests, and a human playtest.
```

### Phases 3–4 — Assign the Swarm workers, integrate, and finish art

Launch the Swarm prompt in a separate Antigravity conversation. After the review, bring the worker commit references and verifier findings back to the Project Lead conversation for integration.

```text
/swarm You are the Glassline Swarm coordinator. Read GLASSLINE.md, AGENTS.md, and the passing slice evidence. Assign @gameplay to match rules, the two-site objective, combat, and weapon data. Assign @bots to navigation, perception, objective AI, and difficulty. Assign @presentation to UI, settings, first-person animation integration, and audio/VFX hooks. Assign @environment to Blender meshes and the asset intake manifest. Give each builder a separate working copy and post their assigned paths and acceptance checks to the Swarm board. Reserve the primary .umap, common skeletons, shared contracts, and project config for the Project Lead. Use one writer per binary asset and serialize Unreal MCP calls against each editor. Assign @verifier to review the builders’ diffs, run scoped tests, and report failures to the responsible builder. Return the verified branch or commit references and unresolved findings to the Project Lead. Keep worker commits reachable until the Project Lead has integrated them.
```

```text
As Project Lead, integrate the verified worker commits and run the 5v5 match on both sites. Hand the integrated commit to @qa. Build and verify the Glassline art pass. Finish the Exchange entrance first using the approved palette, materials, and lighting. Capture two in-game angles and record packaged-build frame timings before repeating the style across the map. Validate scale, materials, collision, route clearance, and navigation after each group of replacements. Add first-person equip, idle, locomotion, fire, reload, and aim animations for each of the three fictional weapons, with appropriate sound and effects. Verify reload interruption, weapon switching, muzzle alignment, and HUD synchronization. Add character hit reactions and transitions with the existing rig. Capture four final gameplay angles and record remaining visual and performance issues by location.
```

### Phase 5 — Dynamic Workflows and optional Boost

Run the workflow from the independent @qa conversation. Send any implementation fixes to the Project Lead or the relevant coder.

```text
/run-workflow Write a reusable Glassline release audit and save it under Scripts/Antigravity. Run independent read-only reviews in parallel for four areas: match/objective transitions, bots and navigation, content/asset credits, and build plus performance reproducibility. Have each worker return structured pass/fail status with a reproduction command or evidence path and the highest-priority fix. Run shared live-editor checks serially. Have the final phase aggregate the results by acceptance item, identify which were actually executed, and flag blocking failures. Run the audit on the integrated commit.
```

```text
/boost Take the highest-priority reproducible Glassline bug from the audit. Reproduce it and save a failing automated case or deterministic playtest scenario. Fix the root cause in the smallest relevant module. Rerun the reproduction, neighboring tests, and the affected playtest. Report the before-and-after output and changed files.
```

Use Boost only if available on your plan. For a separate comparison, give a single agent and Swarm the same small task on clean worktrees from the same commit. Record elapsed time, failures, and human interventions. Keep evaluation out of the shipping project branches.

### Phase 6 — Package and hand off

```text
Package Glassline for local Apple Silicon macOS using the installed Unreal packaging path and a reproducible command. Record engine, Xcode, command line, build configuration, and output path. Launch the resulting .app from the packaged output. Verify the main menu, gameplay, side swap, final scoreboard, rematch, exit, and settings persistence after relaunch. Run the performance pass with nine bots, fixed settings, and a repeatable route. Save logs and traces, three gameplay screenshots, a short local launch guide, exact build instructions, and asset credits. List each acceptance check with status and evidence. Report the actual .app path and final commit. Hand that exact package to @qa for the independent acceptance verdict.
```

## Release acceptance matrix

| Area | Pass condition |
| --- | --- |
| **Build and launch** | A local Apple Silicon macOS package exists, launches outside the editor, loads Glassline as the only shipping gameplay map, and can complete a match. Record the engine, machine, executable path, and commit. |
| **Rules** | Tests exercise relay timer completion, disable, pre-activation timeout, relevant elimination outcomes, simultaneous-event priority, side swap, final score, pause, rematch, and clean reset. Each round awards exactly one point. |
| **Bots** | Fixed-seed scenario tests exercise navigation to both objectives and site entrances, dropped relay recovery, activation, disable, fallback for unreachable targets, and sight occlusion. Run at least 20 unattended fixed-seed rounds and record outcomes, timeouts, and stuck events. Require zero rounds that stall past their configured limit. |
| **Player controls and weapons** | All three weapons fire, run dry, reload, and swap. Cancellation preserves valid ammo totals and synchronizes the HUD. Settings changes survive a packaged relaunch. Elimination and the next round return control correctly. |
| **Map and presentation** | Each objective has at least two playable entrances. Captures show the market, both sites, and an upper-to-lower connection. No blocker collision, spawn trap, or unreadable objective marker is present on the tested routes. Obtain a human playtest for aim feel and enemy readability before calling them verified. |
| **Performance** | Target 1080p output with nine bots, a 60 FPS median, and a 95th-percentile frame time at or below 20 ms on the M4 Pro. Record the exact preset and render scale, machine power mode, and GPU/CPU traces over three runs of the same 90-second route after warm-up. Record a miss alongside the actual figures. |
| **Assets** | Every shipped external asset has credits and a valid source record. Package audit confirms test maps and unused source packs are excluded. |
| **Evidence** | Every passing check names the command, log, screenshot, trace, or witnessed playtest that supports it. Keep unmet targets visible in the handoff. |

## References

- [Unreal Engine 5.8 Unreal MCP setup](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-mcp-in-unreal-editor?application_version=5.8)
- [Unreal First Person and Arena Shooter template](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-template-in-unreal-engine?application_version=5.8)
- [Unreal macOS development requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine)
- [Unreal build operations](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine)
- [Blender MCP add-on](https://github.com/ahujasid/mcp-for-blender)
- [Antigravity MCP configuration](https://antigravity.google/docs/mcp/)
- [Antigravity model settings](https://antigravity.google/docs/models/)
- [Antigravity agent patterns](https://antigravity.google/docs/learn/how-agents-work/)
- [Antigravity Swarm](https://antigravity.google/docs/swarm/)
- [Antigravity Dynamic Workflows](https://antigravity.google/docs/dynamic-workflows/)
- [Antigravity Boost](https://antigravity.google/docs/boost/)
