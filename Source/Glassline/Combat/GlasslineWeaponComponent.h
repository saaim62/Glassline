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

	static FGlasslineWeaponDefinition MakeVX79KestrelRifle()
	{
		return FGlasslineWeaponDefinition();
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
