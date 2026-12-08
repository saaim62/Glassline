#include "Match/GlasslineGameMode.h"

#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslinePlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "UI/GlasslineHUD.h"

AGlasslineGameMode::AGlasslineGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = nullptr; // Managed explicitly per participant slot
	PlayerControllerClass = AGlasslinePlayerController::StaticClass();
	GameStateClass = AGlasslineGameState::StaticClass();
	HUDClass = AGlasslineHUD::StaticClass();

	// Phase 2a slice defaults: 2v2 (1 human + 3 bots)
	RulesConfig.TeamSize = 2;
	RulesConfig.PreparationSeconds = 3.0f;
	RulesConfig.LiveSeconds = 105.0f;
	RulesConfig.ActiveRelaySeconds = 35.0f;
	RulesConfig.IntermissionSeconds = 3.0f;
	RulesConfig.HalftimeSwapAfterRounds = 6;
	RulesConfig.RoundsToWin = 7;
}

void AGlasslineGameMode::ConfigureMatchForSlice(
	const FGlasslineMatchRulesConfig& InRulesConfig,
	bool bInBotOnlyMatch,
	EGlasslineDifficultyPreset InDifficulty,
	int32 InSeed,
	float InSiteActivationSeconds,
	float InSiteDisableSeconds)
{
	RulesConfig = InRulesConfig;
	bBotOnlyMatch = bInBotOnlyMatch;
	DifficultyPreset = InDifficulty;
	MatchSeed = InSeed;
	SiteActivationSeconds = FMath::Max(0.1f, InSiteActivationSeconds);
	SiteDisableSeconds = FMath::Max(0.1f, InSiteDisableSeconds);
}

void AGlasslineGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Skip AGameModeBase default pawn auto-spawn; ResetAndSetupRound assigns our GlasslineCharacter.
	(void)NewPlayer;
}

void AGlasslineGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	AGlasslineTerminalBuilder::EnsureExchangeGrayboxBuilt(World);
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->ConfigureSite(EGlasslineSiteId::Exchange, SiteActivationSeconds, SiteDisableSeconds);
		}
	}

	RestartFullMatch();
}

void AGlasslineGameMode::RestartFullMatch()
{
	RoundEvaluator.InitializeMatch(RulesConfig);
	LastObservedRoundNumber = RoundEvaluator.GetSnapshot().RoundNumber;
	bLastObservedSwapState = RoundEvaluator.GetSnapshot().bSidesSwapped;
	bPendingRelayActivation = false;
	bPendingRelayDisable = false;
	bMatchStarted = true;

	EnsureParticipantsSpawned();
	ResetAndSetupRound();
}

void AGlasslineGameMode::EnsureParticipantsSpawned()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const int32 TeamSize = FMath::Clamp(RulesConfig.TeamSize, 1, 5);
	const int32 TotalSlots = TeamSize * 2;
	if (Participants.Num() == TotalSlots)
	{
		return;
	}

	// Clean any old slots if team size changed
	for (FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Slot.Character)
		{
			Slot.Character->Destroy();
		}
		if (Slot.Controller && !Slot.bIsHuman)
		{
			Slot.Controller->Destroy();
		}
	}
	Participants.Reset();

	AGlasslinePlayerController* HumanPC = nullptr;
	if (!bBotOnlyMatch)
	{
		HumanPC = Cast<AGlasslinePlayerController>(World->GetFirstPlayerController());
	}

	const TArray<FTransform> RunnerSpawns = AGlasslineTerminalBuilder::GetRunnerSpawnTransforms();
	const TArray<FTransform> WardenSpawns = AGlasslineTerminalBuilder::GetWardenSpawnTransforms();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 SlotIdx = 0; SlotIdx < TotalSlots; ++SlotIdx)
	{
		const bool bRunner = (SlotIdx < TeamSize);
		const int32 TeamLocalIdx = bRunner ? SlotIdx : (SlotIdx - TeamSize);
		const EGlasslineTeam InitialTeam = bRunner ? EGlasslineTeam::Runners : EGlasslineTeam::Wardens;
		const FTransform SpawnXform = bRunner
			? RunnerSpawns[TeamLocalIdx % RunnerSpawns.Num()]
			: WardenSpawns[TeamLocalIdx % WardenSpawns.Num()];

		AGlasslineCharacter* Char = World->SpawnActor<AGlasslineCharacter>(AGlasslineCharacter::StaticClass(), SpawnXform, SpawnParams);
		AController* Ctrl = nullptr;
		bool bSlotHuman = false;
		FString Name;

		if (SlotIdx == 0 && HumanPC != nullptr)
		{
			Ctrl = HumanPC;
			bSlotHuman = true;
			Name = TEXT("Player");
		}
		else
		{
			AGlasslineBotController* BotCtrl = World->SpawnActor<AGlasslineBotController>(AGlasslineBotController::StaticClass(), SpawnXform, SpawnParams);
			if (BotCtrl)
			{
				BotCtrl->ConfigureBot(MatchSeed + SlotIdx * 97, DifficultyPreset, TeamLocalIdx);
			}
			Ctrl = BotCtrl;
			bSlotHuman = false;
			Name = FString::Printf(TEXT("%s_Bot_%d"), bRunner ? TEXT("Runner") : TEXT("Warden"), TeamLocalIdx + 1);
		}

		if (Ctrl && Char)
		{
			Ctrl->Possess(Char);
		}

		FGlasslineParticipantSlot Slot;
		Slot.Controller = Ctrl;
		Slot.Character = Char;
		Slot.CurrentTeam = InitialTeam;
		Slot.TeamSlotIndex = TeamLocalIdx;
		Slot.bIsHuman = bSlotHuman;
		Slot.DisplayName = Name;
		Participants.Add(Slot);
	}
}

