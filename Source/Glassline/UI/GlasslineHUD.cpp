#include "UI/GlasslineHUD.h"

#include "Combat/GlasslinePlayerController.h"
#include "Contracts/GlasslineHUDContract.h"
#include "Engine/Canvas.h"

namespace GlasslineHUDHelpers
{
	FString PhaseToString(EGlasslineMatchPhase Phase)
	{
		switch (Phase)
		{
		case EGlasslineMatchPhase::Preparation:
			return TEXT("PREP");
		case EGlasslineMatchPhase::Live:
			return TEXT("LIVE");
		case EGlasslineMatchPhase::RelayActive:
			return TEXT("RELAY ACTIVE");
		case EGlasslineMatchPhase::Intermission:
			return TEXT("ROUND OVER");
		case EGlasslineMatchPhase::HalftimeSwap:
			return TEXT("HALFTIME SWAP");
		case EGlasslineMatchPhase::MatchComplete:
			return TEXT("MATCH COMPLETE");
		default:
			return TEXT("STANDBY");
		}
	}

	FString PresetLabel(EGlasslineGraphicsPreset Preset)
	{
		switch (Preset)
		{
		case EGlasslineGraphicsPreset::CompetitiveLow:
			return TEXT("COMPETITIVE LOW");
		case EGlasslineGraphicsPreset::Visual:
			return TEXT("VISUAL (LUMEN)");
		case EGlasslineGraphicsPreset::VisualHardwareLumen:
			return TEXT("VISUAL (HW LUMEN)");
		case EGlasslineGraphicsPreset::Performance:
		default:
			return TEXT("PERFORMANCE 120");
		}
	}

	FString DifficultyLabel(EGlasslineDifficultyPreset Diff)
	{
		switch (Diff)
		{
		case EGlasslineDifficultyPreset::Recruit:
			return TEXT("RECRUIT");
		case EGlasslineDifficultyPreset::Veteran:
			return TEXT("VETERAN");
		case EGlasslineDifficultyPreset::Standard:
		default:
			return TEXT("STANDARD");
		}
	}

	FString WeaponLabel(EGlasslineWeaponId WeaponId)
	{
		return (WeaponId == EGlasslineWeaponId::KP9_Viper)
			? TEXT("KP-9 VIPER (SMG)")
			: TEXT("VX-79 KESTREL (RIFLE)");
	}
}

void AGlasslineHUD::RegisterButtonRect(float X, float Y, float W, float H, EGlasslineUIAction Action)
{
	FGlasslineUIButtonRect Rect;
	Rect.Min = FVector2D(X, Y);
	Rect.Max = FVector2D(X + W, Y + H);
	Rect.Action = Action;
	ActiveButtons.Add(Rect);
}

EGlasslineUIAction AGlasslineHUD::HitTestButton(float ScreenX, float ScreenY) const
{
	for (const FGlasslineUIButtonRect& Rect : ActiveButtons)
	{
		if (ScreenX >= Rect.Min.X && ScreenX <= Rect.Max.X && ScreenY >= Rect.Min.Y && ScreenY <= Rect.Max.Y)
		{
			return Rect.Action;
		}
	}
	return EGlasslineUIAction::None;
}

void AGlasslineHUD::DrawPanelBox(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border)
{
	DrawRect(Fill, X, Y, W, H);
	DrawLine(X, Y, X + W, Y, Border, 1.5f);
	DrawLine(X + W, Y, X + W, Y + H, Border, 1.5f);
	DrawLine(X + W, Y + H, X, Y + H, Border, 1.5f);
	DrawLine(X, Y + H, X, Y, Border, 1.5f);
}

void AGlasslineHUD::DrawActionButton(float X, float Y, float W, float H, const FString& Label, const FLinearColor& Accent, EGlasslineUIAction Action, bool bHighlighted)
{
	const FLinearColor Fill = bHighlighted
		? FLinearColor(Accent.R * 0.25f, Accent.G * 0.25f, Accent.B * 0.25f, 0.92f)
		: FLinearColor(0.05f, 0.08f, 0.12f, 0.88f);
	DrawPanelBox(X, Y, W, H, Fill, Accent);
	DrawRect(Accent, X, Y, 5.0f, H);
	DrawText(Label, FLinearColor::White, X + 16.0f, Y + H * 0.28f, nullptr, 1.05f);
	RegisterButtonRect(X, Y, W, H, Action);
}

void AGlasslineHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	ActiveButtons.Reset();

	const IGlasslineHUDReadModel* ReadModel = Cast<IGlasslineHUDReadModel>(GetOwningPlayerController());
	if (!ReadModel)
	{
		return;
	}

	const FGlasslineHUDState State = ReadModel->GetHUDState();
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;

	if (State.bInMainMenu)
	{
		DrawMainMenuOverlay(State, W, H);
		return;
	}

	// 1. Directional Damage Vignette & 3D->2D Site Waypoints
	if (State.DamageFlashAlpha > 0.01f)
	{
		const float A = FMath::Clamp(State.DamageFlashAlpha * 0.42f, 0.0f, 0.45f);
		DrawRect(FLinearColor(0.85f, 0.08f, 0.14f, A), 0.0f, 0.0f, W, 38.0f);
		DrawRect(FLinearColor(0.85f, 0.08f, 0.14f, A), 0.0f, H - 38.0f, W, 38.0f);
		DrawRect(FLinearColor(0.85f, 0.08f, 0.14f, A), 0.0f, 0.0f, 44.0f, H);
		DrawRect(FLinearColor(0.85f, 0.08f, 0.14f, A), W - 44.0f, 0.0f, 44.0f, H);
	}

	DrawWorldWaypoints(State, W, H);

	// 2. Top Match Header with Alive Pips & Sudden Death badge
	const float HeaderW = 540.0f;
	const float HeaderX = (W - HeaderW) * 0.5f;
	DrawPanelBox(HeaderX, 14.0f, HeaderW, 60.0f, FLinearColor(0.03f, 0.05f, 0.08f, 0.84f), FLinearColor(0.18f, 0.65f, 0.82f, 0.55f));

	const FString RunnerScoreText = FString::Printf(TEXT("RUNNERS  %d"), State.Match.RunnerScore);
	const FString WardenScoreText = FString::Printf(TEXT("%d  WARDENS"), State.Match.WardenScore);
	const bool bSuddenDeath = (State.Match.RunnerScore == 6 && State.Match.WardenScore == 6);
	const FString TimerText = FString::Printf(TEXT("%s  %.0fs  |  R%d%s"),
		*GlasslineHUDHelpers::PhaseToString(State.Match.Phase),
		FMath::CeilToFloat(State.Match.PhaseTimeRemaining),
		State.Match.RoundNumber,
		bSuddenDeath ? TEXT(" SUDDEN DEATH") : TEXT(""));

	DrawText(RunnerScoreText, FLinearColor(0.18f, 0.85f, 1.0f), HeaderX + 20.0f, 22.0f, nullptr, 1.2f);
	DrawText(WardenScoreText, FLinearColor(1.0f, 0.62f, 0.24f), HeaderX + HeaderW - 142.0f, 22.0f, nullptr, 1.2f);
	DrawText(TimerText, FLinearColor::White, HeaderX + 160.0f, 48.0f, nullptr, 0.95f);

	// Alive player pips from ScoreboardRows
	int32 AliveR = 0, AliveW = 0;
	for (const FGlasslineScoreboardRow& Row : State.ScoreboardRows)
	{
		if (!Row.bAlive) continue;
		if (Row.Team == EGlasslineTeam::Runners) ++AliveR;
		else if (Row.Team == EGlasslineTeam::Wardens) ++AliveW;
	}
	for (int32 p = 0; p < AliveR && p < 5; ++p)
	{
		DrawRect(FLinearColor(0.18f, 0.85f, 1.0f, 0.95f), HeaderX + 22.0f + p * 14.0f, 50.0f, 10.0f, 8.0f);
	}
	for (int32 p = 0; p < AliveW && p < 5; ++p)
	{
		DrawRect(FLinearColor(1.0f, 0.62f, 0.24f, 0.95f), HeaderX + HeaderW - 32.0f - p * 14.0f, 50.0f, 10.0f, 8.0f);
	}

	// 3. Magenta objective bar when Relay active or channeling
	if (State.Match.Phase == EGlasslineMatchPhase::RelayActive || State.Match.Objective.InteractionProgress > 0.0f)
	{
		const float BarW = 360.0f;
		const float BarX = (W - BarW) * 0.5f;
		DrawPanelBox(BarX, 82.0f, BarW, 26.0f, FLinearColor(0.08f, 0.02f, 0.08f, 0.86f), FLinearColor(0.95f, 0.12f, 0.68f, 0.9f));

		const float FillRatio = (State.Match.Objective.InteractionProgress > 0.0f)
			? State.Match.Objective.InteractionProgress
			: FMath::Clamp(State.Match.Objective.RelayTimeRemaining / 35.0f, 0.0f, 1.0f);
		DrawRect(FLinearColor(0.95f, 0.12f, 0.68f, 0.95f), BarX + 2.0f, 84.0f, (BarW - 4.0f) * FillRatio, 22.0f);

		const FString SiteName = (State.Match.Objective.TargetSite == EGlasslineSiteId::Array) ? TEXT("ARRAY") : TEXT("EXCHANGE");
		const FString ObjLabel = (State.Match.Objective.InteractionProgress > 0.0f)
			? FString::Printf(TEXT("CHANNELING RELAY %.0f%%"), State.Match.Objective.InteractionProgress * 100.0f)
			: FString::Printf(TEXT("RELAY ACTIVE AT %s: %.1fs"), *SiteName, State.Match.Objective.RelayTimeRemaining);
		DrawText(ObjLabel, FLinearColor::White, BarX + 22.0f, 87.0f, nullptr, 0.92f);
	}

	if (State.Match.Phase == EGlasslineMatchPhase::HalftimeSwap)
	{
		DrawPanelBox((W - 440.0f) * 0.5f, H * 0.28f, 440.0f, 64.0f, FLinearColor(0.04f, 0.06f, 0.10f, 0.92f), FLinearColor(0.18f, 0.85f, 1.0f, 0.9f));
		DrawText(TEXT("HALFTIME SIDE SWAP — LOADOUTS RESET"), FLinearColor(0.18f, 0.85f, 1.0f), (W - 350.0f) * 0.5f, H * 0.28f + 22.0f, nullptr, 1.2f);
	}

	DrawCombatIndicators(State, W, H);
	DrawKillfeedAndVitals(State, W, H);

	if (State.bLoadoutPanelOpen && !State.bInPauseMenu && State.Match.Phase != EGlasslineMatchPhase::MatchComplete)
	{
		DrawLoadoutPanel(State, W, H);
	}
	if (State.bScoreboardOpen)
	{
		DrawScoreboardOverlay(State, W, H);
	}
	if (State.bInPauseMenu)
	{
		DrawPauseMenuOverlay(State, W, H);
	}
	if (State.Match.Phase == EGlasslineMatchPhase::MatchComplete)
	{
		DrawResultsOverlay(State, W, H);
	}
}

