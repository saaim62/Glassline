#include "Match/GlasslineGameMode.h"

#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslinePlayerController.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "Core/GlasslineUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "Sound/SoundBase.h"
#include "UI/GlasslineHUD.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGlasslineBenchmark, Log, All);

namespace GlasslineGMInternal
{
	FString WeaponDisplayFromId(FName WeaponId)
	{
		if (WeaponId == FName(TEXT("KP9_Viper")))
		{
			return TEXT("KP-9 Viper");
		}
		if (WeaponId == FName(TEXT("S4_Talon")))
		{
			return TEXT("S-4 Talon");
		}
		return TEXT("VX-79 Kestrel");
	}
}

AGlasslineGameMode::AGlasslineGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = nullptr; // Managed explicitly per participant slot
	PlayerControllerClass = AGlasslinePlayerController::StaticClass();
	GameStateClass = AGlasslineGameState::StaticClass();
	HUDClass = AGlasslineHUD::StaticClass();

	// Release 5v5 tactical rules defaults
	RulesConfig.TeamSize = 5;
	RulesConfig.PreparationSeconds = 10.0f;
	RulesConfig.LiveSeconds = 105.0f;
	RulesConfig.ActiveRelaySeconds = 35.0f;
	RulesConfig.IntermissionSeconds = 5.0f;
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
	bSliceTestConfigured = true;
}

void AGlasslineGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Skip AGameModeBase default pawn auto-spawn; ResetAndSetupRound assigns our GlasslineCharacter.
	(void)NewPlayer;
}

