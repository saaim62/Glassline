#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Contracts/GlasslineTypes.h"
#include "GlasslineObjectiveContract.generated.h"

UENUM(BlueprintType)
enum class EGlasslineRelayState : uint8
{
	Carried = 0,
	Dropped = 1,
	Activating = 2,
	Active = 3,
	Disabled = 4,
	Completed = 5
};

UENUM(BlueprintType)
enum class EGlasslineObjectiveAction : uint8
{
	None = 0,
	ActivateRelay = 1,
	DisableRelay = 2,
	RecoverDroppedRelay = 3
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineObjectiveSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Objective")
	EGlasslineRelayState RelayState = EGlasslineRelayState::Carried;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Objective")
	EGlasslineSiteId TargetSite = EGlasslineSiteId::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Objective")
	float InteractionProgress = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Objective")
	float RelayTimeRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Objective")
	FVector RelayLocation = FVector::ZeroVector;
};

UINTERFACE(MinimalAPI, BlueprintType)
class UGlasslineObjectiveInteractable : public UInterface
{
	GENERATED_BODY()
};

class GLASSLINE_API IGlasslineObjectiveInteractable
{
	GENERATED_BODY()

public:
	virtual EGlasslineObjectiveAction GetAvailableObjectiveAction(EGlasslineTeam RequestingTeam) const = 0;
	virtual bool BeginObjectiveInteraction(AActor* Interactor, EGlasslineTeam RequestingTeam) = 0;
	virtual void CancelObjectiveInteraction(AActor* Interactor) = 0;
	virtual FGlasslineObjectiveSnapshot GetObjectiveSnapshot() const = 0;
};