void AGlasslineHUD::DrawWorldWaypoints(const FGlasslineHUDState& State, float W, float H)
{
	if (!Canvas)
	{
		return;
	}
	for (const FGlasslineSiteWaypoint& WP : State.SiteWaypoints)
	{
		FVector Projected = Canvas->Project(WP.WorldLocation);
		if (Projected.Z <= 0.0f)
		{
			continue;
		}
		const float SX = FMath::Clamp(Projected.X, 60.0f, W - 120.0f);
		const float SY = FMath::Clamp(Projected.Y, 115.0f, H - 140.0f);
		const FLinearColor Color = WP.bIsActiveRelaySite
			? FLinearColor(0.95f, 0.12f, 0.68f, 0.95f)
			: FLinearColor(0.22f, 0.85f, 1.0f, 0.78f);

		DrawPanelBox(SX - 44.0f, SY - 14.0f, 92.0f, 24.0f, FLinearColor(0.03f, 0.05f, 0.08f, 0.74f), Color);
		DrawText(WP.Label, Color, SX - 38.0f, SY - 9.0f, nullptr, 0.85f);
	}
}

void AGlasslineHUD::DrawCombatIndicators(const FGlasslineHUDState& State, float W, float H)
{
	if (!State.bIsSpectating)
	{
		const float CX = W * 0.5f;
		const float CY = H * 0.5f;
		const float Gap = FMath::Clamp(4.0f + State.CurrentSpreadDegrees * 4.5f, 4.0f, 26.0f);
		const float TickLen = 7.0f;
		const FLinearColor CrossColor(0.85f, 0.96f, 1.0f, 0.92f);

		DrawLine(CX - Gap - TickLen, CY, CX - Gap, CY, CrossColor, 2.0f);
		DrawLine(CX + Gap, CY, CX + Gap + TickLen, CY, CrossColor, 2.0f);
		DrawLine(CX, CY - Gap - TickLen, CX, CY - Gap, CrossColor, 2.0f);
		DrawLine(CX, CY + Gap, CX, CY + Gap + TickLen, CrossColor, 2.0f);

		if (State.bShowHitmarker)
		{
			const FLinearColor HMColor = State.bHitmarkerHeadshot
				? FLinearColor(1.0f, 0.24f, 0.28f, 0.98f)
				: FLinearColor(0.95f, 0.98f, 1.0f, 0.95f);
			DrawLine(CX - 12.0f, CY - 12.0f, CX - 5.0f, CY - 5.0f, HMColor, 2.4f);
			DrawLine(CX + 5.0f, CY - 5.0f, CX + 12.0f, CY - 12.0f, HMColor, 2.4f);
			DrawLine(CX - 12.0f, CY + 12.0f, CX - 5.0f, CY + 5.0f, HMColor, 2.4f);
			DrawLine(CX + 5.0f, CY + 5.0f, CX + 12.0f, CY + 12.0f, HMColor, 2.4f);
		}
	}
	else
	{
		const FString SpecText = State.SpectatedTeammateName.IsEmpty()
			? TEXT("ELIMINATED — WAITING FOR ROUND END")
			: FString::Printf(TEXT("SPECTATING: %s"), *State.SpectatedTeammateName);
		DrawText(SpecText, FLinearColor(0.95f, 0.85f, 0.35f), W * 0.5f - 140.0f, H - 140.0f, nullptr, 1.1f);
	}
}