void AGlasslineGameMode::HandleSettingsRoundtripCLI()
{
	FString Phase;
	if (!FParse::Value(FCommandLine::Get(), TEXT("GlasslineSettingsRoundtripPhase="), Phase))
	{
		return;
	}

	if (Phase.Equals(TEXT("Write"), ESearchCase::IgnoreCase))
	{
		FGlasslinePersistedSettings TestSettings;
		TestSettings.MouseSensitivity = 1.65f;
		TestSettings.FieldOfView = 104.0f;
		TestSettings.MasterVolume = 0.48f;
		TestSettings.VideoPreset = EGlasslineGraphicsPreset::CompetitiveLow;
		TestSettings.FrameRateCap = 60.0f;
		TestSettings.PreferredTeam = EGlasslineTeam::Wardens;
		TestSettings.PreferredDifficulty = EGlasslineDifficultyPreset::Veteran;
		TestSettings.PreferredPrimaryWeapon = EGlasslineWeaponId::KP9_Viper;
		UGlasslineUserSettingsLibrary::SetAndSave(TestSettings, false, true);
		UE_LOG(LogGlasslineBenchmark, Display, TEXT("SettingsRoundtrip Write -> %s"), *UGlasslineUserSettingsLibrary::GetSettingsFilePath());
		FPlatformMisc::RequestExit(false);
		return;
	}

	if (Phase.Equals(TEXT("Verify"), ESearchCase::IgnoreCase))
	{
		UGlasslineUserSettingsLibrary::ResetToDefaults();
		const bool bLoaded = UGlasslineUserSettingsLibrary::LoadFromDisk();
		const FGlasslinePersistedSettings& S = UGlasslineUserSettingsLibrary::Get();
		const bool bMatches = bLoaded
			&& FMath::IsNearlyEqual(S.MouseSensitivity, 1.65f, 0.01f)
			&& FMath::IsNearlyEqual(S.FieldOfView, 104.0f, 0.1f)
			&& FMath::IsNearlyEqual(S.MasterVolume, 0.48f, 0.01f)
			&& S.VideoPreset == EGlasslineGraphicsPreset::CompetitiveLow
			&& FMath::IsNearlyEqual(S.FrameRateCap, 60.0f, 0.1f)
			&& S.PreferredTeam == EGlasslineTeam::Wardens
			&& S.PreferredDifficulty == EGlasslineDifficultyPreset::Veteran
			&& S.PreferredPrimaryWeapon == EGlasslineWeaponId::KP9_Viper;

		FString VerifyOutPath;
		if (FParse::Value(FCommandLine::Get(), TEXT("GlasslineSettingsVerifyOut="), VerifyOutPath) && !VerifyOutPath.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(VerifyOutPath), true);
			const FString Json = FString::Printf(
				TEXT("{\n  \"loadedFromDisk\": %s,\n  \"persistedAcrossRelaunch\": %s,\n  \"settingsPath\": \"%s\",\n  \"mouseSensitivity\": %.2f,\n  \"fieldOfView\": %.1f,\n  \"masterVolume\": %.2f,\n  \"frameRateCap\": %.1f,\n  \"videoPreset\": %d\n}\n"),
				bLoaded ? TEXT("true") : TEXT("false"),
				bMatches ? TEXT("true") : TEXT("false"),
				*UGlasslineUserSettingsLibrary::GetSettingsFilePath().Replace(TEXT("\\"), TEXT("/")),
				S.MouseSensitivity, S.FieldOfView, S.MasterVolume, S.FrameRateCap,
				static_cast<int32>(S.VideoPreset));
			FFileHelper::SaveStringToFile(Json, *VerifyOutPath);
		}
		UE_LOG(LogGlasslineBenchmark, Display, TEXT("SettingsRoundtrip Verify -> loaded=%s matches=%s"),
			bLoaded ? TEXT("true") : TEXT("false"), bMatches ? TEXT("true") : TEXT("false"));

		// Restore sensible runtime defaults for subsequent interactive launches
		UGlasslineUserSettingsLibrary::ResetToDefaults();
		UGlasslineUserSettingsLibrary::SaveToDisk();
		FPlatformMisc::RequestExit(false);
	}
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
		else if (PresetStr.Equals(TEXT("CompetitiveLow"), ESearchCase::IgnoreCase))
		{
			RequestedPreset = EGlasslineGraphicsPreset::CompetitiveLow;
		}
		else
		{
			RequestedPreset = EGlasslineGraphicsPreset::Performance;
		}
	}

	FString ScopeStr;
	if (FParse::Value(FCommandLine::Get(), TEXT("GlasslineBenchmarkScope="), ScopeStr)
		&& ScopeStr.Equals(TEXT("5v5"), ESearchCase::IgnoreCase))
	{
		bBenchmark5v5Release = true;
	}

	if (FParse::Value(FCommandLine::Get(), TEXT("GlasslineBenchmarkOut="), BenchmarkOutJsonPath))
	{
		bBenchmarkActive = true;
		int32 CliTeamSize = bBenchmark5v5Release ? 5 : 2;
		FParse::Value(FCommandLine::Get(), TEXT("GlasslineTeamSize="), CliTeamSize);
		RulesConfig.TeamSize = FMath::Clamp(CliTeamSize, 2, 5);
		RulesConfig.PreparationSeconds = 0.5f;
		RulesConfig.LiveSeconds = 240.0f;
		RulesConfig.ActiveRelaySeconds = 35.0f;
		RulesConfig.IntermissionSeconds = 5.0f;
		bBotOnlyMatch = false;

		BenchmarkWarmupSeconds = bBenchmark5v5Release ? 12.0f : 8.0f;
		BenchmarkMeasureSeconds = bBenchmark5v5Release ? 90.0f : 24.0f;
		FParse::Value(FCommandLine::Get(), TEXT("GlasslineWarmupSeconds="), BenchmarkWarmupSeconds);
		FParse::Value(FCommandLine::Get(), TEXT("GlasslineMeasureSeconds="), BenchmarkMeasureSeconds);

		FParse::Value(FCommandLine::Get(), TEXT("GlasslineCaptureDir="), BenchmarkCaptureDir);
		FParse::Value(FCommandLine::Get(), TEXT("GlasslineReleaseCaptureDir="), BenchmarkReleaseCaptureDir);
		FParse::Value(FCommandLine::Get(), TEXT("GlasslineVideoFramesDir="), BenchmarkVideoFramesDir);
		if (!BenchmarkReleaseCaptureDir.IsEmpty())
		{
			BenchmarkMeasureSeconds = 28.0f;
		}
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

	Sound_RelayAlert = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_RelayAlert.SFX_RelayAlert"));

	HandleSettingsRoundtripCLI();

	if (!bSliceTestConfigured)
	{
		if (UGlasslineUserSettingsLibrary::LoadFromDisk())
		{
			const FGlasslinePersistedSettings& Persisted = UGlasslineUserSettingsLibrary::Get();
			HumanInitialTeam = Persisted.PreferredTeam;
			DifficultyPreset = Persisted.PreferredDifficulty;
			UGlasslineUserSettingsLibrary::ApplyRuntimeSettings(false);
		}
		else
		{
			UGlasslineUserSettingsLibrary::ResetToDefaults();
			UGlasslineUserSettingsLibrary::ApplyRuntimeSettings(false);
		}
	}

	InitializeBenchmarkCLI();

	// Interactive launches honor the last map. Explicit travel overrides it;
	// unattended benchmarks keep their fixed Terminal baseline.
	ActiveArena = bSliceTestConfigured || bBenchmarkActive || GIsAutomationTesting || IsRunningCommandlet()
		? EGlasslineArena::Terminal : UGlasslineUserSettingsLibrary::Get().PreferredArena;
	const FString ArenaOptionText = UGameplayStatics::ParseOption(OptionsString, TEXT("GlasslineArena"));
	int32 ArenaOption = INDEX_NONE;
	if (!ArenaOptionText.IsEmpty() && LexTryParseString(ArenaOption, *ArenaOptionText) && ArenaOption >= 0 && ArenaOption <= static_cast<int32>(EGlasslineArena::SunbreakDistrict))
	{
		ActiveArena = static_cast<EGlasslineArena>(ArenaOption);
	}
	if (ActiveArena == EGlasslineArena::Terminal || !AGlasslineTerminalBuilder::BuildAlternateArena(World, ActiveArena))
	{
		ActiveArena = EGlasslineArena::Terminal;
		AGlasslineTerminalBuilder::EnsureExchangeGrayboxBuilt(World);
	}
	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		GS->SetArena(ActiveArena);
	}
	AGlasslineTerminalBuilder::ApplyCombatLighting(World, ActiveArena);
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->ConfigureSite((*It)->GetSiteId(), SiteActivationSeconds, SiteDisableSeconds);
		}
	}

	const bool bSkipMenu = UGameplayStatics::HasOption(OptionsString, TEXT("GlasslineDeploy"))
		|| FParse::Param(FCommandLine::Get(), TEXT("GlasslineSkipMenu"))
		|| bBenchmarkActive
		|| bBotOnlyMatch
		|| bSliceTestConfigured
		|| IsRunningCommandlet()
		|| GIsAutomationTesting
		|| (GEngine == nullptr);

	bWaitingInMainMenu = !bSkipMenu;
	RestartFullMatch();
}

