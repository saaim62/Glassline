#include "Match/GlasslineGameMode.h"

#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslinePlayerController.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UI/GlasslineHUD.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGlasslineBenchmark, Log, All);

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

void AGlasslineGameMode::InitializeBenchmarkCLI()
{
	FString PresetStr;
	if (FParse::Value(FCommandLine::Get(), TEXT("GlasslinePreset="), PresetStr))
	{
		bBenchmarkPresetSpecified = true;
		if (PresetStr.Equals(TEXT("Visual"), ESearchCase::IgnoreCase))
		{
			RequestedPreset = EGlasslineGraphicsPreset::Visual;
		}
		else if (PresetStr.Equals(TEXT("VisualHWRT"), ESearchCase::IgnoreCase))
		{
			RequestedPreset = EGlasslineGraphicsPreset::VisualHardwareLumen;
		}
		else
		{
			RequestedPreset = EGlasslineGraphicsPreset::Performance;
		}
	}

	if (FParse::Value(FCommandLine::Get(), TEXT("GlasslineBenchmarkOut="), BenchmarkOutJsonPath))
	{
		bBenchmarkActive = true;
		RulesConfig.TeamSize = 2;
		RulesConfig.PreparationSeconds = 0.5f;
		RulesConfig.LiveSeconds = 180.0f;
		RulesConfig.ActiveRelaySeconds = 35.0f;
		RulesConfig.IntermissionSeconds = 5.0f;
		bBotOnlyMatch = false;

		FParse::Value(FCommandLine::Get(), TEXT("GlasslineCaptureDir="), BenchmarkCaptureDir);
		FParse::Value(FCommandLine::Get(), TEXT("GlasslineVideoFramesDir="), BenchmarkVideoFramesDir);
	}

	if (bBenchmarkPresetSpecified)
	{
		UGlasslineGraphicsPresetLibrary::ApplyPreset(RequestedPreset, bBenchmarkActive);
	}
}

void AGlasslineGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	InitializeBenchmarkCLI();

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

	if (bBenchmarkActive)
	{
		TickBenchmarkRoute(DeltaSeconds);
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

void AGlasslineGameMode::TickBenchmarkRoute(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || bBenchmarkWritten)
	{
		return;
	}

	if (!bBenchmarkAppliedRes && GEngine)
	{
		bBenchmarkAppliedRes = true;
		GEngine->Exec(World, TEXT("r.SetRes 1920x1080w"));
		if (bBenchmarkPresetSpecified)
		{
			UGlasslineGraphicsPresetLibrary::ApplyPreset(RequestedPreset, true);
		}
	}

	AGlasslinePlayerController* HumanPC = nullptr;
	AGlasslineCharacter* HumanChar = nullptr;
	AGlasslineCharacter* ShowcaseWarden = nullptr;

	for (const FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Slot.bIsHuman)
		{
			HumanPC = Cast<AGlasslinePlayerController>(Slot.Controller);
			HumanChar = Slot.Character;
		}
		else if (Slot.CurrentTeam == EGlasslineTeam::Wardens && !ShowcaseWarden)
		{
			ShowcaseWarden = Slot.Character;
		}
	}

	if (!HumanPC || !HumanChar)
	{
		return;
	}

	// Ensure bots never accidentally kill the showcase participant mid-capture
	for (const FGlasslineParticipantSlot& Slot : Participants)
	{
		if (AGlasslineBotController* Bot = Cast<AGlasslineBotController>(Slot.Controller))
		{
			Bot->SetCombatEnabledForTest(false);
		}
	}

	BenchmarkElapsed += DeltaSeconds;
	const float RouteTime = BenchmarkElapsed - BenchmarkWarmupSeconds;

	if (RouteTime < 0.0f)
	{
		// Warmup phase in Street Market entrance so Lumen surface cache, Metal PSOs, & bots settle
		const float Alpha = FMath::Clamp(BenchmarkElapsed / BenchmarkWarmupSeconds, 0.0f, 1.0f);
		const FVector Loc = FMath::Lerp(FVector(-1850.0f, -1240.0f, 92.0f), FVector(-1720.0f, -1200.0f, 92.0f), Alpha);
		const FVector LookAt(-250.0f, -960.0f, 165.0f);
		const FRotator Rot = (LookAt - (Loc + FVector(0.0f, 0.0f, 64.0f))).Rotation();
		HumanChar->SetActorLocationAndRotation(Loc, FRotator(0.0f, Rot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		HumanPC->SetControlRotation(Rot);
		return;
	}

	// Recorded measurement window
	if (RouteTime < BenchmarkMeasureSeconds)
	{
		RecordedFrameTimesMs.Add(DeltaSeconds * 1000.0f);
	}

	FVector PlayerPos(-1720.0f, -1200.0f, 92.0f);
	FVector LookTarget(-250.0f, -960.0f, 165.0f);

	if (RouteTime < 6.0f)
	{
		const float T = RouteTime / 6.0f;
		PlayerPos = FMath::Lerp(FVector(-1720.0f, -1200.0f, 92.0f), FVector(-920.0f, -1080.0f, 92.0f), T);
		LookTarget = FMath::Lerp(FVector(-650.0f, -1350.0f, 145.0f), FVector(-250.0f, -960.0f, 175.0f), T);
	}
	else if (RouteTime < 12.0f)
	{
		const float T = (RouteTime - 6.0f) / 6.0f;
		PlayerPos = FMath::Lerp(FVector(-920.0f, -1080.0f, 92.0f), FVector(260.0f, -260.0f, 92.0f), T);
		LookTarget = FMath::Lerp(FVector(-250.0f, -960.0f, 165.0f), FVector(650.0f, -40.0f, 120.0f), T);
	}
	else if (RouteTime < 18.0f)
	{
		const float T = (RouteTime - 12.0f) / 6.0f;
		PlayerPos = FMath::Lerp(FVector(260.0f, -260.0f, 92.0f), FVector(380.0f, -150.0f, 92.0f), T);

		// Drive ShowcaseWarden visibly through mixed amber/cyan/magenta lighting in Exchange
		if (ShowcaseWarden && ShowcaseWarden->IsCombatAlive())
		{
			if (AGlasslineBotController* WBot = Cast<AGlasslineBotController>(ShowcaseWarden->GetController()))
			{
				WBot->SetActorTickEnabled(false);
			}
			const FVector BotStart(560.0f, -240.0f, 92.0f);
			const FVector BotEnd(620.0f, 120.0f, 92.0f);
			const FVector BotPos = FMath::Lerp(BotStart, BotEnd, T);
			const FRotator BotRot = (PlayerPos - BotPos).Rotation();
			ShowcaseWarden->SetActorLocationAndRotation(BotPos, FRotator(0.0f, BotRot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			if (ShowcaseWarden->GetCharacterMovement())
			{
				ShowcaseWarden->GetCharacterMovement()->Velocity = (BotEnd - BotStart) / 6.0f;
			}
			ShowcaseWarden->BeginADS();
			LookTarget = BotPos + FVector(0.0f, 0.0f, 45.0f);
		}
		else
		{
			LookTarget = FVector(650.0f, -60.0f, 130.0f);
		}
	}
	else
	{
		const float T = FMath::Clamp((RouteTime - 18.0f) / 6.0f, 0.0f, 1.0f);
		PlayerPos = FMath::Lerp(FVector(380.0f, -150.0f, 92.0f), FVector(460.0f, 120.0f, 92.0f), T);
		LookTarget = FVector(750.0f, 0.0f, 105.0f);

		if (RouteTime >= 18.2f && !bTriggeredADS)
		{
			bTriggeredADS = true;
			HumanChar->BeginADS();
		}
		if (RouteTime >= 18.4f && RouteTime < 19.0f && BenchmarkShotsFired < 3)
		{
			if (HumanChar->FireWeaponOnce())
			{
				++BenchmarkShotsFired;
			}
		}
		if (RouteTime >= 19.05f && !bTriggeredReload)
		{
			bTriggeredReload = true;
			HumanChar->EndADS();
			HumanChar->StartWeaponReload();
		}
	}

	const FRotator AimRot = (LookTarget - (PlayerPos + FVector(0.0f, 0.0f, 64.0f))).Rotation();
	HumanChar->SetActorLocationAndRotation(PlayerPos, FRotator(0.0f, AimRot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	HumanPC->SetControlRotation(AimRot);

	// Optional Proof Screenshots (kept completely off during pure profiling runs)
	bool bRequestedProofShot = false;
	if (!BenchmarkCaptureDir.IsEmpty())
	{
		if (!bCapturedEntrance && RouteTime >= 1.2f)
		{
			bCapturedEntrance = true;
			bRequestedProofShot = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkCaptureDir / TEXT("01_StreetMarket_Entrance.png"), true, false);
		}
		if (!bCapturedBot && RouteTime >= 13.6f)
		{
			bCapturedBot = true;
			bRequestedProofShot = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkCaptureDir / TEXT("02_MovingBot_MixedLight.png"), true, false);
		}
		if (!bCapturedReload && RouteTime >= 19.85f)
		{
			bCapturedReload = true;
			bRequestedProofShot = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkCaptureDir / TEXT("03_Rifle_Reload_FP.png"), true, false);
		}
	}

	if (!bRequestedProofShot && !BenchmarkVideoFramesDir.IsEmpty() && RouteTime >= 11.5f && RouteTime <= 21.5f)
	{
		VideoFrameAccumulator += DeltaSeconds;
		if (VideoFrameAccumulator >= 0.10f)
		{
			VideoFrameAccumulator = 0.0f;
			const FString FramePath = BenchmarkVideoFramesDir / FString::Printf(TEXT("frame_%04d.png"), VideoFrameCounter++);
			FScreenshotRequest::RequestScreenshot(FramePath, false, false);
		}
	}

	if (RouteTime >= BenchmarkMeasureSeconds)
	{
		WriteBenchmarkResultsAndExit();
	}
}

void AGlasslineGameMode::WriteBenchmarkResultsAndExit()
{
	if (bBenchmarkWritten)
	{
		return;
	}
	bBenchmarkWritten = true;

	if (RecordedFrameTimesMs.Num() == 0)
	{
		RecordedFrameTimesMs.Add(16.6667f);
	}

	TArray<float> Sorted = RecordedFrameTimesMs;
	Sorted.Sort();

	const int32 N = Sorted.Num();
	const float MedianMs = Sorted[N / 2];
	const int32 P95Idx = FMath::Clamp(FMath::FloorToInt(static_cast<float>(N - 1) * 0.95f), 0, N - 1);
	const float P95Ms = Sorted[P95Idx];
	const float MinMs = Sorted[0];
	const float MaxMs = Sorted[N - 1];

	double SumMs = 0.0;
	for (float Ft : RecordedFrameTimesMs)
	{
		SumMs += Ft;
	}
	const float MeanMs = static_cast<float>(SumMs / static_cast<double>(N));
	const float MedianFPS = (MedianMs > KINDA_SMALL_NUMBER) ? (1000.0f / MedianMs) : 0.0f;
	const float MeanFPS = (MeanMs > KINDA_SMALL_NUMBER) ? (1000.0f / MeanMs) : 0.0f;

	const FGlasslineRenderingDiagnostics Diag = UGlasslineGraphicsPresetLibrary::CollectRenderingDiagnostics();

	UE_LOG(LogGlasslineBenchmark, Display,
		TEXT("GLASSLINE_BENCHMARK_RESULT | %s | Samples=%d | MedianFPS=%.2f | MedianMs=%.3f | MeanFPS=%.2f | P95Ms=%.3f | MinMs=%.3f | MaxMs=%.3f"),
		*Diag.ToDiagnosticSummary(), N, MedianFPS, MedianMs, MeanFPS, P95Ms, MinMs, MaxMs);

	const FString OutDir = FPaths::GetPath(BenchmarkOutJsonPath);
	IFileManager::Get().MakeDirectory(*OutDir, true);

	const FString JsonText = FString::Printf(
		TEXT("{\n")
		TEXT("  \"scope\": \"2v2_Exchange_Visual_Benchmark\",\n")
		TEXT("  \"preset\": \"%s\",\n")
		TEXT("  \"outputResolution\": \"%dx%d\",\n")
		TEXT("  \"screenPercentage\": %.2f,\n")
		TEXT("  \"dynamicGlobalIlluminationMethod\": %d,\n")
		TEXT("  \"reflectionMethod\": %d,\n")
		TEXT("  \"lumenHardwareRayTracingCVar\": %d,\n")
		TEXT("  \"rayTracingCVar\": %d,\n")
		TEXT("  \"rhiSupportsRayTracing\": %s,\n")
		TEXT("  \"runtimeRayTracingEnabled\": %s,\n")
		TEXT("  \"virtualShadowMaps\": %s,\n")
		TEXT("  \"naniteEnabled\": %s,\n")
		TEXT("  \"rhiName\": \"%s\",\n")
		TEXT("  \"rhiAdapter\": \"%s\",\n")
		TEXT("  \"sampleCount\": %d,\n")
		TEXT("  \"medianFPS\": %.2f,\n")
		TEXT("  \"meanFPS\": %.2f,\n")
		TEXT("  \"medianFrameTimeMs\": %.3f,\n")
		TEXT("  \"p95FrameTimeMs\": %.3f,\n")
		TEXT("  \"minFrameTimeMs\": %.3f,\n")
		TEXT("  \"maxFrameTimeMs\": %.3f\n")
		TEXT("}\n"),
		*Diag.PresetName,
		Diag.OutputResolution.X, Diag.OutputResolution.Y,
		Diag.ScreenPercentage,
		Diag.DynamicGlobalIlluminationMethod,
		Diag.ReflectionMethod,
		Diag.LumenHardwareRayTracingCVar,
		Diag.RayTracingCVar,
		Diag.bRHISupportsRayTracing ? TEXT("true") : TEXT("false"),
		Diag.bIsRayTracingEnabledRuntime ? TEXT("true") : TEXT("false"),
		Diag.bVirtualShadowMaps ? TEXT("true") : TEXT("false"),
		Diag.bNaniteEnabled ? TEXT("true") : TEXT("false"),
		*Diag.RHIName,
		*Diag.RHIAdapterName.ReplaceQuotesWithEscapedQuotes(),
		N, MedianFPS, MeanFPS, MedianMs, P95Ms, MinMs, MaxMs);

	FFileHelper::SaveStringToFile(JsonText, *BenchmarkOutJsonPath);

	FString CsvText = TEXT("FrameIndex,FrameTimeMs\n");
	for (int32 i = 0; i < N; ++i)
	{
		CsvText += FString::Printf(TEXT("%d,%.4f\n"), i, RecordedFrameTimesMs[i]);
	}
	const FString CsvPath = FPaths::ChangeExtension(BenchmarkOutJsonPath, TEXT(".csv"));
	FFileHelper::SaveStringToFile(CsvText, *CsvPath);

	FPlatformMisc::RequestExit(false);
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