void AGlasslineHUD::DrawKillfeedAndVitals(const FGlasslineHUDState& State, float W, float H)
{
	// Killfeed top-right
	for (int32 idx = 0; idx < State.Killfeed.Num(); ++idx)
	{
		const FGlasslineKillfeedEntry& KF = State.Killfeed[idx];
		const float KY = 20.0f + idx * 28.0f;
		DrawPanelBox(W - 360.0f, KY, 340.0f, 24.0f, FLinearColor(0.03f, 0.05f, 0.08f, 0.72f), FLinearColor(0.25f, 0.35f, 0.45f, 0.65f));
		const FString Line = FString::Printf(TEXT("%s  [%s%s]  %s"),
			*KF.KillerName, *KF.WeaponName, KF.bHeadshot ? TEXT(" HS") : TEXT(""), *KF.VictimName);
		const FLinearColor Col = (KF.KillerTeam == EGlasslineTeam::Runners)
			? FLinearColor(0.28f, 0.88f, 1.0f)
			: FLinearColor(1.0f, 0.68f, 0.28f);
		DrawText(Line, Col, W - 348.0f, KY + 4.0f, nullptr, 0.86f);
	}

	// Bottom-left Health + Carrier Badge
	DrawPanelBox(24.0f, H - 94.0f, 255.0f, 70.0f, FLinearColor(0.03f, 0.05f, 0.08f, 0.84f), FLinearColor(0.20f, 0.82f, 0.68f, 0.65f));
	DrawText(FString::Printf(TEXT("HP  %.0f / %.0f"), State.Health, State.MaxHealth),
		FLinearColor(0.35f, 0.95f, 0.72f), 40.0f, H - 82.0f, nullptr, 1.25f);
	const float HpPct = FMath::Clamp(State.Health / FMath::Max(1.0f, State.MaxHealth), 0.0f, 1.0f);
	DrawRect(FLinearColor(0.10f, 0.18f, 0.22f, 0.9f), 40.0f, H - 50.0f, 220.0f, 8.0f);
	DrawRect(FLinearColor(0.35f, 0.95f, 0.72f, 0.95f), 40.0f, H - 50.0f, 220.0f * HpPct, 8.0f);
	if (State.bCarryingRelay)
	{
		DrawText(TEXT("CARRYING RELAY — [E] ACTIVATE AT A / B"), FLinearColor(0.95f, 0.18f, 0.72f), 40.0f, H - 36.0f, nullptr, 0.82f);
	}
	else
	{
		DrawText(State.LocalPlayerTeam == EGlasslineTeam::Runners ? TEXT("TEAM: RUNNERS") : TEXT("TEAM: WARDENS"),
			State.LocalPlayerTeam == EGlasslineTeam::Runners ? FLinearColor(0.18f, 0.85f, 1.0f) : FLinearColor(1.0f, 0.62f, 0.24f),
			40.0f, H - 36.0f, nullptr, 0.85f);
	}

	// Bottom-right Dual-Slot Weapon Card + Reload Bar
	DrawPanelBox(W - 314.0f, H - 94.0f, 290.0f, 70.0f, FLinearColor(0.03f, 0.05f, 0.08f, 0.84f), FLinearColor(0.24f, 0.72f, 0.92f, 0.65f));
	const FString PrimaryStr = State.ActiveWeapon.bReloading
		? FString::Printf(TEXT("%s  RELOADING..."), *State.ActiveWeaponDisplayName)
		: FString::Printf(TEXT("%s   %d / %d"), *State.ActiveWeaponDisplayName, State.ActiveWeapon.MagazineAmmo, State.ActiveWeapon.ReserveAmmo);
	DrawText(PrimaryStr, FLinearColor::White, W - 298.0f, H - 82.0f, nullptr, 1.12f);

	if (State.ActiveWeapon.bReloading)
	{
		DrawRect(FLinearColor(0.10f, 0.15f, 0.20f, 0.9f), W - 298.0f, H - 52.0f, 258.0f, 8.0f);
		DrawRect(FLinearColor(0.18f, 0.85f, 1.0f, 0.95f), W - 298.0f, H - 52.0f, 258.0f * FMath::Clamp(State.ReloadProgress, 0.0f, 1.0f), 8.0f);
	}
	else
	{
		const FString SecStr = FString::Printf(TEXT("[Q] %s  %d/%d"), *State.SecondaryWeaponDisplayName, State.SecondaryWeapon.MagazineAmmo, State.SecondaryWeapon.ReserveAmmo);
		DrawText(SecStr, FLinearColor(0.65f, 0.75f, 0.82f), W - 298.0f, H - 50.0f, nullptr, 0.88f);
	}
	DrawText(TEXT("[1/2/Q] Swap  [B] Loadout  [Tab] Board  [Esc] Pause"), FLinearColor(0.55f, 0.64f, 0.72f), W - 300.0f, H - 34.0f, nullptr, 0.74f);
}