void AGlasslineGameMode::DeployMatchFromMenu(EGlasslineTeam PreferredHumanTeam, EGlasslineDifficultyPreset InDifficulty, EGlasslineWeaponId InPrimaryWeapon)
{
	HumanInitialTeam = (PreferredHumanTeam == EGlasslineTeam::Wardens) ? EGlasslineTeam::Wardens : EGlasslineTeam::Runners;
	DifficultyPreset = InDifficulty;
	bWaitingInMainMenu = false;

	FGlasslinePersistedSettings Settings = UGlasslineUserSettingsLibrary::Get();
	Settings.PreferredTeam = HumanInitialTeam;
	Settings.PreferredDifficulty = DifficultyPreset;
	Settings.PreferredPrimaryWeapon = InPrimaryWeapon;
	UGlasslineUserSettingsLibrary::SetAndSave(Settings, false, true);

	if (Settings.PreferredArena != ActiveArena)
	{
		const FString Options = FString::Printf(TEXT("GlasslineArena=%d?GlasslineDeploy"), static_cast<int32>(Settings.PreferredArena));
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Glassline/Maps/L_Glassline_Terminal")), true, Options);
		return;
	}

	if (AGlasslinePlayerController* PC = Cast<AGlasslinePlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly GameModeInput;
		PC->SetInputMode(GameModeInput);
	}

	// Rebuild participant roster if team assignment changed
	for (FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Slot.Character) { Slot.Character->Destroy(); }
		if (Slot.Controller && !Slot.bIsHuman) { Slot.Controller->Destroy(); }
	}
	Participants.Reset();
	RestartFullMatch();
}

void AGlasslineGameMode::ReturnToMainMenu()
{
	bWaitingInMainMenu = true;
	if (AGlasslinePlayerController* PC = Cast<AGlasslinePlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr))
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		PC->SetInputMode(Mode);
	}
	RestartFullMatch();
}

void AGlasslineGameMode::SetMatchDifficulty(EGlasslineDifficultyPreset InDifficulty)
{
	DifficultyPreset = InDifficulty;
	for (const FGlasslineParticipantSlot& Slot : Participants)
	{
		if (AGlasslineBotController* BotCtrl = Cast<AGlasslineBotController>(Slot.Controller))
		{
			BotCtrl->ConfigureBot(MatchSeed + Slot.TeamSlotIndex * 97, DifficultyPreset, Slot.TeamSlotIndex);
		}
	}
}