void AGlasslineGameMode::ResetAndSetupRound()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	CleanupDroppedRelays();

	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		GS->ClearNoiseEvents();
		GS->SetActiveDroppedRelay(nullptr);
	}

	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->ResetSiteForRound();
		}
	}

	const TArray<FTransform> RunnerSpawns = AGlasslineTerminalBuilder::GetRunnerSpawnTransforms();
	const TArray<FTransform> WardenSpawns = AGlasslineTerminalBuilder::GetWardenSpawnTransforms();

	// Assign relay carrier to Runner slot index 0 (prefer bot carrier if human is slot 0, or slot 0)
	int32 RunnerCarrierSlot = INDEX_NONE;
	for (int32 i = 0; i < Participants.Num(); ++i)
	{
		if (Participants[i].CurrentTeam == EGlasslineTeam::Runners)
		{
			if (RunnerCarrierSlot == INDEX_NONE)
			{
				RunnerCarrierSlot = i;
			}
			if (!Participants[i].bIsHuman)
			{
				RunnerCarrierSlot = i;
				break;
			}
		}
	}

	int32 RunnerIndexCounter = 0;
	int32 WardenIndexCounter = 0;

	for (int32 i = 0; i < Participants.Num(); ++i)
	{
		FGlasslineParticipantSlot& Slot = Participants[i];
		if (!Slot.Character)
		{
			continue;
		}

		const bool bRunner = (Slot.CurrentTeam == EGlasslineTeam::Runners);
		const int32 SpawnIdx = bRunner ? (RunnerIndexCounter++) : (WardenIndexCounter++);
		const FTransform SpawnXform = bRunner
			? RunnerSpawns[SpawnIdx % RunnerSpawns.Num()]
			: WardenSpawns[SpawnIdx % WardenSpawns.Num()];
		const bool bCarry = (i == RunnerCarrierSlot);

		Slot.Character->ResetCharacterForRound(Slot.CurrentTeam, SpawnXform, bCarry, Slot.DisplayName);

		if (AGlasslinePlayerController* PC = Cast<AGlasslinePlayerController>(Slot.Controller))
		{
			PC->AssignRoundCharacter(Slot.Character);
		}
		else if (AGlasslineBotController* Bot = Cast<AGlasslineBotController>(Slot.Controller))
		{
			if (Bot->GetPawn() != Slot.Character)
			{
				Bot->Possess(Slot.Character);
			}
			Bot->ResetBotForRound(RoundEvaluator.GetSnapshot().RoundNumber, SpawnIdx, bCarry);
		}
	}

	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		GS->SetMatchStateData(RoundEvaluator.GetSnapshot(), RulesConfig);
	}
}