void AGlasslineHUD::DrawLoadoutPanel(const FGlasslineHUDState& State, float W, float H)
{
	const float PW = 520.0f;
	const float PH = 128.0f;
	const float PX = (W - PW) * 0.5f;
	const float PY = H - 245.0f;
	DrawPanelBox(PX, PY, PW, PH, FLinearColor(0.03f, 0.05f, 0.09f, 0.90f), FLinearColor(0.18f, 0.85f, 1.0f, 0.85f));
	DrawText(TEXT("LOADOUT SELECTOR  ([F1] / [F2] / CLICK)"), FLinearColor(0.75f, 0.92f, 1.0f), PX + 16.0f, PY + 10.0f, nullptr, 0.95f);

	DrawActionButton(PX + 16.0f, PY + 38.0f, 236.0f, 72.0f,
		TEXT("[F1] VX-79 KESTREL\n34 DMG | Med-Long Rifle"),
		FLinearColor(0.18f, 0.85f, 1.0f), EGlasslineUIAction::SelectVX79,
		State.SelectedPrimaryWeapon == EGlasslineWeaponId::VX79_Kestrel);

	DrawActionButton(PX + 268.0f, PY + 38.0f, 236.0f, 72.0f,
		TEXT("[F2] KP-9 VIPER\n882 RPM | Suppressed SMG"),
		FLinearColor(1.0f, 0.62f, 0.24f), EGlasslineUIAction::SelectKP9,
		State.SelectedPrimaryWeapon == EGlasslineWeaponId::KP9_Viper);
}

