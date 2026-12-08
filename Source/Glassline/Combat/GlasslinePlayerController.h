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
	void OnScoreboardPressed();
	void OnScoreboardReleased();

	void UpdateSpectatorTarget();

	TWeakObjectPtr<AGlasslineCharacter> OwnedCombatCharacter;
	FOnGlasslineHUDStateChanged HUDStateChangedDelegate;
	bool bFiringHeld = false;
	bool bScoreboardHeld = false;
	FString SpectatedTeammateName;
};
