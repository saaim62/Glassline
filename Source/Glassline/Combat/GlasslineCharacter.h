#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineCombatContract.h"
#include "GlasslineCharacter.generated.h"

class UAnimSequence;
class UCameraComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class USoundBase;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UGlasslineWeaponComponent;
class AGlasslineRelaySite;

/**
 * Shared tactical FPS character for the human player and AI bots.
 * Uses rigged Paragon human silhouettes in 3rd person and matching gloved first-person arms + rigged rifle in 1st person.
 */
UCLASS()
class GLASSLINE_API AGlasslineCharacter : public ACharacter, public IGlasslineDamageable
{
	GENERATED_BODY()

public:
	AGlasslineCharacter();

	virtual void BeginPlay() override;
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
	void TogglePrimarySidearmSlot();
	void SetSelectedPrimaryWeapon(EGlasslineWeaponId NewPrimaryId);
	void SetSelectedSidearm(EGlasslineWeaponId NewSidearmId);
	EGlasslineWeaponId GetSelectedPrimaryWeaponId() const { return SelectedPrimaryWeaponId; }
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

	UGlasslineWeaponComponent* GetWeaponComponent() const;
	UGlasslineWeaponComponent* GetPrimaryWeaponComponent() const { return WeaponComponent; }
	UGlasslineWeaponComponent* GetSidearmWeaponComponent() const { return SidearmWeaponComponent; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	UStaticMeshComponent* GetHeadVisualMesh() const { return HeadVisualMesh; }
	USkeletalMeshComponent* GetFirstPersonArmsMesh() const { return FirstPersonHandsMesh; }
	USkeletalMeshComponent* GetFirstPersonGlovesMesh() const { return FirstPersonGlovesMesh; }
	USkeletalMeshComponent* GetFirstPersonRifleMesh() const { return FirstPersonRifleMesh; }

	const FString& GetActiveThirdPersonAnimName() const { return ActiveThirdPersonAnimName; }
	const FString& GetActiveFirstPersonAnimName() const { return ActiveFirstPersonAnimName; }
	bool IsThirdPersonRigAnimated() const;
	bool IsFirstPersonRigAnimated() const;

	/** Allows tests/automation to pose the human character's first-person rig visibly for camera inspection. */
	void SetFirstPersonPresentationVisibleForCapture(bool bVisible);
	void SetBenchmarkInvulnerable(bool bInInvulnerable) { bBenchmarkInvulnerable = bInInvulnerable; }

private:
	void EnsureVisualAndAudioAssetsLoaded();
	void RefreshActiveFirstPersonWeaponVisuals();
	void SyncViewModelVisibility();
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SculptedWeapon;
	EGlasslineWeaponId SculptedId = EGlasslineWeaponId::None;
	bool bUseSculptedWeapon = false;
	bool bCaptureAllowsViewModel = true;
	void UpdateMovementSpeedLimits();
	void UpdateTeamAppearance();
	void UpdateThirdPersonAnimation(float DeltaSeconds);
	void UpdateFirstPersonWeaponTransform(float DeltaSeconds);
	void UpdateFirstPersonAnimation(float DeltaSeconds);
	void UpdateReloadAudioAndFootsteps(float DeltaSeconds);
	void PlaySoundCueSafe(USoundBase* Sound, const FVector& Location, float VolumeMultiplier = 1.0f, float Pitch = 1.0f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera = nullptr;

	// Legacy proxy meshes kept hidden so existing collision/headshot component pointers remain valid
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> BodyVisualMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> HeadVisualMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> FirstPersonWeaponMesh = nullptr;

	// Production 1st-person rigged hands + tactical gloves + rigged rifle
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|FirstPerson", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonHandsMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|FirstPerson", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonGlovesMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|FirstPerson", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonRifleMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|FirstPerson", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> MuzzleFlashLight = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlasslineWeaponComponent> WeaponComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Glassline|Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGlasslineWeaponComponent> SidearmWeaponComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> RunnerBodyMeshAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> WardenBodyMeshAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> FPHandsMeshAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> FPGlovesMeshAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> FPRifleMeshAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> FPSMGMeshAsset = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> FPSidearmMeshAsset = nullptr;

	// Cached 3P Wraith animations
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_IdleCombat = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_IdleAim = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_JogFwd = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_JogBwd = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_JogLeft = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_JogRight = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_AimWalkFwd = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_AimWalkBwd = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_AimWalkLeft = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim3P_AimWalkRight = nullptr;

	// Cached 1P hand & rifle animations
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_Idle = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_Walk = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_Sprint = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_ADSPose = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_Draw = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_Fire = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_ADSFire = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_Reload = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Anim1P_ReloadEmpty = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AnimWep_Idle = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AnimWep_Fire = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AnimWep_Reload = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AnimWep_ReloadEmpty = nullptr;

	// Cached procedural audio cues
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_Fire = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_FireSMG = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_FireSidearm = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_Hitmarker = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_Headshot = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_DryFire = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_Equip = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_ReloadMagOut = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_ReloadMagIn = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_ReloadBolt = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_Footstep = nullptr;

	bool bAssetsInitialized = false;
	EGlasslineTeam Team = EGlasslineTeam::None;
	float Health = 100.0f;
	float MaxHealth = 100.0f;
	bool bAlive = true;
	bool bBenchmarkInvulnerable = false;
	bool bCarryingRelay = false;
	bool bIsADS = false;
	bool bIsSprinting = false;
	bool bWantsInteract = false;
	EGlasslineWeaponSlot ActiveSlot = EGlasslineWeaponSlot::Primary;
	EGlasslineWeaponId SelectedPrimaryWeaponId = EGlasslineWeaponId::VX79_Kestrel;
	FString DisplayName = TEXT("Operator");
	TWeakObjectPtr<AGlasslineRelaySite> ActiveInteractSite;

	// Animation & audio state tracking
	FString ActiveThirdPersonAnimName;
	FString ActiveFirstPersonAnimName;
	TWeakObjectPtr<UAnimSequence> Current3PLoopAnim;
	TWeakObjectPtr<UAnimSequence> Current1PLoopAnim;
	float OneShot1PRemaining = 0.0f;
	float MuzzleFlashRemaining = 0.0f;
	float HitFlinchRemaining = 0.0f;
	float FootstepTimer = 0.0f;
	int32 ReloadAudioStage = 0; // 0=idle, 1=started, 2=mag_out played, 3=mag_in played, 4=bolt played
	float MeshZOffsetCurrent = -88.0f;
};
