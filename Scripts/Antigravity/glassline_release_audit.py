#!/usr/bin/env python3
"""
Phase 5 Release Readiness & Audit Workflow for Glassline.
Verifies:
  1. Match & Objective Rules + Weapon/Settings test coverage in headless test logs
  2. Multi-site Bots & Navigation audit coverage
  3. Content, $0 Free-Asset Policy (Docs/AssetCredits.md), and Map/Cook hygiene
  4. Packaged Mac Glassline.app bundle, Settings relaunch persistence, and 5v5 profiling outputs
"""

import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CREDITS_PATH = ROOT / "Docs" / "AssetCredits.md"
DEFAULT_GAME_INI = ROOT / "Config" / "DefaultGame.ini"
APP_BUNDLE = ROOT / "Build" / "MacRelease" / "Glassline.app"
RELEASE_EVIDENCE_DIR = ROOT / "Docs" / "Evidence" / "Release5v5"
TEST_LOG_DIR = ROOT / "Saved" / "Logs"
OUT_JSON = ROOT / "Docs" / "QA" / "ReleaseAuditReport.json"
OUT_MD = ROOT / "Docs" / "QA" / "ReleaseAuditReport.md"


def audit_asset_credits() -> dict:
    errors = []
    if not CREDITS_PATH.exists():
        return {"pass": False, "errors": ["Missing Docs/AssetCredits.md"]}

    text = CREDITS_PATH.read_text(encoding="utf-8")
    required_entries = [
        "SKM_VX79_CyberRifle",
        "SKM_KP9_CyberSMG",
        "SKM_S4_CyberSidearm",
        "SM_MarketStall_Hero",
        "SM_TransitSignFrame_Exchange",
        "SM_ExchangeGlassCurtainWall",
        "SM_RelayStation_Hero",
        "asphalt_02",
        "concrete_wall_007",
        "Modular Subway Tunnels",
        "First Person Rifle Animation",
        "Turnstile Fare Gate",
        "Paragon: Wraith",
        "SFX_KP9_Fire",
        "SFX_S4_Fire",
        "SFX_Hitmarker",
        "SFX_Headshot",
        "SFX_RelayAlert",
    ]
    missing = [item for item in required_entries if item not in text]
    if missing:
        errors.append(f"Missing AssetCredits entries: {missing}")

    # Verify every table row specifies $0 price
    table_rows = [ln for ln in text.splitlines() if ln.startswith("| `") or ln.startswith("| **")]
    paid_rows = [ln for ln in table_rows if "$0" not in ln]
    if paid_rows:
        errors.append(f"Non-$0 rows found in AssetCredits.md: {len(paid_rows)}")

    bespoke_files = [
        "ArtSource/Blender/Bespoke/SKM_VX79_CyberRifle.blend",
        "ArtSource/Blender/Bespoke/SKM_KP9_CyberSMG.blend",
        "ArtSource/Blender/Bespoke/SKM_S4_CyberSidearm.blend",
        "ArtSource/Exports/Bespoke/SKM_VX79_CyberRifle.fbx",
        "ArtSource/Exports/Bespoke/SKM_KP9_CyberSMG.fbx",
        "ArtSource/Exports/Bespoke/SKM_S4_CyberSidearm.fbx",
    ]
    missing_disk = [f for f in bespoke_files if not (ROOT / f).exists()]
    if missing_disk:
        errors.append(f"Missing bespoke weapon files on disk: {missing_disk}")

    return {
        "pass": len(errors) == 0,
        "creditedRowCount": len(table_rows),
        "errors": errors,
    }


def audit_map_and_packaging_hygiene() -> dict:
    errors = []
    if not DEFAULT_GAME_INI.exists():
        return {"pass": False, "errors": ["Missing Config/DefaultGame.ini"]}

    ini_text = DEFAULT_GAME_INI.read_text(encoding="utf-8")
    if '/Game/Glassline/Maps/L_Glassline_Terminal' not in ini_text:
        errors.append("DefaultGame.ini missing L_Glassline_Terminal in MapsToCook")

    forbidden = ["Maps/Test", "/Temp/", "DemoMap", "Showcase"]
    for bad in forbidden:
        if bad in ini_text:
            errors.append(f"DefaultGame.ini contains disallowed cook path: {bad}")

    map_uasset = ROOT / "Content" / "Glassline" / "Maps" / "L_Glassline_Terminal.umap"
    if not map_uasset.exists() or map_uasset.stat().st_size < 10000:
        errors.append("Content/Glassline/Maps/L_Glassline_Terminal.umap missing or unexpectedly small")

    return {"pass": len(errors) == 0, "errors": errors}


