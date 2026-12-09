#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineObjectiveContract.h"
#include "GlasslineMatchContract.generated.h"

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineMatchRulesConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	float PreparationSeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	float LiveSeconds = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	float ActiveRelaySeconds = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	float IntermissionSeconds = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	int32 HalftimeSwapAfterRounds = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	int32 RoundsToWin = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Rules")
	int32 TeamSize = 5;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineTickEvents
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Rules")
	bool bRelayTimerCompleted = false;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Rules")
	bool bRelayDisableCompleted = false;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Rules")
	bool bRelayActivationCommitted = false;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Rules")
	int32 AliveRunners = 5;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Rules")
	int32 AliveWardens = 5;

	UPROPERTY(BlueprintReadWrite, Category = "Glassline|Rules")
	EGlasslineSiteId TargetSite = EGlasslineSiteId::None;
};

USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineMatchSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	EGlasslineMatchPhase Phase = EGlasslineMatchPhase::WaitingToStart;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	int32 RoundNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	int32 CompletedRounds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	int32 RunnerScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	int32 WardenScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	float PhaseTimeRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	bool bSidesSwapped = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	EGlasslineTeam LastRoundWinner = EGlasslineTeam::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	EGlasslineRoundWinReason LastRoundWinReason = EGlasslineRoundWinReason::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	EGlasslineTeam MatchWinner = EGlasslineTeam::None;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Match")
	FGlasslineObjectiveSnapshot Objective;
};

/**
 * Pure deterministic evaluator for Glassline round state transitions,
 * halftime side swap (at 6 completed rounds), sudden-death Round 13 (at 6-6),
 * and 5-tier same-tick event precedence.
 */
class GLASSLINE_API FGlasslineRoundEvaluator
{
public:
	void InitializeMatch(const FGlasslineMatchRulesConfig& InConfig);
	void StartNextRound();
	FGlasslineMatchSnapshot AdvanceTick(float DeltaSeconds, const FGlasslineTickEvents& Events);

	const FGlasslineMatchSnapshot& GetSnapshot() const { return Snapshot; }
	const FGlasslineMatchRulesConfig& GetConfig() const { return RulesConfig; }

private:
	void AwardRoundWin(EGlasslineTeam Winner, EGlasslineRoundWinReason Reason);

	FGlasslineMatchRulesConfig RulesConfig;
	FGlasslineMatchSnapshot Snapshot;
};

UINTERFACE(MinimalAPI, BlueprintType)
class UGlasslineMatchStateProvider : public UInterface
{
	GENERATED_BODY()
};

class GLASSLINE_API IGlasslineMatchStateProvider
{
	GENERATED_BODY()

public:
	virtual FGlasslineMatchSnapshot GetMatchSnapshot() const = 0;
	virtual FGlasslineMatchRulesConfig GetMatchRulesConfig() const = 0;
};

UINTERFACE(MinimalAPI, BlueprintType)
class UGlasslineTacticalMapQuery : public UInterface
{
	GENERATED_BODY()
};

class GLASSLINE_API IGlasslineTacticalMapQuery
{
	GENERATED_BODY()

public:
	virtual TArray<EGlasslineSiteId> GetActiveObjectiveSites() const = 0;
	virtual FVector GetObjectiveSiteWorldLocation(EGlasslineSiteId SiteId) const = 0;
	virtual TArray<FVector> GetTacticalApproachWaypoints(EGlasslineSiteId SiteId, EGlasslineTeam Team, int32 EntranceIndex) const = 0;
};