void AGlasslineHUD::DrawMainMenuOverlay(const FGlasslineHUDState& State, float W, float H)
{
	DrawRect(FLinearColor(0.01f, 0.02f, 0.04f, 0.68f), 0.0f, 0.0f, W, H);
	const float MW = 560.0f;
	const float MH = 590.0f;
	const float MX = (W - MW) * 0.5f;
	const float MY = FMath::Max(24.0f, (H - MH) * 0.5f);

	DrawPanelBox(MX, MY, MW, MH, FLinearColor(0.03f, 0.05f, 0.09f, 0.94f), FLinearColor(0.18f, 0.85f, 1.0f, 0.90f));
	DrawText(TEXT("GLASSLINE  //  TERMINAL LOCKDOWN"), FLinearColor(0.18f, 0.85f, 1.0f), MX + 28.0f, MY + 22.0f, nullptr, 1.45f);
	DrawText(TEXT("5v5 Tactical Cyber-Transit Operations"), FLinearColor(0.75f, 0.82f, 0.88f), MX + 28.0f, MY + 50.0f, nullptr, 0.95f);

	float Y = MY + 86.0f;
	const FLinearColor Cyan(0.18f, 0.85f, 1.0f);
	const FLinearColor Amber(1.0f, 0.62f, 0.24f);

	DrawActionButton(MX + 28.0f, Y, 504.0f, 44.0f,
		FString::Printf(TEXT("TEAM:  %s"), State.LocalPlayerTeam == EGlasslineTeam::Runners ? TEXT("RUNNERS (Activate Relay at A or B)") : TEXT("WARDENS (Defend & Retake)")),
		State.LocalPlayerTeam == EGlasslineTeam::Runners ? Cyan : Amber, EGlasslineUIAction::MenuToggleTeam);
	Y += 54.0f;

	DrawActionButton(MX + 28.0f, Y, 504.0f, 44.0f,
		FString::Printf(TEXT("PRIMARY:  %s  (+ S-4 TALON)"), *GlasslineHUDHelpers::WeaponLabel(State.SelectedPrimaryWeapon)),
		Cyan, EGlasslineUIAction::MenuTogglePrimaryWeapon);
	Y += 54.0f;

	DrawActionButton(MX + 28.0f, Y, 504.0f, 44.0f,
		FString::Printf(TEXT("BOT DIFFICULTY:  %s"), *GlasslineHUDHelpers::DifficultyLabel(State.ActiveDifficulty)),
		Cyan, EGlasslineUIAction::MenuCycleDifficulty);
	Y += 54.0f;

	DrawActionButton(MX + 28.0f, Y, 330.0f, 44.0f,
		FString::Printf(TEXT("VIDEO: %s"), *GlasslineHUDHelpers::PresetLabel(State.ActiveVideoPreset)),
		Cyan, EGlasslineUIAction::MenuCyclePreset);
	DrawActionButton(MX + 370.0f, Y, 162.0f, 44.0f,
		FString::Printf(TEXT("CAP: %s"), State.ActiveFrameRateCap > 1.0f ? *FString::Printf(TEXT("%.0f FPS"), State.ActiveFrameRateCap) : TEXT("UNCAPPED")),
		Cyan, EGlasslineUIAction::MenuCycleFPSCap);
	Y += 54.0f;

	DrawActionButton(MX + 28.0f, Y, 64.0f, 40.0f, TEXT(" - "), Cyan, EGlasslineUIAction::MenuSensDown);
	DrawPanelBox(MX + 98.0f, Y, 364.0f, 40.0f, FLinearColor(0.05f, 0.08f, 0.12f, 0.85f), Cyan);
	DrawText(FString::Printf(TEXT("MOUSE SENSITIVITY: %.2f"), State.MouseSensitivity), FLinearColor::White, MX + 120.0f, Y + 12.0f, nullptr, 0.98f);
	DrawActionButton(MX + 468.0f, Y, 64.0f, 40.0f, TEXT(" + "), Cyan, EGlasslineUIAction::MenuSensUp);
	Y += 50.0f;

	DrawActionButton(MX + 28.0f, Y, 64.0f, 40.0f, TEXT(" - "), Cyan, EGlasslineUIAction::MenuFovDown);
	DrawPanelBox(MX + 98.0f, Y, 364.0f, 40.0f, FLinearColor(0.05f, 0.08f, 0.12f, 0.85f), Cyan);
	DrawText(FString::Printf(TEXT("FIELD OF VIEW: %.0f deg"), State.FieldOfView), FLinearColor::White, MX + 120.0f, Y + 12.0f, nullptr, 0.98f);
	DrawActionButton(MX + 468.0f, Y, 64.0f, 40.0f, TEXT(" + "), Cyan, EGlasslineUIAction::MenuFovUp);
	Y += 50.0f;

	DrawActionButton(MX + 28.0f, Y, 64.0f, 40.0f, TEXT(" - "), Cyan, EGlasslineUIAction::MenuVolDown);
	DrawPanelBox(MX + 98.0f, Y, 364.0f, 40.0f, FLinearColor(0.05f, 0.08f, 0.12f, 0.85f), Cyan);
	DrawText(FString::Printf(TEXT("MASTER VOLUME: %.0f%%"), State.MasterVolume * 100.0f), FLinearColor::White, MX + 120.0f, Y + 12.0f, nullptr, 0.98f);
	DrawActionButton(MX + 468.0f, Y, 64.0f, 40.0f, TEXT(" + "), Cyan, EGlasslineUIAction::MenuVolUp);
	Y += 58.0f;

	DrawActionButton(MX + 28.0f, Y, 344.0f, 52.0f, TEXT("[ENTER] DEPLOY 5v5 MATCH"), FLinearColor(0.22f, 0.95f, 0.65f), EGlasslineUIAction::MenuDeployMatch, true);
	DrawActionButton(MX + 384.0f, Y, 148.0f, 52.0f, TEXT("EXIT"), Amber, EGlasslineUIAction::MenuQuitGame);
}

