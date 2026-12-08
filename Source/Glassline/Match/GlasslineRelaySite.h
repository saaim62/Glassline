#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineObjectiveContract.h"
#include "GlasslineRelaySite.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Dropped relay pickup spawned when a Runner carrier is eliminated pre-activation.
 */
UCLASS()
class GLASSLINE_API AGlasslineDroppedRelay : public AActor
{
	GENERATED_BODY()

public:
	AGlasslineDroppedRelay();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Glassline|Objective")
	TObjectPtr<UStaticMeshComponent> CaseMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Glassline|Objective")
	TObjectPtr<UPointLightComponent> BeaconLight = nullptr;

	float PickupRadius = 190.0f;
};

/**
 * Interactive Relay site actor (Site A: Exchange in Phase 2a).
 * Implements IGlasslineObjectiveInteractable with magenta objective lighting.
 */
UCLASS()
class GLASSLINE_API AGlasslineRelaySite : public AActor, public IGlasslineObjectiveInteractable
{
	GENERATED_BODY()

public:
	AGlasslineRelaySite();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	//~ IGlasslineObjectiveInteractable interface
	virtual EGlasslineObjectiveAction GetAvailableObjectiveAction(EGlasslineTeam RequestingTeam) const override;
	virtual bool BeginObjectiveInteraction(AActor* Interactor, EGlasslineTeam RequestingTeam) override;
	virtual void CancelObjectiveInteraction(AActor* Interactor) override;
	virtual FGlasslineObjectiveSnapshot GetObjectiveSnapshot() const override;
	//~ End IGlasslineObjectiveInteractable

	void ConfigureSite(EGlasslineSiteId InSiteId, float InActivationSeconds, float InDisableSeconds);
	void ResetSiteForRound();

	EGlasslineSiteId GetSiteId() const { return SiteId; }
	float GetInteractionRadius() const { return InteractionRadius; }
	bool HasActiveInteractor() const { return ActiveInteractor.IsValid(); }

private:
	UPROPERTY(VisibleAnywhere, Category = "Glassline|Objective")
	TObjectPtr<UStaticMeshComponent> PedestalMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Glassline|Objective")
	TObjectPtr<UStaticMeshComponent> CoreBeaconMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Glassline|Objective")
	TObjectPtr<UPointLightComponent> MagentaSiteLight = nullptr;

	UPROPERTY(EditAnywhere, Category = "Glassline|Objective")
	EGlasslineSiteId SiteId = EGlasslineSiteId::Exchange;

	UPROPERTY(EditAnywhere, Category = "Glassline|Objective")
	float ActivationChannelSeconds = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Glassline|Objective")
	float DisableChannelSeconds = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Glassline|Objective")
	float InteractionRadius = 280.0f;

	EGlasslineRelayState LocalRelayState = EGlasslineRelayState::Carried;
	TWeakObjectPtr<AActor> ActiveInteractor;
	EGlasslineTeam InteractingTeam = EGlasslineTeam::None;
	float ChannelElapsed = 0.0f;
	float NoiseEmitAccumulator = 0.0f;
};
