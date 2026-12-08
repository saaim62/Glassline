#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineMatchContract.h"
#include "GlasslineGameMode.generated.h"

class AGlasslineCharacter;
class AGlasslineBotController;
class AGlasslineRelaySite;

USTRUCT()
struct GLASSLINE_API FGlasslineParticipantSlot
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AController> Controller = nullptr;

	UPROPERTY()
	TObjectPtr<AGlasslineCharacter> Character = nullptr;

	EGlasslineTeam CurrentTeam = EGlasslineTeam::None;
	int32 TeamSlotIndex = 0;
	bool bIsHuman = false;
	FString DisplayName;
};

/**
 * Authoritative local match controller for Glassline (2v2 slice in Phase 2a, scalable to 5v5).
 * Drives FGlasslineRoundEvaluator, clean round resets, dropped relay spawns, and halftime swaps.
 */
UCLASS()
class GLASSLINE_API AGlasslineGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGlasslineGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Overrides rules/mode settings prior to StartPlay (used by tests and match setup). */
	void ConfigureMatchForSlice(
		const FGlasslineMatchRulesConfig& InRulesConfig,
		bool bInBotOnlyMatch,
		EGlasslineDifficultyPreset InDifficulty,
		int32 InSeed,
		float InSiteActivationSeconds = 3.0f,
		float InSiteDisableSeconds = 4.0f);

	void NotifyCharacterEliminated(AGlasslineCharacter* Victim);
	void NotifyRelayActivated(AGlasslineRelaySite* Site, AGlasslineCharacter* Activator);
	void NotifyRelayDisabled(AGlasslineRelaySite* Site, AGlasslineCharacter* Disabler);
	void NotifyRelayRecovered(AActor* DroppedActor, AGlasslineCharacter* Recoverer);

	void RestartFullMatch();

	const FGlasslineMatchSnapshot& GetCurrentMatchSnapshot() const { return RoundEvaluator.GetSnapshot(); }
	const TArray<FGlasslineParticipantSlot>& GetParticipantSlots() const { return Participants; }

protected:
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void EnsureParticipantsSpawned();
	void ResetAndSetupRound();
	void CleanupDroppedRelays();

	FGlasslineMatchRulesConfig RulesConfig;
	FGlasslineRoundEvaluator RoundEvaluator;
	TArray<FGlasslineParticipantSlot> Participants;

	bool bMatchStarted = false;
	bool bBotOnlyMatch = false;
	EGlasslineDifficultyPreset DifficultyPreset = EGlasslineDifficultyPreset::Standard;
	int32 MatchSeed = 1337;
	float SiteActivationSeconds = 3.0f;
	float SiteDisableSeconds = 4.0f;

	int32 LastObservedRoundNumber = 0;
	bool bLastObservedSwapState = false;
	bool bPendingRelayActivation = false;
	bool bPendingRelayDisable = false;
	EGlasslineSiteId PendingSiteId = EGlasslineSiteId::Exchange;
};
