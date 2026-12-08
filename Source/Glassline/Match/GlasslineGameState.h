#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineMatchContract.h"
#include "GlasslineGameState.generated.h"

class AGlasslineDroppedRelay;

USTRUCT()
struct GLASSLINE_API FGlasslineNoiseEvent
{
	GENERATED_BODY()

	FVector Location = FVector::ZeroVector;
	float LoudnessRadius = 0.0f;
	EGlasslineTeam SourceTeam = EGlasslineTeam::None;
	FName Tag = NAME_None;
	double TimestampSeconds = 0.0;
};

/**
 * Authoritative local match state replicated/projected to HUD and AI observers.
 * Implements IGlasslineMatchStateProvider and buffers recent occluded sound events.
 */
UCLASS()
class GLASSLINE_API AGlasslineGameState : public AGameStateBase, public IGlasslineMatchStateProvider
{
	GENERATED_BODY()

public:
	//~ IGlasslineMatchStateProvider interface
	virtual FGlasslineMatchSnapshot GetMatchSnapshot() const override { return MatchSnapshot; }
	virtual FGlasslineMatchRulesConfig GetMatchRulesConfig() const override { return RulesConfig; }
	//~ End IGlasslineMatchStateProvider

	void SetMatchStateData(const FGlasslineMatchSnapshot& InSnapshot, const FGlasslineMatchRulesConfig& InConfig);

	void ReportNoiseEvent(const FVector& Location, float LoudnessRadius, EGlasslineTeam SourceTeam, FName Tag);
	TArray<FGlasslineNoiseEvent> QueryRecentNoises(double MaxAgeSeconds) const;
	void ClearNoiseEvents();

	void SetActiveDroppedRelay(AGlasslineDroppedRelay* InDroppedRelay);
	AGlasslineDroppedRelay* GetActiveDroppedRelay() const;

private:
	FGlasslineMatchSnapshot MatchSnapshot;
	FGlasslineMatchRulesConfig RulesConfig;
	TArray<FGlasslineNoiseEvent> NoiseEvents;
	TWeakObjectPtr<AGlasslineDroppedRelay> ActiveDroppedRelay;
};
