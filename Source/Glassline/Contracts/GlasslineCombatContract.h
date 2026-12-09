#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Contracts/GlasslineTypes.h"
#include "GlasslineCombatContract.generated.h"

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineDamageSpec
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	float BaseDamage = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	bool bHeadshot = false;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	EGlasslineTeam InstigatorTeam = EGlasslineTeam::None;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	FVector HitLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	FVector ShotDirection = FVector::ForwardVector;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	TObjectPtr<AActor> InstigatorActor = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Combat")
	FName WeaponId = NAME_None;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineDamageResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	float AppliedDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	float RemainingHealth = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	bool bEliminated = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	bool bRejectedFriendlyFire = false;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineWeaponAmmoState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	FName WeaponId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	EGlasslineWeaponSlot Slot = EGlasslineWeaponSlot::Primary;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	int32 MagazineAmmo = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	int32 MagazineCapacity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	int32 ReserveAmmo = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Combat")
	bool bReloading = false;
};

UINTERFACE(MinimalAPI, BlueprintType)
class UGlasslineDamageable : public UInterface
{
	GENERATED_BODY()
};

class GLASSLINE_API IGlasslineDamageable
{
	GENERATED_BODY()

public:
	virtual EGlasslineTeam GetCombatTeam() const = 0;
	virtual bool IsCombatAlive() const = 0;
	virtual FGlasslineDamageResult ApplyGlasslineDamage(const FGlasslineDamageSpec& Spec) = 0;
};
