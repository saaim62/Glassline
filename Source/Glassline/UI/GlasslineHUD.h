#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Contracts/GlasslineHUDContract.h"
#include "GlasslineHUD.generated.h"

UENUM()
enum class EGlasslineUIAction : uint8
{
	None = 0,
	MenuDeployMatch,
	MenuToggleTeam,
	MenuCycleDifficulty,
	MenuCyclePreset,
	MenuCycleFPSCap,
	MenuTogglePrimaryWeapon,
	MenuSensDown,
	MenuSensUp,
	MenuFovDown,
	MenuFovUp,
	MenuVolDown,
	MenuVolUp,
	MenuQuitGame,
	PauseResume,
	PauseRestartMatch,
	PauseMainMenu,
	SelectVX79,
	SelectKP9,
	ResultsRematch
};

USTRUCT()
struct GLASSLINE_API FGlasslineUIButtonRect
{
	GENERATED_BODY()

	FVector2D Min = FVector2D::ZeroVector;
	FVector2D Max = FVector2D::ZeroVector;
	EGlasslineUIAction Action = EGlasslineUIAction::None;
};

/**
 * Grounded cyberpunk vector HUD, Main Menu, Pause/Settings, Loadout Bar,
 * Scoreboard, Killfeed, Waypoints, and Match Results overlay.
 * Consumes IGlasslineHUDReadModel strictly read-only.
 */
UCLASS()
class GLASSLINE_API AGlasslineHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	EGlasslineUIAction HitTestButton(float ScreenX, float ScreenY) const;

private:
	void RegisterButtonRect(float X, float Y, float W, float H, EGlasslineUIAction Action);
	void DrawPanelBox(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border);
	void DrawActionButton(float X, float Y, float W, float H, const FString& Label, const FLinearColor& Accent, EGlasslineUIAction Action, bool bHighlighted = false);

	void DrawMainMenuOverlay(const FGlasslineHUDState& State, float W, float H);
	void DrawPauseMenuOverlay(const FGlasslineHUDState& State, float W, float H);
	void DrawScoreboardOverlay(const FGlasslineHUDState& State, float W, float H);
	void DrawResultsOverlay(const FGlasslineHUDState& State, float W, float H);
	void DrawLoadoutPanel(const FGlasslineHUDState& State, float W, float H);
	void DrawWorldWaypoints(const FGlasslineHUDState& State, float W, float H);
	void DrawCombatIndicators(const FGlasslineHUDState& State, float W, float H);
	void DrawKillfeedAndVitals(const FGlasslineHUDState& State, float W, float H);

	TArray<FGlasslineUIButtonRect> ActiveButtons;
};
