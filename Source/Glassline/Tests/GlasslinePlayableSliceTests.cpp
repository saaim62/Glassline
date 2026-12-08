#include "Misc/AutomationTest.h"
#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Contracts/GlasslineCombatContract.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"

#if WITH_EDITOR
#include "FileHelpers.h"
#endif

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineSliceBuildMapTest,
	"Glassline.Slice.BuildMapAndCaptureTopDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)

bool FGlasslineSliceBuildMapTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
	TestNotNull(TEXT("Created blank editor world"), World);
	if (!World)
	{
		return false;
	}

	if (AWorldSettings* WS = World->GetWorldSettings())
	{
		WS->DefaultGameMode = AGlasslineGameMode::StaticClass();
	}

	AGlasslineTerminalBuilder::EnsureExchangeGrayboxBuilt(World);

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	TestNotNull(TEXT("NavigationSystem exists"), NavSys);
	if (NavSys)
	{
		const FVector RunnerSpawn = AGlasslineTerminalBuilder::GetRunnerSpawnTransforms()[0].GetLocation();
		const FVector WardenSpawn = AGlasslineTerminalBuilder::GetWardenSpawnTransforms()[0].GetLocation();
		const FVector ExchangeLoc = AGlasslineTerminalBuilder::GetExchangeSiteLocation() + FVector(-120.0f, 0.0f, 20.0f);
		const FVector MarketWP = AGlasslineTerminalBuilder::GetStreetMarketWaypoint();
		const FVector ServiceWP = AGlasslineTerminalBuilder::GetServiceStairsWaypoint();

		UNavigationPath* RunnerToMarket = NavSys->FindPathToLocationSynchronously(World, RunnerSpawn, MarketWP);
		UNavigationPath* MarketToSite = NavSys->FindPathToLocationSynchronously(World, MarketWP, ExchangeLoc);
		UNavigationPath* RunnerToService = NavSys->FindPathToLocationSynchronously(World, RunnerSpawn, ServiceWP);
		UNavigationPath* ServiceToSite = NavSys->FindPathToLocationSynchronously(World, ServiceWP, ExchangeLoc);
		UNavigationPath* WardenToSite = NavSys->FindPathToLocationSynchronously(World, WardenSpawn, ExchangeLoc);

		TestTrue(TEXT("NavPath Runner -> Street Market valid"), RunnerToMarket && RunnerToMarket->IsValid() && !RunnerToMarket->IsPartial());
		TestTrue(TEXT("NavPath Street Market -> Exchange valid"), MarketToSite && MarketToSite->IsValid() && !MarketToSite->IsPartial());
		TestTrue(TEXT("NavPath Runner -> Service Stairs valid"), RunnerToService && RunnerToService->IsValid() && !RunnerToService->IsPartial());
		TestTrue(TEXT("NavPath Service Stairs -> Exchange valid"), ServiceToSite && ServiceToSite->IsValid() && !ServiceToSite->IsPartial());
		TestTrue(TEXT("NavPath Warden -> Exchange valid"), WardenToSite && WardenToSite->IsValid() && !WardenToSite->IsPartial());
	}

	const bool bSaved = UEditorLoadingAndSavingUtils::SaveMap(World, TEXT("/Game/Glassline/Maps/L_Glassline_Terminal"));
	TestTrue(TEXT("Saved L_Glassline_Terminal.umap"), bSaved);

	const FString MapDiskPath = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectContentDir() / TEXT("Glassline/Maps/L_Glassline_Terminal.umap"));
	TestTrue(TEXT("L_Glassline_Terminal.umap exists on disk"), IFileManager::Get().FileExists(*MapDiskPath));

	const FString TopDownPngPath = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectDir() / TEXT("Docs/Evidence/Phase2a/Exchange_TopDown.png"));
	const bool bCaptured = AGlasslineTerminalBuilder::CaptureWorldCameraToPNG(
		World,
		FVector(-200.0f, 0.0f, 5600.0f),
		FRotator(-89.0f, 0.0f, 0.0f),
		78.0f,
		1600,
		1200,
		TopDownPngPath);
	TestTrue(TEXT("Captured top-down Exchange PNG"), bCaptured);

	const int64 PngSize = IFileManager::Get().FileSize(*TopDownPngPath);
	TestTrue(TEXT("Top-down PNG is non-empty (>20KB)"), PngSize > 20000);

	return true;
}
#endif // WITH_EDITOR