void AGlasslineHUD::DrawPauseMenuOverlay(const FGlasslineHUDState& State, float W, float H)
{
	DrawRect(FLinearColor(0.01f, 0.02f, 0.04f, 0.68f), 0.0f, 0.0f, W, H);
	const float PW = 520.0f;
	const float PH = 470.0f;
	const float PX = (W - PW) * 0.5f;
	const float PY = (H - PH) * 0.5f;

	const FLinearColor Cyan(0.18f, 0.85f, 1.0f);
	const FLinearColor Amber(1.0f, 0.62f, 0.24f);
	DrawPanelBox(PX, PY, PW, PH, FLinearColor(0.03f, 0.05f, 0.09f, 0.94f), Cyan);
	DrawText(TEXT("PAUSED  //  LIVE SETTINGS"), Cyan, PX + 24.0f, PY + 18.0f, nullptr, 1.35f);

	float Y = PY + 62.0f;
	DrawActionButton(PX + 24.0f, Y, 472.0f, 44.0f, TEXT("[ESC / P] RESUME MATCH"), FLinearColor(0.22f, 0.95f, 0.65f), EGlasslineUIAction::PauseResume, true);
	Y += 54.0f;

	DrawActionButton(PX + 24.0f, Y, 310.0f, 42.0f, FString::Printf(TEXT("VIDEO: %s"), *GlasslineHUDHelpers::PresetLabel(State.ActiveVideoPreset)), Cyan, EGlasslineUIAction::MenuCyclePreset);
	DrawActionButton(PX + 344.0f, Y, 152.0f, 42.0f, FString::Printf(TEXT("CAP: %s"), State.ActiveFrameRateCap > 1.0f ? *FString::Printf(TEXT("%.0f"), State.ActiveFrameRateCap) : TEXT("MAX")), Cyan, EGlasslineUIAction::MenuCycleFPSCap);
	Y += 52.0f;

	DrawActionButton(PX + 24.0f, Y, 60.0f, 38.0f, TEXT(" - "), Cyan, EGlasslineUIAction::MenuSensDown);
	DrawPanelBox(PX + 90.0f, Y, 340.0f, 38.0f, FLinearColor(0.05f, 0.08f, 0.12f, 0.85f), Cyan);
	DrawText(FString::Printf(TEXT("SENSITIVITY: %.2f"), State.MouseSensitivity), FLinearColor::White, PX + 110.0f, Y + 10.0f, nullptr, 0.95f);
	DrawActionButton(PX + 436.0f, Y, 60.0f, 38.0f, TEXT(" + "), Cyan, EGlasslineUIAction::MenuSensUp);
	Y += 48.0f;

	DrawActionButton(PX + 24.0f, Y, 60.0f, 38.0f, TEXT(" - "), Cyan, EGlasslineUIAction::MenuFovDown);
	DrawPanelBox(PX + 90.0f, Y, 340.0f, 38.0f, FLinearColor(0.05f, 0.08f, 0.12f, 0.85f), Cyan);
	DrawText(FString::Printf(TEXT("FOV: %.0f"), State.FieldOfView), FLinearColor::White, PX + 110.0f, Y + 10.0f, nullptr, 0.95f);
	DrawActionButton(PX + 436.0f, Y, 60.0f, 38.0f, TEXT(" + "), Cyan, EGlasslineUIAction::MenuFovUp);
	Y += 48.0f;

	DrawActionButton(PX + 24.0f, Y, 60.0f, 38.0f, TEXT(" - "), Cyan, EGlasslineUIAction::MenuVolDown);
	DrawPanelBox(PX + 90.0f, Y, 340.0f, 38.0f, FLinearColor(0.05f, 0.08f, 0.12f, 0.85f), Cyan);
	DrawText(FString::Printf(TEXT("VOLUME: %.0f%%"), State.MasterVolume * 100.0f), FLinearColor::White, PX + 110.0f, Y + 10.0f, nullptr, 0.95f);
	DrawActionButton(PX + 436.0f, Y, 60.0f, 38.0f, TEXT(" + "), Cyan, EGlasslineUIAction::MenuVolUp);
	Y += 54.0f;

	DrawActionButton(PX + 24.0f, Y, 230.0f, 44.0f, TEXT("RESTART MATCH"), Amber, EGlasslineUIAction::PauseRestartMatch);
	DrawActionButton(PX + 266.0f, Y, 230.0f, 44.0f, TEXT("MAIN MENU"), Amber, EGlasslineUIAction::PauseMainMenu);
	Y += 54.0f;

	DrawActionButton(PX + 24.0f, Y, 472.0f, 40.0f, TEXT("EXIT TO DESKTOP"), FLinearColor(0.88f, 0.25f, 0.30f), EGlasslineUIAction::MenuQuitGame);
}