def audit_automation_logs() -> dict:
    errors = []
    required_tests = [
        "Glassline.Rules.DeterministicRoundAndPrecedence",
        "Glassline.Slice.ThreeConsecutiveRoundsAndReset",
        "Glassline.Slice.TimerExpiryAndWeaponReloadRules",
        "Glassline.QA.SliceIndependentAudit",
        "Glassline.Art.CharacterAndWeaponProof",
        "Glassline.Release.ThreeWeaponsSwapCancelAndSettings",
        "Glassline.Release.TwoSiteHalftimeAndSuddenDeath",
        "Glassline.Release.MapEntrancesAndNavMeshAudit",
        "Glassline.Release.TwentyFixedSeedBotRounds",
    ]

    found_passed = set()
    candidates = []
    for folder in [TEST_LOG_DIR, RELEASE_EVIDENCE_DIR]:
        if folder.exists():
            candidates.extend(sorted(folder.glob("*.log"), key=lambda p: p.stat().st_mtime, reverse=True))

    for log_path in candidates[:12]:
        txt = log_path.read_text(encoding="utf-8", errors="ignore")
        for tname in required_tests:
            if re.search(rf"Result=\{{?(?:Success|Passed)\}}?.*Name=.*Path=\{{{re.escape(tname)}\}}|Result=\{{?(?:Success|Passed)\}}?.*{re.escape(tname)}", txt):
                found_passed.add(tname)

    missing = [t for t in required_tests if t not in found_passed]
    if missing:
        errors.append(f"Required automation tests not verified passed in logs: {missing}")

    return {
        "pass": len(errors) == 0,
        "verifiedTests": sorted(found_passed),
        "errors": errors,
    }


def audit_release_bundle_and_evidence() -> dict:
    errors = []
    exe_path = APP_BUNDLE / "Contents" / "MacOS" / "Glassline"
    pak_dir = APP_BUNDLE / "Contents" / "UE" / "Glassline" / "Content" / "Paks"
    if not exe_path.exists():
        errors.append(f"Missing packaged executable: {exe_path}")
    if not pak_dir.exists() or not any(pak_dir.glob("*.pak")):
        errors.append(f"Missing cooked .pak files inside {pak_dir}")

    settings_proof = RELEASE_EVIDENCE_DIR / "settings_relaunch_proof.json"
    settings_ok = False
    if settings_proof.exists():
        data = json.loads(settings_proof.read_text(encoding="utf-8"))
        settings_ok = bool(data.get("persistedAcrossRelaunch"))
    if not settings_ok:
        errors.append("Settings persistence across relaunch proof missing or failed")

    perf_runs = sorted(RELEASE_EVIDENCE_DIR.glob("perf_5v5_run*.json"))
    if len(perf_runs) < 3:
        errors.append(f"Expected >= 3 5v5 Performance profiling runs, found {len(perf_runs)}")

    shots = sorted(RELEASE_EVIDENCE_DIR.glob("*.png"))
    if len(shots) < 5:
        errors.append(f"Expected >= 5 multi-zone 1080p screenshots in {RELEASE_EVIDENCE_DIR}, found {len(shots)}")

    return {
        "pass": len(errors) == 0,
        "perfRunCount": len(perf_runs),
        "screenshotCount": len(shots),
        "settingsPersisted": settings_ok,
        "errors": errors,
    }


def main() -> int:
    report = {
        "assetCredits": audit_asset_credits(),
        "mapAndPackaging": audit_map_and_packaging_hygiene(),
        "automationTests": audit_automation_logs(),
        "releaseBundleAndEvidence": audit_release_bundle_and_evidence(),
    }
    overall_pass = all(sec["pass"] for sec in report.values())
    report["overallPass"] = overall_pass

    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    md_lines = [
        "# Glassline Phase 5 Release Audit Report",
        "",
        f"**Overall Result:** `{'PASS' if overall_pass else 'FAIL'}`",
        "",
        "## Audit Areas",
        f"1. **Content & `$0` Asset Credits:** `{'PASS' if report['assetCredits']['pass'] else 'FAIL'}` ({report['assetCredits'].get('creditedRowCount', 0)} ledger rows)",
        f"2. **Map & Packaging Hygiene:** `{'PASS' if report['mapAndPackaging']['pass'] else 'FAIL'}`",
        f"3. **Automated Rules, Multi-Site & 20-Round Soak:** `{'PASS' if report['automationTests']['pass'] else 'FAIL'}` ({len(report['automationTests'].get('verifiedTests', []))} verified tests)",
        f"4. **Packaged Mac `.app`, Settings Relaunch & 5v5 Evidence:** `{'PASS' if report['releaseBundleAndEvidence']['pass'] else 'FAIL'}` ({report['releaseBundleAndEvidence'].get('perfRunCount', 0)} perf runs, {report['releaseBundleAndEvidence'].get('screenshotCount', 0)} PNGs)",
        "",
    ]
    for name, sec in report.items():
        if isinstance(sec, dict) and sec.get("errors"):
            md_lines.append(f"### Failures in `{name}`")
            for err in sec["errors"]:
                md_lines.append(f"- {err}")
            md_lines.append("")

    OUT_MD.write_text("\n".join(md_lines), encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if overall_pass else 1


if __name__ == "__main__":
    sys.exit(main())
