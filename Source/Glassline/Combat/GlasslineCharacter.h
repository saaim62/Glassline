#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineCombatContract.h"
#include "GlasslineCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UGlasslineWeaponComponent;
class AGlasslineRelaySite;

/**
 * Shared tactical FPS character for the human player and AI bots.
 * Implements IGlasslineDamageable and routes weapon fire, reload, ADS, and objective channel actions.
 */
UCLASS()
class GLASSLINE_API AGlasslineCharacter : public ACharacter, public IGlasslineDamageable
{
	GENERATED_BODY()

public:
	AGlasslineCharacter();

	virtual void Tick(float DeltaSeconds) override;

	//~ IGlasslineDamageable interface
	virtual EGlasslineTeam GetCombatTeam() const override { return Team; }
	virtual bool IsCombatAlive() const override { return bAlive; }
	virtual FGlasslineDamageResult ApplyGlasslineDamage(const FGlasslineDamageSpec& Spec) override;
	//~ End IGlasslineDamageable

	void ResetCharacterForRound(EGlasslineTeam InTeam, const FTransform& SpawnTransform, bool bInCarryingRelay, const FString& InDisplayName);

	bool FireWeaponOnce(FRandomStream* OptionalRng = nullptr, FHitResult* OutHit = nullptr);
	bool StartWeaponReload();
	void CancelWeaponReload();
	void BeginADS();
	void EndADS();
	void BeginSprint();
	void EndSprint();
	void RequestWeaponSwapSlot(EGlasslineWeaponSlot NewSlot);
	void BeginObjectiveInteract();
	void EndObjectiveInteract();

	void MoveForwardInput(float Value);
	void MoveRightInput(float Value);
	void BeginCrouchInput();
	void EndCrouchInput();
	void JumpInput();

	bool CanActInCurrentPhase() const;
	void GetAimViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

	void SetCarryingRelay(bool bInCarryingRelay) { bCarryingRelay = bInCarryingRelay; }
	bool IsCarryingRelay() const { return bCarryingRelay; }
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	bool IsADS() const { return bIsADS; }
	bool IsSprinting() const { return bIsSprinting; }
	const FString& GetCombatDisplayName() const { return DisplayName; }
	EGlasslineWeaponSlot GetActiveWeaponSlot() const { return ActiveSlot; }

	UGlasslineWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	UStaticMeshComponent* GetHeadVisualMesh() const { return HeadVisualMesh; }

private:
	void UpdateTeamAppearance();
	void UpdateFirstPersonWeaponTransform(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> BodyVisualMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> HeadVisualMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> FirstPersonWeaponMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlasslineWeaponComponent> WeaponComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HeadMID = nullptr;

	EGlasslineTeam Team = EGlasslineTeam::None;
	float Health = 100.0f;
	float MaxHealth = 100.0f;
	bool bAlive = true;
	bool bCarryingRelay = false;
	bool bIsADS = false;
	bool bIsSprinting = false;
	bool bWantsInteract = false;
	EGlasslineWeaponSlot ActiveSlot = EGlasslineWeaponSlot::Primary;
	FString DisplayName = TEXT("Operator");
	TWeakObjectPtr<AGlasslineRelaySite> ActiveInteractSite;
};
