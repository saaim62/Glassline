#pragma once

#include "CoreMinimal.h"
#include "Contracts/GlasslineCombatContract.h"
#include "Contracts/GlasslineMatchContract.h"
#include "Contracts/GlasslineTypes.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "GlasslineHUDContract.generated.h"

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineScoreboardRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineTeam Team = EGlasslineTeam::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	int32 Eliminations = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	int32 Deaths = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	int32 ObjectiveActions = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bAlive = true;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bCarryingRelay = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bIsLocalPlayer = false;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineKillfeedEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString KillerName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString VictimName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString WeaponName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineTeam KillerTeam = EGlasslineTeam::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bHeadshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float TimeRemaining = 5.0f;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineSiteWaypoint
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineSiteId SiteId = EGlasslineSiteId::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bIsActiveRelaySite = false;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineHUDState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineTeam LocalPlayerTeam = EGlasslineTeam::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float Health = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float MaxHealth = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FGlasslineWeaponAmmoState ActiveWeapon;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString ActiveWeaponDisplayName = TEXT("VX-79 Kestrel");

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FGlasslineWeaponAmmoState SecondaryWeapon;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString SecondaryWeaponDisplayName = TEXT("S-4 Talon");

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineWeaponId SelectedPrimaryWeapon = EGlasslineWeaponId::VX79_Kestrel;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineWeaponId SelectedSidearm = EGlasslineWeaponId::S4_Talon;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineArena SelectedArena = EGlasslineArena::Terminal;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineArena ActiveArena = EGlasslineArena::Terminal;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float ReloadProgress = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float CurrentSpreadDegrees = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bCarryingRelay = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bShowHitmarker = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bSniperScope = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bHitmarkerHeadshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float DamageFlashAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float DamageDirectionAngleDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FGlasslineMatchSnapshot Match;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bIsSpectating = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString SpectatedTeammateName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bInMainMenu = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bInPauseMenu = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bLoadoutPanelOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bScoreboardOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineDifficultyPreset ActiveDifficulty = EGlasslineDifficultyPreset::Standard;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	EGlasslineGraphicsPreset ActiveVideoPreset = EGlasslineGraphicsPreset::Visual;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float ActiveFrameRateCap = 60.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float MouseSensitivity = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float FieldOfView = 90.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	float MasterVolume = 0.85f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	TArray<FGlasslineSiteWaypoint> SiteWaypoints;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	TArray<FGlasslineScoreboardRow> ScoreboardRows;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	TArray<FGlasslineKillfeedEntry> Killfeed;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnGlasslineHUDStateChanged, const FGlasslineHUDState&);

UINTERFACE(MinimalAPI, BlueprintType)
class UGlasslineHUDReadModel : public UInterface
{
	GENERATED_BODY()
};

class GLASSLINE_API IGlasslineHUDReadModel
{
	GENERATED_BODY()

public:
	virtual FGlasslineHUDState GetHUDState() const = 0;
	virtual FOnGlasslineHUDStateChanged& OnHUDStateChanged() = 0;
};