void AGlasslineHUD::DrawScoreboardOverlay(const FGlasslineHUDState& State, float W, float H)
{
	const float SW = 720.0f;
	const float SH = 420.0f;
	const float SX = (W - SW) * 0.5f;
	const float SY = (H - SH) * 0.5f;

	DrawPanelBox(SX, SY, SW, SH, FLinearColor(0.02f, 0.04f, 0.07f, 0.92f), FLinearColor(0.18f, 0.85f, 1.0f, 0.85f));
	DrawText(TEXT("TACTICAL ROSTER  //  RUNNERS vs WARDENS"), FLinearColor::White, SX + 24.0f, SY + 16.0f, nullptr, 1.2f);
	DrawText(TEXT("OPERATOR                     STATUS        ELIMS   DEATHS   OBJ"), FLinearColor(0.65f, 0.78f, 0.88f), SX + 24.0f, SY + 48.0f, nullptr, 0.9f);

	float Y = SY + 76.0f;
	for (const EGlasslineTeam TeamFilter : { EGlasslineTeam::Runners, EGlasslineTeam::Wardens })
	{
		const FLinearColor TeamCol = (TeamFilter == EGlasslineTeam::Runners)
			? FLinearColor(0.18f, 0.85f, 1.0f)
			: FLinearColor(1.0f, 0.62f, 0.24f);
		for (const FGlasslineScoreboardRow& Row : State.ScoreboardRows)
		{
			if (Row.Team != TeamFilter) continue;
			const FString StatusStr = Row.bCarryingRelay ? TEXT("CARRIER") : (Row.bAlive ? TEXT("ALIVE") : TEXT("DOWN"));
			const FString Line = FString::Printf(TEXT("%-24s  %-10s  %3d     %3d      %3d"),
				*(Row.bIsLocalPlayer ? (Row.DisplayName + TEXT(" *")) : Row.DisplayName),
				*StatusStr, Row.Eliminations, Row.Deaths, Row.ObjectiveActions);
			DrawText(Line, Row.bIsLocalPlayer ? FLinearColor::White : TeamCol, SX + 24.0f, Y, nullptr, 0.92f);
			Y += 26.0f;
		}
		Y += 12.0f;
	}
}

void AGlasslineHUD::DrawResultsOverlay(const FGlasslineHUDState& State, float W, float H)
{
	DrawRect(FLinearColor(0.01f, 0.02f, 0.04f, 0.74f), 0.0f, 0.0f, W, H);
	DrawScoreboardOverlay(State, W, H - 70.0f);

	const float RW = 720.0f;
	const float RX = (W - RW) * 0.5f;
	const float RY = (H - 420.0f) * 0.5f - 85.0f;
	const bool bRunnersWon = (State.Match.MatchWinner == EGlasslineTeam::Runners);
	const FLinearColor WinCol = bRunnersWon ? FLinearColor(0.18f, 0.85f, 1.0f) : FLinearColor(1.0f, 0.62f, 0.24f);
	DrawPanelBox(RX, RY, RW, 68.0f, FLinearColor(0.03f, 0.05f, 0.09f, 0.95f), WinCol);
	DrawText(FString::Printf(TEXT("%s VICTORY  —  FINAL SCORE %d : %d"),
		bRunnersWon ? TEXT("RUNNERS") : TEXT("WARDENS"),
		State.Match.RunnerScore, State.Match.WardenScore), WinCol, RX + 24.0f, RY + 20.0f, nullptr, 1.45f);

	const float BY = (H + 420.0f) * 0.5f - 20.0f;
	DrawActionButton(RX + 24.0f, BY, 210.0f, 48.0f, TEXT("[ENTER] REMATCH"), FLinearColor(0.22f, 0.95f, 0.65f), EGlasslineUIAction::ResultsRematch, true);
	DrawActionButton(RX + 254.0f, BY, 210.0f, 48.0f, TEXT("MAIN MENU"), FLinearColor(0.18f, 0.85f, 1.0f), EGlasslineUIAction::PauseMainMenu);
	DrawActionButton(RX + 484.0f, BY, 210.0f, 48.0f, TEXT("EXIT"), FLinearColor(1.0f, 0.62f, 0.24f), EGlasslineUIAction::MenuQuitGame);
}