namespace GlasslineSliceTestHelpers
{
	void SetAllBotCombatEnabled(UWorld* World, EGlasslineTeam FilterTeam, bool bEnabled)
	{
		for (TActorIterator<AGlasslineBotController> It(World); It; ++It)
		{
			AGlasslineBotController* Bot = *It;
			const AGlasslineCharacter* Char = Bot ? Cast<AGlasslineCharacter>(Bot->GetPawn()) : nullptr;
			if (Bot && Char && (FilterTeam == EGlasslineTeam::None || Char->GetCombatTeam() == FilterTeam))
			{
				Bot->SetCombatEnabledForTest(bEnabled);
			}
		}
	}

	int32 CountAliveCharactersOnTeam(UWorld* World, EGlasslineTeam Team)
	{
		int32 Count = 0;
		for (TActorIterator<AGlasslineCharacter> It(World); It; ++It)
		{
			if (*It && (*It)->IsCombatAlive() && (*It)->GetCombatTeam() == Team)
			{
				++Count;
			}
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineSliceThreeRoundsTest,
	"Glassline.Slice.ThreeConsecutiveRoundsAndReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineSliceThreeRoundsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	FTestWorldWrapper Wrapper;
	TestTrue(TEXT("Create test world"), Wrapper.CreateTestWorld(EWorldType::Game));
	UWorld* World = Wrapper.GetTestWorld();
	if (!World)
	{
		return false;
	}

	if (AWorldSettings* WS = World->GetWorldSettings())
	{
		WS->DefaultGameMode = AGlasslineGameMode::StaticClass();
	}

	TestTrue(TEXT("BeginPlayInTestWorld"), Wrapper.BeginPlayInTestWorld());

	AGlasslineGameMode* GM = World->GetAuthGameMode<AGlasslineGameMode>();
	AGlasslineGameState* GS = World->GetGameState<AGlasslineGameState>();
	TestNotNull(TEXT("GlasslineGameMode spawned"), GM);
	TestNotNull(TEXT("GlasslineGameState spawned"), GS);
	if (!GM || !GS)
	{
		Wrapper.DestroyTestWorld(true);
		return false;
	}

	FGlasslineMatchRulesConfig SliceRules;
	SliceRules.TeamSize = 2;
	SliceRules.PreparationSeconds = 0.25f;
	SliceRules.LiveSeconds = 26.0f;
	SliceRules.ActiveRelaySeconds = 5.5f;
	SliceRules.IntermissionSeconds = 0.35f;
	SliceRules.HalftimeSwapAfterRounds = 6;
	SliceRules.RoundsToWin = 7;

	GM->ConfigureMatchForSlice(SliceRules, true, EGlasslineDifficultyPreset::Standard, 2026, 0.5f, 1.0f);
	GM->RestartFullMatch();

	TestEqual(TEXT("4 participants spawned in 2v2"), GM->GetParticipantSlots().Num(), 4);
	TestEqual(TEXT("2 Runners alive at start"), GlasslineSliceTestHelpers::CountAliveCharactersOnTeam(World, EGlasslineTeam::Runners), 2);
	TestEqual(TEXT("2 Wardens alive at start"), GlasslineSliceTestHelpers::CountAliveCharactersOnTeam(World, EGlasslineTeam::Wardens), 2);

	const float Dt = 0.05f;

	// --- ROUND 1: Bot activates Relay, Runners eliminated post-activation, Warden navigates & disables -> Wardens 1-0 ---
	GlasslineSliceTestHelpers::SetAllBotCombatEnabled(World, EGlasslineTeam::None, false);
	bool bR1Activated = false;
	bool bR1EliminatedRunners = false;
	bool bR1Disabled = false;
	for (int32 Step = 0; Step < 600; ++Step)
	{
		Wrapper.TickTestWorld(Dt);
		const FGlasslineMatchSnapshot Snap = GS->GetMatchSnapshot();
		if (Snap.Phase == EGlasslineMatchPhase::RelayActive)
		{
			bR1Activated = true;
			if (!bR1EliminatedRunners)
			{
				bR1EliminatedRunners = true;
				for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
				{
					if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Runners)
					{
						FGlasslineDamageSpec Lethal;
						Lethal.BaseDamage = 200.0f;
						Lethal.InstigatorTeam = EGlasslineTeam::Wardens;
						Slot.Character->ApplyGlasslineDamage(Lethal);
					}
				}
			}
		}
		if (Snap.CompletedRounds >= 1)
		{
			bR1Disabled = true;
			TestEqual(TEXT("Round 1 winner Wardens"), Snap.LastRoundWinner, EGlasslineTeam::Wardens);
			TestEqual(TEXT("Round 1 reason RelayDisabled"), Snap.LastRoundWinReason, EGlasslineRoundWinReason::RelayDisabled);
			break;
		}
	}
	TestTrue(TEXT("Round 1 bot reached site and activated relay"), bR1Activated);
	TestTrue(TEXT("Round 1 Warden bot disabled active relay"), bR1Disabled);

	// Advance intermission into Round 2 and verify clean reset
	for (int32 Step = 0; Step < 30 && GS->GetMatchSnapshot().RoundNumber < 2; ++Step)
	{
		Wrapper.TickTestWorld(Dt);
	}
	TestEqual(TEXT("Entered Round 2"), GS->GetMatchSnapshot().RoundNumber, 2);
	TestEqual(TEXT("Clean reset: 2 Runners alive in Round 2"), GlasslineSliceTestHelpers::CountAliveCharactersOnTeam(World, EGlasslineTeam::Runners), 2);
	TestEqual(TEXT("Clean reset: 2 Wardens alive in Round 2"), GlasslineSliceTestHelpers::CountAliveCharactersOnTeam(World, EGlasslineTeam::Wardens), 2);
	for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
	{
		if (Slot.Character)
		{
			TestEqual(TEXT("Clean reset HP == 100 (R2)"), Slot.Character->GetHealth(), 100.0f);
			TestEqual(TEXT("Clean reset rifle mag == 30 (R2)"), Slot.Character->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 30);
		}
	}

	// --- ROUND 2: Bot activates Relay & holds until completion (disable takes 8s > 5.5s timer) -> 1-1 ---
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->ConfigureSite(EGlasslineSiteId::Exchange, 0.5f, 8.0f);
		}
	}

	bool bR2Activated = false;
	bool bR2Completed = false;
	for (int32 Step = 0; Step < 700; ++Step)
	{
		Wrapper.TickTestWorld(Dt);
		const FGlasslineMatchSnapshot Snap = GS->GetMatchSnapshot();
		if (Snap.Phase == EGlasslineMatchPhase::RelayActive)
		{
			bR2Activated = true;
		}
		if (Snap.CompletedRounds >= 2)
		{
			bR2Completed = true;
			TestEqual(TEXT("Round 2 winner Runners"), Snap.LastRoundWinner, EGlasslineTeam::Runners);
			TestEqual(TEXT("Round 2 reason RelayCompleted"), Snap.LastRoundWinReason, EGlasslineRoundWinReason::RelayCompleted);
			break;
		}
	}
	TestTrue(TEXT("Round 2 relay activated"), bR2Activated);
	TestTrue(TEXT("Round 2 relay completed"), bR2Completed);

	// Advance intermission into Round 3 and verify clean reset
	for (int32 Step = 0; Step < 30 && GS->GetMatchSnapshot().RoundNumber < 3; ++Step)
	{
		Wrapper.TickTestWorld(Dt);
	}
	TestEqual(TEXT("Entered Round 3"), GS->GetMatchSnapshot().RoundNumber, 3);
	TestEqual(TEXT("Clean reset: 2 Runners alive in Round 3"), GlasslineSliceTestHelpers::CountAliveCharactersOnTeam(World, EGlasslineTeam::Runners), 2);
	TestEqual(TEXT("Clean reset: 2 Wardens alive in Round 3"), GlasslineSliceTestHelpers::CountAliveCharactersOnTeam(World, EGlasslineTeam::Wardens), 2);
	for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
	{
		if (Slot.Character)
		{
			TestEqual(TEXT("Clean reset HP == 100 (R3)"), Slot.Character->GetHealth(), 100.0f);
			TestEqual(TEXT("Clean reset rifle mag == 30 (R3)"), Slot.Character->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 30);
		}
	}

	// --- ROUND 3: Advance to Live, eliminate both Wardens with VX-79 rifle -> Runners 2-1 ---
	for (int32 Step = 0; Step < 15 && GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::Preparation; ++Step)
	{
		Wrapper.TickTestWorld(Dt);
	}
	TestEqual(TEXT("Round 3 entered Live phase"), GS->GetMatchSnapshot().Phase, EGlasslineMatchPhase::Live);

	AGlasslineCharacter* Shooter = nullptr;
	TArray<AGlasslineCharacter*> Wardens;
	for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
	{
		if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Runners && !Shooter)
		{
			Shooter = Slot.Character;
		}
		else if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Wardens)
		{
			Wardens.Add(Slot.Character);
		}
	}
	TestNotNull(TEXT("Runner shooter exists"), Shooter);
	TestEqual(TEXT("2 Wardens found"), Wardens.Num(), 2);

	if (Shooter && Wardens.Num() == 2)
	{
		Shooter->BeginADS();
		FRandomStream DuelRng(99);
		for (AGlasslineCharacter* Target : Wardens)
		{
			for (int32 Shot = 0; Shot < 8 && Target->IsCombatAlive(); ++Shot)
			{
				const FVector ShootPos = Target->GetActorLocation() + FVector(-200.0f, 0.0f, 0.0f);
				Shooter->SetActorLocation(ShootPos, false, nullptr, ETeleportType::TeleportPhysics);
				const FRotator AimRot = ((Target->GetActorLocation() + FVector(0.0f, 0.0f, 15.0f)) - (Shooter->GetActorLocation() + FVector(0.0f, 0.0f, 64.0f))).Rotation();
				if (AController* Ctrl = Shooter->GetController())
				{
					Ctrl->SetControlRotation(AimRot);
				}
				Shooter->FireWeaponOnce(&DuelRng);
				Wrapper.TickTestWorld(0.12f);
			}
			TestFalse(TEXT("Warden eliminated by VX-79 rifle"), Target->IsCombatAlive());
		}
		Shooter->EndADS();
	}

	Wrapper.TickTestWorld(Dt);
	const FGlasslineMatchSnapshot R3End = GS->GetMatchSnapshot();
	TestEqual(TEXT("3 consecutive rounds completed"), R3End.CompletedRounds, 3);
	TestEqual(TEXT("Round 3 winner Runners"), R3End.LastRoundWinner, EGlasslineTeam::Runners);
	TestEqual(TEXT("Round 3 reason AllWardensEliminated"), R3End.LastRoundWinReason, EGlasslineRoundWinReason::AllWardensEliminated);
	TestEqual(TEXT("Final 3-round score Runners 2"), R3End.RunnerScore, 2);
	TestEqual(TEXT("Final 3-round score Wardens 1"), R3End.WardenScore, 1);

	Wrapper.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineSliceTimerAndWeaponTest,
	"Glassline.Slice.TimerExpiryAndWeaponReloadRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineSliceTimerAndWeaponTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	FTestWorldWrapper Wrapper;
	TestTrue(TEXT("Create test world"), Wrapper.CreateTestWorld(EWorldType::Game));
	UWorld* World = Wrapper.GetTestWorld();
	if (!World)
	{
		return false;
	}

	if (AWorldSettings* WS = World->GetWorldSettings())
	{
		WS->DefaultGameMode = AGlasslineGameMode::StaticClass();
	}

	TestTrue(TEXT("BeginPlayInTestWorld"), Wrapper.BeginPlayInTestWorld());

	AGlasslineGameMode* GM = World->GetAuthGameMode<AGlasslineGameMode>();
	AGlasslineGameState* GS = World->GetGameState<AGlasslineGameState>();
	if (!GM || !GS)
	{
		Wrapper.DestroyTestWorld(true);
		return false;
	}

	// Test 1: Weapon firing, reload cancel preservation, full reload commit, and dry fire
	FGlasslineMatchRulesConfig Rules;
	Rules.TeamSize = 2;
	Rules.PreparationSeconds = 0.1f;
	Rules.LiveSeconds = 12.0f;
	Rules.ActiveRelaySeconds = 8.0f;
	Rules.IntermissionSeconds = 0.2f;
	GM->ConfigureMatchForSlice(Rules, true, EGlasslineDifficultyPreset::Standard, 77, 1.0f, 1.0f);
	GM->RestartFullMatch();
	GlasslineSliceTestHelpers::SetAllBotCombatEnabled(World, EGlasslineTeam::None, false);

	// Advance past Preparation into Live
	Wrapper.TickTestWorld(0.15f);
	TestEqual(TEXT("Entered Live phase"), GS->GetMatchSnapshot().Phase, EGlasslineMatchPhase::Live);

	AGlasslineCharacter* RifleUser = GM->GetParticipantSlots()[0].Character;
	TestNotNull(TEXT("RifleUser exists"), RifleUser);
	if (RifleUser)
	{
		UGlasslineWeaponComponent* Weapon = RifleUser->GetWeaponComponent();
		FRandomStream ShotRng(42);
		for (int32 i = 0; i < 6; ++i)
		{
			TestTrue(TEXT("Rifle shot fired"), RifleUser->FireWeaponOnce(&ShotRng));
			Wrapper.TickTestWorld(0.11f);
		}
		TestEqual(TEXT("Mag ammo after 6 shots"), Weapon->GetAmmoState().MagazineAmmo, 24);
		TestEqual(TEXT("Reserve ammo unchanged"), Weapon->GetAmmoState().ReserveAmmo, 90);

		// Start reload, advance 0.8s (before 2.1s commit), cancel via sprint -> counts preserved!
		TestTrue(TEXT("Start reload"), RifleUser->StartWeaponReload());
		Wrapper.TickTestWorld(0.8f);
		TestTrue(TEXT("Still reloading at 0.8s"), Weapon->GetAmmoState().bReloading);
		RifleUser->BeginSprint();
		TestFalse(TEXT("Sprint cancels reload"), Weapon->GetAmmoState().bReloading);
		TestEqual(TEXT("Mag preserved on cancel"), Weapon->GetAmmoState().MagazineAmmo, 24);
		TestEqual(TEXT("Reserve preserved on cancel"), Weapon->GetAmmoState().ReserveAmmo, 90);
		RifleUser->EndSprint();

		// Full reload commits 30 / 84
		TestTrue(TEXT("Restart reload"), RifleUser->StartWeaponReload());
		for (int32 i = 0; i < 23; ++i)
		{
			Wrapper.TickTestWorld(0.1f);
		}
		TestFalse(TEXT("Reload completed"), Weapon->GetAmmoState().bReloading);
		TestEqual(TEXT("Mag refilled to 30"), Weapon->GetAmmoState().MagazineAmmo, 30);
		TestEqual(TEXT("Reserve reduced to 84"), Weapon->GetAmmoState().ReserveAmmo, 84);

		// Empty magazine -> dry fire
		for (int32 i = 0; i < 30; ++i)
		{
			RifleUser->FireWeaponOnce(&ShotRng);
			Wrapper.TickTestWorld(0.11f);
		}
		RifleUser->CancelWeaponReload();
		TestEqual(TEXT("Magazine empty"), Weapon->GetAmmoState().MagazineAmmo, 0);
		TestFalse(TEXT("Trigger fails on empty mag"), RifleUser->FireWeaponOnce(&ShotRng));
		TestTrue(TEXT("Dry fire flag recorded"), Weapon->DidLastTriggerDryFire());
	}

	// Test 2: Live timer expiry awards Wardens +1 and resets cleanly
	for (int32 i = 0; i < 60 && GS->GetMatchSnapshot().CompletedRounds == 0; ++i)
	{
		Wrapper.TickTestWorld(0.2f);
	}
	TestEqual(TEXT("Timeout completed round 1"), GS->GetMatchSnapshot().CompletedRounds, 1);
	TestEqual(TEXT("Timeout awarded Wardens"), GS->GetMatchSnapshot().LastRoundWinner, EGlasslineTeam::Wardens);
	TestEqual(TEXT("Reason LiveTimerExpired"), GS->GetMatchSnapshot().LastRoundWinReason, EGlasslineRoundWinReason::LiveTimerExpired);

	Wrapper.DestroyTestWorld(true);
	return true;
}