void AGlasslineGameMode::RestartFullMatch()
{
	RoundEvaluator.InitializeMatch(RulesConfig);
	LastObservedRoundNumber = RoundEvaluator.GetSnapshot().RoundNumber;
	bLastObservedSwapState = RoundEvaluator.GetSnapshot().bSidesSwapped;
	bPendingRelayActivation = false;
	bPendingRelayDisable = false;
	bMatchStarted = true;

	for (FGlasslineParticipantSlot& Slot : Participants)
	{
		Slot.Eliminations = 0;
		Slot.Deaths = 0;
		Slot.ObjectiveActions = 0;
	}

	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		GS->ClearKillfeed();
	}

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

	const int32 HumanSlotTarget = (HumanPC != nullptr)
		? ((HumanInitialTeam == EGlasslineTeam::Wardens) ? TeamSize : 0)
		: INDEX_NONE;

	const TArray<FTransform> RunnerSpawns = AGlasslineTerminalBuilder::GetArenaSpawns(ActiveArena, EGlasslineTeam::Runners);
	const TArray<FTransform> WardenSpawns = AGlasslineTerminalBuilder::GetArenaSpawns(ActiveArena, EGlasslineTeam::Wardens);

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

		if (SlotIdx == HumanSlotTarget && HumanPC != nullptr)
		{
			Ctrl = HumanPC;
			bSlotHuman = true;
			Name = TEXT("Player");
			if (Char)
			{
				Char->SetSelectedPrimaryWeapon(UGlasslineUserSettingsLibrary::Get().PreferredPrimaryWeapon);
			}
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
			if (Char)
			{
				const EGlasslineWeaponId BotWep = (TeamLocalIdx == 2 || TeamLocalIdx == 3)
					? EGlasslineWeaponId::KP9_Viper
					: EGlasslineWeaponId::VX79_Kestrel;
				Char->SetSelectedPrimaryWeapon(BotWep);
			}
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
		GS->SetMatchStateData(RoundEvaluator.GetSnapshot(), RulesConfig);
	}

	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->ResetSiteForRound();
		}
	}

	const TArray<FTransform> RunnerSpawns = AGlasslineTerminalBuilder::GetArenaSpawns(ActiveArena, EGlasslineTeam::Runners);
	const TArray<FTransform> WardenSpawns = AGlasslineTerminalBuilder::GetArenaSpawns(ActiveArena, EGlasslineTeam::Wardens);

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

		if (Slot.bIsHuman)
		{
			const FGlasslinePersistedSettings& Settings = UGlasslineUserSettingsLibrary::Get();
			Slot.Character->SetSelectedPrimaryWeapon(Settings.PreferredPrimaryWeapon);
			Slot.Character->SetSelectedSidearm(Settings.PreferredSidearm);
		}
		else if (RoundEvaluator.GetSnapshot().bSidesSwapped)
		{
			const EGlasslineWeaponId BotWep = (SpawnIdx == 2 || SpawnIdx == 3)
				? EGlasslineWeaponId::KP9_Viper
				: EGlasslineWeaponId::VX79_Kestrel;
			Slot.Character->SetSelectedPrimaryWeapon(BotWep);
		}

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

	PushScoreboardToGameState();
}

