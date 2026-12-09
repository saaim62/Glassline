#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Contracts/GlasslineTypes.h"
#include "Contracts/GlasslineMatchContract.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "GlasslineGameMode.generated.h"

class AGlasslineCharacter;
class AGlasslineBotController;
class AGlasslineRelaySite;
class USoundBase;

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
	int32 Eliminations = 0;
	int32 Deaths = 0;
	int32 ObjectiveActions = 0;
};

/**
 * Authoritative local match controller for Glassline (2v2 slice in Phase 2a, scalable to 5v5).
 * Drives FGlasslineRoundEvaluator, clean round resets, dropped relay spawns, halftime swaps,
 * and optional CLI-driven packaged benchmark profiling & proof capture.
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

	void NotifyCharacterEliminated(
		AGlasslineCharacter* Victim,
		AActor* InstigatorActor = nullptr,
		FName WeaponId = NAME_None,
		bool bHeadshot = false);
	void NotifyRelayActivated(AGlasslineRelaySite* Site, AGlasslineCharacter* Activator);
	void NotifyRelayDisabled(AGlasslineRelaySite* Site, AGlasslineCharacter* Disabler);
	void NotifyRelayRecovered(AActor* DroppedActor, AGlasslineCharacter* Recoverer);

	void RestartFullMatch();
	void DeployMatchFromMenu(EGlasslineTeam PreferredHumanTeam, EGlasslineDifficultyPreset InDifficulty, EGlasslineWeaponId InPrimaryWeapon);
	void ReturnToMainMenu();
	void SetMatchDifficulty(EGlasslineDifficultyPreset InDifficulty);
	bool IsWaitingInMainMenu() const { return bWaitingInMainMenu; }
	EGlasslineDifficultyPreset GetDifficultyPreset() const { return DifficultyPreset; }

	const FGlasslineMatchSnapshot& GetCurrentMatchSnapshot() const { return RoundEvaluator.GetSnapshot(); }
	const TArray<FGlasslineParticipantSlot>& GetParticipantSlots() const { return Participants; }

protected:
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void EnsureParticipantsSpawned();
	void ResetAndSetupRound();
	void CleanupDroppedRelays();
	void PushScoreboardToGameState();
	void InitializeBenchmarkCLI();
	void HandleSettingsRoundtripCLI();
	void TickBenchmarkRoute(float DeltaSeconds);
	void WriteBenchmarkResultsAndExit();

	FGlasslineMatchRulesConfig RulesConfig;
	FGlasslineRoundEvaluator RoundEvaluator;
	TArray<FGlasslineParticipantSlot> Participants;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Sound_RelayAlert = nullptr;

	bool bMatchStarted = false;
	EGlasslineArena ActiveArena = EGlasslineArena::Terminal;
	bool bWaitingInMainMenu = false;
	bool bBotOnlyMatch = false;
	bool bSliceTestConfigured = false;
	EGlasslineTeam HumanInitialTeam = EGlasslineTeam::Runners;
	EGlasslineDifficultyPreset DifficultyPreset = EGlasslineDifficultyPreset::Standard;
	int32 MatchSeed = 1337;
	float SiteActivationSeconds = 3.0f;
	float SiteDisableSeconds = 4.0f;

	int32 LastObservedRoundNumber = 0;
	bool bLastObservedSwapState = false;
	bool bPendingRelayActivation = false;
	bool bPendingRelayDisable = false;
	EGlasslineSiteId PendingSiteId = EGlasslineSiteId::Exchange;

	// Optional CLI Benchmark & Proof Capture state (dormant in normal play)
	bool bBenchmarkActive = false;
	bool bBenchmarkPresetSpecified = false;
	bool bBenchmark5v5Release = false;
	EGlasslineGraphicsPreset RequestedPreset = EGlasslineGraphicsPreset::Performance;
	FString BenchmarkOutJsonPath;
	FString BenchmarkCaptureDir;
	FString BenchmarkReleaseCaptureDir;
	FString BenchmarkVideoFramesDir;
	float BenchmarkElapsed = 0.0f;
	float BenchmarkWarmupSeconds = 8.0f;
	float BenchmarkMeasureSeconds = 24.0f;
	bool bBenchmarkAppliedRes = false;
	bool bCapturedEntrance = false;
	bool bCapturedBot = false;
	bool bCapturedReload = false;
	bool bReleaseCaptured1 = false;
	bool bReleaseCaptured2 = false;
	bool bReleaseCaptured3 = false;
	bool bReleaseCaptured4 = false;
	bool bReleaseCaptured5 = false;
	bool bTriggeredADS = false;
	int32 BenchmarkShotsFired = 0;
	bool bTriggeredReload = false;
	bool bBenchmarkWritten = false;
	float VideoFrameAccumulator = 0.0f;
	int32 VideoFrameCounter = 0;
	TArray<float> RecordedFrameTimesMs;
};
