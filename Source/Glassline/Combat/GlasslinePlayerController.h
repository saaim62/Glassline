#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Contracts/GlasslineHUDContract.h"
#include "GlasslinePlayerController.generated.h"

class AGlasslineCharacter;

/**
 * Local human player controller handling direct KBM input, read-only HUD projection,
 * and automatic teammate spectating upon mid-round elimination.
 */
UCLASS()
class GLASSLINE_API AGlasslinePlayerController : public APlayerController, public IGlasslineHUDReadModel
{
	GENERATED_BODY()

public:
	AGlasslinePlayerController();

	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	//~ IGlasslineHUDReadModel interface
	virtual FGlasslineHUDState GetHUDState() const override;
	virtual FOnGlasslineHUDStateChanged& OnHUDStateChanged() override { return HUDStateChangedDelegate; }
	//~ End IGlasslineHUDReadModel

	void AssignRoundCharacter(AGlasslineCharacter* InCharacter);
	bool IsScoreboardHeld() const { return bScoreboardHeld; }

	void NotifyDealtDamage(bool bWasHeadshot, bool bEliminated);
	void NotifyTookDamage(const FVector& HitLocation, AActor* InstigatorActor);
	void ExecuteUIAction(uint8 RawAction, EGlasslineWeaponId WeaponId = EGlasslineWeaponId::None);

private:
	void OnMoveForward(float Value);
	void OnMoveRight(float Value);
	void OnLookYaw(float Value);
	void OnLookPitch(float Value);
	void OnFirePressed();
	void OnFireReleased();
	void OnADSPressed();
	void OnADSReleased();
	void OnReloadPressed();
	void OnSprintPressed();
	void OnSprintReleased();
	void OnCrouchPressed();
	void OnCrouchReleased();
	void OnJumpPressed();
	void OnInteractPressed();
	void OnInteractReleased();
	void OnSelectPrimary();
	void OnSelectSidearm();
	void OnQuickSwap();
	void OnToggleLoadout();
	void OnSelectVX79();
	void OnSelectKP9();
	void OnTogglePause();
	void OnMenuConfirm();
	void OnNextArena();
	void OnScoreboardPressed();
	void OnScoreboardReleased();

	void AdjustSettingAndSave(float DeltaSens, float DeltaFov, float DeltaVol, bool bCyclePreset, bool bCycleFPS, bool bCycleDiff, bool bToggleTeam, bool bToggleWeapon);
	void UpdateSpectatorTarget();
	void SetLoadoutOpen(bool bOpen);
	void SelectLoadoutWeapon(EGlasslineWeaponId WeaponId);
	bool AllowsCombatInput() const;
	void PublishHUDChanges();

	TWeakObjectPtr<AGlasslineCharacter> OwnedCombatCharacter;
	FOnGlasslineHUDStateChanged HUDStateChangedDelegate;
	TOptional<FGlasslineHUDState> LastPublishedHUD;
	bool bFiringHeld = false;
	bool bScoreboardHeld = false;
	bool bPauseMenuOpen = false;
	bool bLoadoutPanelOpen = false;
	float HitmarkerRemaining = 0.0f;
	bool bHitmarkerHeadshot = false;
	float DamageFlashAlpha = 0.0f;
	float DamageDirectionAngleDeg = 0.0f;
	FString SpectatedTeammateName;
};
