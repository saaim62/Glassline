#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineCombatContract.h"
#include "Contracts/GlasslineMatchContract.h"
#include "GlasslineHUDContract.generated.h"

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
	FGlasslineMatchSnapshot Match;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	bool bIsSpectating = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|HUD")
	FString SpectatedTeammateName;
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
