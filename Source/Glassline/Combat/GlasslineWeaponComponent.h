#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineCombatContract.h"
#include "GlasslineWeaponComponent.generated.h"

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineWeaponDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	FName WeaponId = FName(TEXT("VX79_Kestrel"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	EGlasslineWeaponId WeaponEnumId = EGlasslineWeaponId::VX79_Kestrel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	FString DisplayName = TEXT("VX-79 Kestrel");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	EGlasslineWeaponSlot Slot = EGlasslineWeaponSlot::Primary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	int32 MagazineCapacity = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	int32 InitialReserveAmmo = 90;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float FireIntervalSeconds = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float BaseDamage = 34.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float HeadshotMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float MaxRangeCm = 12000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float ReloadDurationSeconds = 2.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float HipSpreadDegrees = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float ADSSpreadDegrees = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float StrafeSpreadBonusDegrees = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float SprintOrAirSpreadDegrees = 3.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float HipFOV = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float ADSFOV = 68.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float VerticalRecoilKick = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float HorizontalRecoilKick = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float RecoilRecoveryRate = 7.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Weapon")
	float MoveSpeedMultiplier = 1.0f;

	static FGlasslineWeaponDefinition MakeVX79KestrelRifle()
	{
		return FGlasslineWeaponDefinition();
	}

	static FGlasslineWeaponDefinition MakeKP9ViperSMG()
	{
		FGlasslineWeaponDefinition Def;
		Def.WeaponId = FName(TEXT("KP9_Viper"));
		Def.WeaponEnumId = EGlasslineWeaponId::KP9_Viper;
		Def.DisplayName = TEXT("KP-9 Viper");
		Def.Slot = EGlasslineWeaponSlot::Primary;
		Def.MagazineCapacity = 36;
		Def.InitialReserveAmmo = 108;
		Def.FireIntervalSeconds = 0.068f;
		Def.BaseDamage = 24.0f;
		Def.HeadshotMultiplier = 1.75f;
		Def.MaxRangeCm = 9000.0f;
		Def.ReloadDurationSeconds = 1.65f;
		Def.HipSpreadDegrees = 0.72f;
		Def.ADSSpreadDegrees = 0.30f;
		Def.StrafeSpreadBonusDegrees = 0.42f;
		Def.SprintOrAirSpreadDegrees = 2.4f;
		Def.HipFOV = 90.0f;
		Def.ADSFOV = 76.0f;
		Def.VerticalRecoilKick = 0.38f;
		Def.HorizontalRecoilKick = 0.24f;
		Def.RecoilRecoveryRate = 9.0f;
		Def.MoveSpeedMultiplier = 1.05f;
		return Def;
	}

	static FGlasslineWeaponDefinition MakeS4TalonSidearm()
	{
		FGlasslineWeaponDefinition Def;
		Def.WeaponId = FName(TEXT("S4_Talon"));
		Def.WeaponEnumId = EGlasslineWeaponId::S4_Talon;
		Def.DisplayName = TEXT("S-4 Talon");
		Def.Slot = EGlasslineWeaponSlot::Sidearm;
		Def.MagazineCapacity = 15;
		Def.InitialReserveAmmo = 60;
		Def.FireIntervalSeconds = 0.16f;
		Def.BaseDamage = 38.0f;
		Def.HeadshotMultiplier = 2.15f;
		Def.MaxRangeCm = 9500.0f;
		Def.ReloadDurationSeconds = 1.35f;
		Def.HipSpreadDegrees = 0.62f;
		Def.ADSSpreadDegrees = 0.22f;
		Def.StrafeSpreadBonusDegrees = 0.38f;
		Def.SprintOrAirSpreadDegrees = 2.1f;
		Def.HipFOV = 90.0f;
		Def.ADSFOV = 78.0f;
		Def.VerticalRecoilKick = 0.62f;
		Def.HorizontalRecoilKick = 0.12f;
		Def.RecoilRecoveryRate = 8.5f;
		Def.MoveSpeedMultiplier = 1.08f;
		return Def;
	}

	static FGlasslineWeaponDefinition MakeForWeaponId(EGlasslineWeaponId Id)
	{
		switch (Id)
		{
		case EGlasslineWeaponId::KP9_Viper:
			return MakeKP9ViperSMG();
		case EGlasslineWeaponId::S4_Talon:
			return MakeS4TalonSidearm();
		case EGlasslineWeaponId::VX79_Kestrel:
		default:
			return MakeVX79KestrelRifle();
		}
	}
};

/**
 * Shared authoritative weapon component used by both the player character and bots.
 * Enforces deterministic spread/recoil, single authoritative reload commit, and clean cancellation.
 */
UCLASS(ClassGroup = (Glassline), meta = (BlueprintSpawnableComponent))
class GLASSLINE_API UGlasslineWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGlasslineWeaponComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Glassline|Weapon")
	void ConfigureWeapon(const FGlasslineWeaponDefinition& InDef);

	UFUNCTION(BlueprintCallable, Category = "Glassline|Weapon")
	void ResetForRound();

	/** Attempts to fire one shot using the shared hitscan + damage contract. */
	bool FireShot(
		const FVector& MuzzleLocation,
		const FRotator& AimRotation,
		bool bIsADS,
		float PlanarSpeed,
		bool bIsFalling,
		bool bIsSprinting,
		FRandomStream* OptionalRng = nullptr,
		FHitResult* OutHit = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Glassline|Weapon")
	bool StartReload();

	/** Cancels an active reload immediately, preserving existing magazine and reserve counts. */
	UFUNCTION(BlueprintCallable, Category = "Glassline|Weapon")
	void CancelReload();

	UFUNCTION(BlueprintPure, Category = "Glassline|Weapon")
	FGlasslineWeaponAmmoState GetAmmoState() const;

	UFUNCTION(BlueprintPure, Category = "Glassline|Weapon")
	const FGlasslineWeaponDefinition& GetDefinition() const { return WeaponDef; }

	UFUNCTION(BlueprintPure, Category = "Glassline|Weapon")
	float GetReloadProgress() const;

	UFUNCTION(BlueprintPure, Category = "Glassline|Weapon")
	FVector2D GetRecoilOffset() const { return CurrentRecoilOffset; }

	UFUNCTION(BlueprintPure, Category = "Glassline|Weapon")
	bool DidLastTriggerDryFire() const { return bLastTriggerDryFired; }

	UFUNCTION(BlueprintPure, Category = "Glassline|Weapon")
	float ComputeCurrentSpreadDegrees(bool bIsADS, float PlanarSpeed, bool bIsFalling, bool bIsSprinting) const;

private:
	void CommitReload();

	UPROPERTY(EditAnywhere, Category = "Glassline|Weapon")
	FGlasslineWeaponDefinition WeaponDef;

	int32 MagazineAmmo = 30;
	int32 ReserveAmmo = 90;
	bool bIsReloading = false;
	float ReloadElapsed = 0.0f;
	float CooldownRemaining = 0.0f;
	int32 ConsecutiveShots = 0;
	FVector2D CurrentRecoilOffset = FVector2D::ZeroVector;
	bool bLastTriggerDryFired = false;
};