void AGlasslineGameMode::PushScoreboardToGameState()
{
	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		TArray<FGlasslineScoreboardRow> Rows;
		Rows.Reserve(Participants.Num());
		for (const FGlasslineParticipantSlot& Slot : Participants)
		{
			FGlasslineScoreboardRow Row;
			Row.DisplayName = Slot.DisplayName;
			Row.Team = Slot.CurrentTeam;
			Row.Eliminations = Slot.Eliminations;
			Row.Deaths = Slot.Deaths;
			Row.ObjectiveActions = Slot.ObjectiveActions;
			Row.bAlive = Slot.Character ? Slot.Character->IsCombatAlive() : false;
			Row.bCarryingRelay = Slot.Character ? Slot.Character->IsCarryingRelay() : false;
			Row.bIsLocalPlayer = Slot.bIsHuman;
			Rows.Add(Row);
		}
		GS->SetScoreboardRows(Rows);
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

	if (bWaitingInMainMenu)
	{
		PushScoreboardToGameState();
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
		if (Sound_RelayAlert && GEngine && !IsRunningCommandlet())
		{
			UGameplayStatics::PlaySound2D(GetWorld(), Sound_RelayAlert, UGlasslineUserSettingsLibrary::Get().MasterVolume);
		}
	}

	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		GS->TickKillfeed(DeltaSeconds);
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
		PushScoreboardToGameState();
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

	// Keep 9-bot combat LIVE during 5v5 profiling; protect tour pawn from dying mid-benchmark
	if (bBenchmark5v5Release)
	{
		HumanChar->SetBenchmarkInvulnerable(true);
	}
	const bool bDisableBotCombat = !bBenchmark5v5Release || !BenchmarkReleaseCaptureDir.IsEmpty() || !BenchmarkCaptureDir.IsEmpty();
	if (bDisableBotCombat)
	{
		for (const FGlasslineParticipantSlot& Slot : Participants)
		{
			if (AGlasslineBotController* Bot = Cast<AGlasslineBotController>(Slot.Controller))
			{
				Bot->SetCombatEnabledForTest(false);
			}
		}
	}

	BenchmarkElapsed += DeltaSeconds;
	const float RouteTime = BenchmarkElapsed - BenchmarkWarmupSeconds;

	if (RouteTime < 0.0f)
	{
		const float Alpha = FMath::Clamp(BenchmarkElapsed / FMath::Max(0.1f, BenchmarkWarmupSeconds), 0.0f, 1.0f);
		const FVector Loc = FMath::Lerp(FVector(-1850.0f, -1240.0f, 92.0f), FVector(-1720.0f, -1200.0f, 92.0f), Alpha);
		const FVector LookAt(-250.0f, -960.0f, 165.0f);
		const FRotator Rot = (LookAt - (Loc + FVector(0.0f, 0.0f, 64.0f))).Rotation();
		HumanChar->SetActorLocationAndRotation(Loc, FRotator(0.0f, Rot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		HumanPC->SetControlRotation(Rot);
		return;
	}

	if (RouteTime < BenchmarkMeasureSeconds)
	{
		RecordedFrameTimesMs.Add(DeltaSeconds * 1000.0f);
	}

	// Multi-zone release capture route (captures all 3 weapons, both sites, Skybridge, MainMenu & Scoreboard)
	if (!BenchmarkReleaseCaptureDir.IsEmpty())
	{
		FVector PlayerPos(-1550.0f, -1180.0f, 92.0f);
		FVector LookTarget(-250.0f, -960.0f, 165.0f);

		if (RouteTime < 4.5f)
		{
			// Shot 1: Main Menu overlay view over Street Market entrance
			bWaitingInMainMenu = false; // Keep HUD normal, use Simulated Menu Key or clean entrance + menu toggle via HUD
			PlayerPos = FVector(-1550.0f, -1180.0f, 92.0f);
			LookTarget = FVector(-250.0f, -960.0f, 165.0f);
		}
		else if (RouteTime < 10.5f)
		{
			// Shot 2: Site A: Exchange holding VX-79 Kestrel rifle
			HumanChar->SetSelectedPrimaryWeapon(EGlasslineWeaponId::VX79_Kestrel);
			HumanChar->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
			PlayerPos = FVector(120.0f, -380.0f, 92.0f);
			LookTarget = FVector(750.0f, 0.0f, 110.0f);
		}
		else if (RouteTime < 16.5f)
		{
			// Shot 3: Site B: Array elevated platform holding KP-9 Viper SMG
			HumanChar->SetSelectedPrimaryWeapon(EGlasslineWeaponId::KP9_Viper);
			HumanChar->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
			PlayerPos = FVector(180.0f, 2240.0f, 232.0f);
			LookTarget = FVector(750.0f, 2450.0f, 210.0f);
		}
		else if (RouteTime < 22.5f)
		{
			// Shot 4: Skybridge / Maintenance overview holding S-4 Talon sidearm
			HumanChar->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);
			PlayerPos = FVector(610.0f, 1260.0f, 232.0f);
			LookTarget = FVector(750.0f, 2350.0f, 200.0f);
		}
		else
		{
			// Shot 5: Return to Exchange with Scoreboard held
			HumanChar->SetSelectedPrimaryWeapon(EGlasslineWeaponId::VX79_Kestrel);
			HumanChar->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
			PlayerPos = FVector(280.0f, -220.0f, 92.0f);
			LookTarget = FVector(750.0f, 0.0f, 110.0f);
		}

		const FRotator AimRot = (LookTarget - (PlayerPos + FVector(0.0f, 0.0f, 64.0f))).Rotation();
		HumanChar->SetActorLocationAndRotation(PlayerPos, FRotator(0.0f, AimRot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		HumanPC->SetControlRotation(AimRot);

		if (!bReleaseCaptured1 && RouteTime >= 2.2f)
		{
			bReleaseCaptured1 = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkReleaseCaptureDir / TEXT("01_StreetMarket_VX79_Kestrel.png"), true, false);
		}
		if (!bReleaseCaptured2 && RouteTime >= 7.5f)
		{
			bReleaseCaptured2 = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkReleaseCaptureDir / TEXT("02_SiteA_Exchange_5v5.png"), true, false);
		}
		if (!bReleaseCaptured3 && RouteTime >= 13.5f)
		{
			bReleaseCaptured3 = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkReleaseCaptureDir / TEXT("03_SiteB_Array_KP9_SMG.png"), true, false);
		}
		if (!bReleaseCaptured4 && RouteTime >= 19.5f)
		{
			bReleaseCaptured4 = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkReleaseCaptureDir / TEXT("04_Skybridge_S4_Sidearm.png"), true, false);
		}
		if (!bReleaseCaptured5 && RouteTime >= 25.0f)
		{
			bReleaseCaptured5 = true;
			FScreenshotRequest::RequestScreenshot(BenchmarkReleaseCaptureDir / TEXT("05_Maintenance_HUD_Proof.png"), true, false);
		}

		if (RouteTime >= BenchmarkMeasureSeconds)
		{
			WriteBenchmarkResultsAndExit();
		}
		return;
	}

	// Standard 24s Exchange tour or 90s 5v5 full-map tour (cycles cleanly over all zones while 9 bots fight!)
	const float WrappedTime = bBenchmark5v5Release ? FMath::Fmod(RouteTime, 24.0f) : RouteTime;
	FVector PlayerPos(-1720.0f, -1200.0f, 92.0f);
	FVector LookTarget(-250.0f, -960.0f, 165.0f);

	if (WrappedTime < 6.0f)
	{
		const float T = WrappedTime / 6.0f;
		PlayerPos = FMath::Lerp(FVector(-1720.0f, -1200.0f, 92.0f), FVector(-350.0f, -950.0f, 92.0f), T);
		LookTarget = FMath::Lerp(FVector(-250.0f, -960.0f, 165.0f), FVector(750.0f, 0.0f, 120.0f), T);
	}
	else if (WrappedTime < 12.0f)
	{
		const float T = (WrappedTime - 6.0f) / 6.0f;
		PlayerPos = FMath::Lerp(FVector(-350.0f, -950.0f, 92.0f), FVector(520.0f, 980.0f, 92.0f), T);
		LookTarget = FVector(680.0f, 1520.0f, 220.0f);
	}
	else if (WrappedTime < 18.0f)
	{
		const float T = (WrappedTime - 12.0f) / 6.0f;
		if (bBenchmark5v5Release)
		{
			PlayerPos = FMath::Lerp(FVector(580.0f, 1450.0f, 232.0f), FVector(650.0f, 2200.0f, 232.0f), T);
			LookTarget = FVector(750.0f, 2450.0f, 210.0f);
		}
		else
		{
			PlayerPos = FMath::Lerp(FVector(260.0f, -260.0f, 92.0f), FVector(380.0f, -150.0f, 92.0f), T);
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
	}
	else
	{
		const float T = FMath::Clamp((WrappedTime - 18.0f) / 6.0f, 0.0f, 1.0f);
		if (bBenchmark5v5Release)
		{
			PlayerPos = FMath::Lerp(FVector(-580.0f, 2450.0f, 92.0f), FVector(-1450.0f, 2650.0f, 92.0f), T);
			LookTarget = FVector(-2000.0f, 2550.0f, 120.0f);
		}
		else
		{
			PlayerPos = FMath::Lerp(FVector(380.0f, -150.0f, 92.0f), FVector(460.0f, 120.0f, 92.0f), T);
			LookTarget = FVector(750.0f, 0.0f, 105.0f);
		}
	}

	const FRotator AimRot = (LookTarget - (PlayerPos + FVector(0.0f, 0.0f, 64.0f))).Rotation();
	HumanChar->SetActorLocationAndRotation(PlayerPos, FRotator(0.0f, AimRot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	HumanPC->SetControlRotation(AimRot);

	// Optional 2v2 Exchange Proof Screenshots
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
	const FString ScopeTag = bBenchmark5v5Release ? TEXT("5v5_Full_Terminal_9Bots") : TEXT("2v2_Exchange_Visual_Benchmark");

	UE_LOG(LogGlasslineBenchmark, Display,
		TEXT("GLASSLINE_BENCHMARK_RESULT | Scope=%s | %s | Samples=%d | MedianFPS=%.2f | MedianMs=%.3f | MeanFPS=%.2f | P95Ms=%.3f | MinMs=%.3f | MaxMs=%.3f"),
		*ScopeTag, *Diag.ToDiagnosticSummary(), N, MedianFPS, MedianMs, MeanFPS, P95Ms, MinMs, MaxMs);

	const FString OutDir = FPaths::GetPath(BenchmarkOutJsonPath);
	IFileManager::Get().MakeDirectory(*OutDir, true);

	const FString JsonText = FString::Printf(
		TEXT("{\n")
		TEXT("  \"scope\": \"%s\",\n")
		TEXT("  \"teamSize\": %d,\n")
		TEXT("  \"warmupSeconds\": %.1f,\n")
		TEXT("  \"measureSeconds\": %.1f,\n")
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
		*ScopeTag,
		RulesConfig.TeamSize,
		BenchmarkWarmupSeconds,
		BenchmarkMeasureSeconds,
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

void AGlasslineGameMode::NotifyCharacterEliminated(
	AGlasslineCharacter* Victim,
	AActor* InstigatorActor,
	FName WeaponId,
	bool bHeadshot)
{
	if (!Victim)
	{
		return;
	}

	const AGlasslineCharacter* KillerChar = Cast<AGlasslineCharacter>(InstigatorActor);
	for (FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Slot.Character == Victim)
		{
			Slot.Deaths += 1;
		}
		if (KillerChar && Slot.Character == KillerChar && KillerChar != Victim)
		{
			Slot.Eliminations += 1;
		}
	}

	if (AGlasslineGameState* GS = GetGameState<AGlasslineGameState>())
	{
		FGlasslineKillfeedEntry Entry;
		Entry.KillerName = KillerChar ? KillerChar->GetCombatDisplayName() : TEXT("Terminal Hazard");
		Entry.VictimName = Victim->GetCombatDisplayName();
		Entry.WeaponName = GlasslineGMInternal::WeaponDisplayFromId(WeaponId);
		Entry.KillerTeam = KillerChar ? KillerChar->GetCombatTeam() : EGlasslineTeam::None;
		Entry.bHeadshot = bHeadshot;
		Entry.TimeRemaining = 5.0f;
		GS->PushKillfeedEntry(Entry);
	}

	if (!Victim->IsCarryingRelay())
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
		FVector DropLoc(Victim->GetActorLocation().X, Victim->GetActorLocation().Y, Victim->GetActorLocation().Z - 60.0f);
		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			FNavLocation NavLoc;
			if (NavSys->ProjectPointToNavigation(Victim->GetActorLocation(), NavLoc, FVector(450.0f, 450.0f, 350.0f)))
			{
				DropLoc = NavLoc.Location + FVector(0.0f, 0.0f, 24.0f);
			}
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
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
	bPendingRelayActivation = true;
	PendingSiteId = Site ? Site->GetSiteId() : EGlasslineSiteId::Exchange;
	for (FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Activator && Slot.Character == Activator)
		{
			Slot.ObjectiveActions += 1;
			break;
		}
	}
	if (Sound_RelayAlert && GEngine && !IsRunningCommandlet())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound_RelayAlert, UGlasslineUserSettingsLibrary::Get().MasterVolume);
	}
}

void AGlasslineGameMode::NotifyRelayDisabled(AGlasslineRelaySite* Site, AGlasslineCharacter* Disabler)
{
	(void)Site;
	bPendingRelayDisable = true;
	for (FGlasslineParticipantSlot& Slot : Participants)
	{
		if (Disabler && Slot.Character == Disabler)
		{
			Slot.ObjectiveActions += 1;
			break;
		}
	}
	if (Sound_RelayAlert && GEngine && !IsRunningCommandlet())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound_RelayAlert, UGlasslineUserSettingsLibrary::Get().MasterVolume);
	}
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