void AGlasslineGameMode::CleanupDroppedRelays()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AGlasslineDroppedRelay> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->Destroy();
		}
	}
}

void AGlasslineGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bMatchStarted)
	{
		return;
	}

	int32 AliveRunners = 0;
	int32 AliveWardens = 0;
	for (const FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Slot.Character && Slot.Character->IsCombatAlive())
		{
			if (Slot.CurrentTeam == EGlasslineTeam::Runners)
			{
				++AliveRunners;
			}
			else if (Slot.CurrentTeam == EGlasslineTeam::Wardens)
			{
				++AliveWardens;
			}
		}
	}

	FGlasslineTickEvents Events;
	Events.AliveRunners = AliveRunners;
	Events.AliveWardens = AliveWardens;
	Events.bRelayActivationCommitted = bPendingRelayActivation;
	Events.bRelayDisableCompleted = bPendingRelayDisable;
	Events.TargetSite = PendingSiteId;

	bPendingRelayActivation = false;
	bPendingRelayDisable = false;

	const FGlasslineMatchSnapshot Snapshot = RoundEvaluator.AdvanceTick(DeltaSeconds, Events);

	// Detect halftime swap transition and flip participant teams before resetting the new round
	if (Snapshot.bSidesSwapped && !bLastObservedSwapState)
	{
		bLastObservedSwapState = true;
		for (FGlasslineParticipantSlot& Slot : Participants)
		{
			Slot.CurrentTeam = FGlasslineTeamHelpers::GetOppositeTeam(Slot.CurrentTeam);
		}
	}

	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		FGlasslineMatchSnapshot Merged = Snapshot;
		if (GS->GetActiveDroppedRelay() != nullptr && Merged.Objective.RelayState == EGlasslineRelayState::Carried)
		{
			Merged.Objective.RelayState = EGlasslineRelayState::Dropped;
			Merged.Objective.RelayLocation = GS->GetActiveDroppedRelay()->GetActorLocation();
		}
		if (const UWorld* World = GetWorld())
		{
			for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
			{
				if (const AGlasslineRelaySite* Site = *It)
				{
					const FGlasslineObjectiveSnapshot SiteSnap = Site->GetObjectiveSnapshot();
					if (Site->HasActiveInteractor())
					{
						Merged.Objective.InteractionProgress = SiteSnap.InteractionProgress;
					}
				}
			}
		}
		GS->SetMatchStateData(Merged, RulesConfig);
	}

	if (Snapshot.RoundNumber != LastObservedRoundNumber)
	{
		LastObservedRoundNumber = Snapshot.RoundNumber;
		ResetAndSetupRound();
	}
}

void AGlasslineGameMode::NotifyCharacterEliminated(AGlasslineCharacter* Victim)
{
	if (!Victim || !Victim->IsCarryingRelay())
	{
		return;
	}

	Victim->SetCarryingRelay(false);
	const FGlasslineMatchSnapshot& Snap = RoundEvaluator.GetSnapshot();
	if (Snap.Phase != EGlasslineMatchPhase::Live)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector DropLoc(Victim->GetActorLocation().X, Victim->GetActorLocation().Y, 25.0f);
		AGlasslineDroppedRelay* Dropped = World->SpawnActor<AGlasslineDroppedRelay>(
			AGlasslineDroppedRelay::StaticClass(),
			DropLoc,
			FRotator::ZeroRotator,
			Params);
		if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
		{
			GS->SetActiveDroppedRelay(Dropped);
		}
	}
}

void AGlasslineGameMode::NotifyRelayActivated(AGlasslineRelaySite* Site, AGlasslineCharacter* Activator)
{
	(void)Activator;
	bPendingRelayActivation = true;
	PendingSiteId = Site ? Site->GetSiteId() : EGlasslineSiteId::Exchange;
}

void AGlasslineGameMode::NotifyRelayDisabled(AGlasslineRelaySite* Site, AGlasslineCharacter* Disabler)
{
	(void)Site;
	(void)Disabler;
	bPendingRelayDisable = true;
}

void AGlasslineGameMode::NotifyRelayRecovered(AActor* DroppedActor, AGlasslineCharacter* Recoverer)
{
	(void)DroppedActor;
	(void)Recoverer;
	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		GS->SetActiveDroppedRelay(nullptr);
	}
}
