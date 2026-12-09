#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Contracts/GlasslineHUDContract.h"
#include "Contracts/GlasslineMatchContract.h"
#include "Contracts/GlasslineTypes.h"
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
class GLASSLINE_API AGlasslineGameState : public AGameStateBase, public IGlasslineMatchStateProvider, public IGlasslineTacticalMapQuery
{
	GENERATED_BODY()

public:
	//~ IGlasslineMatchStateProvider interface
	virtual FGlasslineMatchSnapshot GetMatchSnapshot() const override { return MatchSnapshot; }
	virtual FGlasslineMatchRulesConfig GetMatchRulesConfig() const override { return RulesConfig; }
	//~ End IGlasslineMatchStateProvider

	void SetArena(EGlasslineArena InArena) { Arena = InArena; }
	EGlasslineArena GetArena() const { return Arena; }

	//~ IGlasslineTacticalMapQuery interface
	virtual TArray<EGlasslineSiteId> GetActiveObjectiveSites() const override;
	virtual FVector GetObjectiveSiteWorldLocation(EGlasslineSiteId SiteId) const override;
	virtual TArray<FVector> GetTacticalApproachWaypoints(EGlasslineSiteId SiteId, EGlasslineTeam Team, int32 EntranceIndex) const override;
	//~ End IGlasslineTacticalMapQuery

	void SetMatchStateData(const FGlasslineMatchSnapshot& InSnapshot, const FGlasslineMatchRulesConfig& InConfig);

	void PushKillfeedEntry(const FGlasslineKillfeedEntry& Entry);
	void TickKillfeed(float DeltaSeconds);
	void SetScoreboardRows(const TArray<FGlasslineScoreboardRow>& InRows);
	const TArray<FGlasslineKillfeedEntry>& GetKillfeed() const { return KillfeedEntries; }
	const TArray<FGlasslineScoreboardRow>& GetScoreboardRows() const { return ScoreboardRows; }
	void ClearKillfeed() { KillfeedEntries.Reset(); }

	void ReportNoiseEvent(const FVector& Location, float LoudnessRadius, EGlasslineTeam SourceTeam, FName Tag);
	TArray<FGlasslineNoiseEvent> QueryRecentNoises(double MaxAgeSeconds) const;
	void ClearNoiseEvents();

	void SetActiveDroppedRelay(AGlasslineDroppedRelay* InDroppedRelay);
	AGlasslineDroppedRelay* GetActiveDroppedRelay() const;

private:
	EGlasslineArena Arena = EGlasslineArena::Terminal;
	FGlasslineMatchSnapshot MatchSnapshot;
	FGlasslineMatchRulesConfig RulesConfig;
	TArray<FGlasslineNoiseEvent> NoiseEvents;
	TArray<FGlasslineKillfeedEntry> KillfeedEntries;
	TArray<FGlasslineScoreboardRow> ScoreboardRows;
	TWeakObjectPtr<AGlasslineDroppedRelay> ActiveDroppedRelay;
};
