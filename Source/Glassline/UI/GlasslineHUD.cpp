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
}

void AGlasslineHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const IGlasslineHUDReadModel* ReadModel = Cast<IGlasslineHUDReadModel>(GetOwningPlayerController());
	if (!ReadModel)
	{
		return;
	}

	const FGlasslineHUDState State = ReadModel->GetHUDState();
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;

	// 1. Top match header (Runners cyan vs Wardens amber + Phase/Timer)
	const float HeaderW = 460.0f;
	const float HeaderX = (W - HeaderW) * 0.5f;
	DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.78f), HeaderX, 16.0f, HeaderW, 56.0f);

	const FString RunnerScoreText = FString::Printf(TEXT("RUNNERS  %d"), State.Match.RunnerScore);
	const FString WardenScoreText = FString::Printf(TEXT("%d  WARDENS"), State.Match.WardenScore);
	const FString TimerText = FString::Printf(TEXT("%s  %.0fs  |  R%d"),
		*GlasslineHUDHelpers::PhaseToString(State.Match.Phase),
		FMath::CeilToFloat(State.Match.PhaseTimeRemaining),
		State.Match.RoundNumber);

	DrawText(RunnerScoreText, FLinearColor(0.18f, 0.85f, 1.0f), HeaderX + 18.0f, 24.0f, nullptr, 1.15f);
	DrawText(WardenScoreText, FLinearColor(1.0f, 0.62f, 0.24f), HeaderX + HeaderW - 140.0f, 24.0f, nullptr, 1.15f);
	DrawText(TimerText, FLinearColor::White, HeaderX + 150.0f, 46.0f, nullptr, 0.95f);

	// 2. Magenta objective bar when Relay is active or channeling
	if (State.Match.Phase == EGlasslineMatchPhase::RelayActive || State.Match.Objective.InteractionProgress > 0.0f)
	{
		const float BarW = 320.0f;
		const float BarX = (W - BarW) * 0.5f;
		DrawRect(FLinearColor(0.08f, 0.02f, 0.08f, 0.8f), BarX, 82.0f, BarW, 24.0f);

		const float FillRatio = (State.Match.Objective.InteractionProgress > 0.0f)
			? State.Match.Objective.InteractionProgress
			: FMath::Clamp(State.Match.Objective.RelayTimeRemaining / 35.0f, 0.0f, 1.0f);
		DrawRect(FLinearColor(0.95f, 0.12f, 0.68f, 0.95f), BarX + 2.0f, 84.0f, (BarW - 4.0f) * FillRatio, 20.0f);

		const FString ObjLabel = (State.Match.Objective.InteractionProgress > 0.0f)
			? FString::Printf(TEXT("CHANNELING RELAY %.0f%%"), State.Match.Objective.InteractionProgress * 100.0f)
			: FString::Printf(TEXT("RELAY ACTIVE AT EXCHANGE: %.1fs"), State.Match.Objective.RelayTimeRemaining);
		DrawText(ObjLabel, FLinearColor::White, BarX + 18.0f, 86.0f, nullptr, 0.9f);
	}

	// 3. Crosshair (when alive)
	if (!State.bIsSpectating)
	{
		const float CX = W * 0.5f;
		const float CY = H * 0.5f;
		const FLinearColor CrossColor(0.85f, 0.96f, 1.0f, 0.92f);
		DrawLine(CX - 10.0f, CY, CX - 4.0f, CY, CrossColor, 2.0f);
		DrawLine(CX + 4.0f, CY, CX + 10.0f, CY, CrossColor, 2.0f);
		DrawLine(CX, CY - 10.0f, CX, CY - 4.0f, CrossColor, 2.0f);
		DrawLine(CX, CY + 4.0f, CX, CY + 10.0f, CrossColor, 2.0f);
	}
	else
	{
		const FString SpecText = State.SpectatedTeammateName.IsEmpty()
			? TEXT("ELIMINATED — WAITING FOR ROUND END")
			: FString::Printf(TEXT("SPECTATING: %s"), *State.SpectatedTeammateName);
		DrawText(SpecText, FLinearColor(0.95f, 0.85f, 0.35f), W * 0.5f - 140.0f, H - 140.0f, nullptr, 1.1f);
	}

	// 4. Bottom-left Health + Bottom-right VX-79 Kestrel Ammo
	DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.78f), 28.0f, H - 82.0f, 220.0f, 54.0f);
	DrawText(FString::Printf(TEXT("HP  %.0f / %.0f"), State.Health, State.MaxHealth),
		FLinearColor(0.35f, 0.95f, 0.72f), 44.0f, H - 64.0f, nullptr, 1.25f);

	DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.78f), W - 268.0f, H - 82.0f, 240.0f, 54.0f);
	const FString AmmoStr = State.ActiveWeapon.bReloading
		? TEXT("RELOADING...")
		: FString::Printf(TEXT("VX-79  %d / %d"), State.ActiveWeapon.MagazineAmmo, State.ActiveWeapon.ReserveAmmo);
	DrawText(AmmoStr, FLinearColor::White, W - 252.0f, H - 64.0f, nullptr, 1.2f);
}
