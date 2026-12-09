#include "Misc/AutomationTest.h"

#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "ProceduralMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Contracts/GlasslineCombatContract.h"
#include "Contracts/GlasslineMatchContract.h"
#include "Contracts/GlasslineTypes.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "Core/GlasslineUserSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"

#if WITH_EDITOR
#include "FileHelpers.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineThreeWeaponsAndSettingsTest,
	"Glassline.Release.ThreeWeaponsSwapCancelAndSettings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineThreeWeaponsAndSettingsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	// 1. Verify all 3 futuristic skeletal weapons load with proper scale and skeleton
	USkeletalMesh* VX79 = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_VX79_CyberRifle.SKM_VX79_CyberRifle"));
	USkeletalMesh* KP9 = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_KP9_CyberSMG.SKM_KP9_CyberSMG"));
	USkeletalMesh* S4 = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_S4_CyberSidearm.SKM_S4_CyberSidearm"));
	TestNotNull(TEXT("SKM_VX79_CyberRifle loads"), VX79);
	TestNotNull(TEXT("SKM_KP9_CyberSMG loads"), KP9);
	TestNotNull(TEXT("SKM_S4_CyberSidearm loads"), S4);
	if (VX79) { TestTrue(TEXT("VX79 bounds valid"), VX79->GetImportedBounds().BoxExtent.GetMax() > 25.0f); }
	if (KP9)  { TestTrue(TEXT("KP9 bounds valid"), KP9->GetImportedBounds().BoxExtent.GetMax() > 18.0f); }
	if (S4)   { TestTrue(TEXT("S4 bounds valid"), S4->GetImportedBounds().BoxExtent.GetMax() > 8.0f); }

	// 2. Verify live firing, slot switching, and mid-reload cancel ammo conservation across all 3 weapons
	FTestWorldWrapper Wrapper;
	TestTrue(TEXT("Create weapon test world"), Wrapper.CreateTestWorld(EWorldType::Game));
	UWorld* World = Wrapper.GetTestWorld();
	if (!World) { return false; }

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

	FGlasslineMatchRulesConfig Rules;
	Rules.TeamSize = 2;
	Rules.PreparationSeconds = 0.05f;
	Rules.LiveSeconds = 30.0f;
	Rules.ActiveRelaySeconds = 10.0f;
	Rules.IntermissionSeconds = 0.2f;
	GM->ConfigureMatchForSlice(Rules, true, EGlasslineDifficultyPreset::Standard, 303, 1.0f, 1.0f);
	GM->RestartFullMatch();
	Wrapper.TickTestWorld(0.1f);

	for (TActorIterator<AGlasslineBotController> It(World); It; ++It)
	{
		if (*It) { (*It)->SetCombatEnabledForTest(false); }
	}

	AGlasslineCharacter* Char = GM->GetParticipantSlots()[0].Character;
	TestNotNull(TEXT("Character exists"), Char);
	if (Char)
	{
		FRandomStream Rng(44);
		// Primary 1: VX-79 Kestrel
		Char->SetSelectedPrimaryWeapon(EGlasslineWeaponId::VX79_Kestrel);
		TestEqual(TEXT("VX-79 initial mag"), Char->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 30);
		TestTrue(TEXT("VX-79 fires"), Char->FireWeaponOnce(&Rng));
		Wrapper.TickTestWorld(0.12f);
		TestEqual(TEXT("VX-79 decremented"), Char->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 29);

		// Primary 2: KP-9 Viper SMG (36/108)
		Char->SetSelectedPrimaryWeapon(EGlasslineWeaponId::KP9_Viper);
		TestEqual(TEXT("KP-9 initial mag 36"), Char->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 36);
		for (int32 i = 0; i < 5; ++i)
		{
			TestTrue(TEXT("KP-9 shot fires"), Char->FireWeaponOnce(&Rng));
			Wrapper.TickTestWorld(0.08f);
		}
		TestEqual(TEXT("KP-9 mag == 31"), Char->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 31);
		TestEqual(TEXT("KP-9 reserve == 108"), Char->GetWeaponComponent()->GetAmmoState().ReserveAmmo, 108);

		// Mid-reload swap cancel preserves KP-9 ammo & switches to S-4 Talon
		TestTrue(TEXT("KP-9 start reload"), Char->StartWeaponReload());
		Wrapper.TickTestWorld(0.5f);
		TestTrue(TEXT("KP-9 reloading active"), Char->GetWeaponComponent()->GetAmmoState().bReloading);
		Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);

		TestEqual(TEXT("Swapped to Sidearm slot"), Char->GetActiveWeaponSlot(), EGlasslineWeaponSlot::Sidearm);
		TestFalse(TEXT("KP-9 reload cancelled"), Char->GetPrimaryWeaponComponent()->GetAmmoState().bReloading);
		TestEqual(TEXT("KP-9 mag conserved == 31"), Char->GetPrimaryWeaponComponent()->GetAmmoState().MagazineAmmo, 31);
		TestEqual(TEXT("KP-9 reserve conserved == 108"), Char->GetPrimaryWeaponComponent()->GetAmmoState().ReserveAmmo, 108);
		Char->SetSelectedPrimaryWeapon(EGlasslineWeaponId::VX79_Kestrel);
		TestEqual(TEXT("Re-equipping VX-79 retains the fired round"), Char->GetPrimaryWeaponComponent()->GetAmmoState().MagazineAmmo, 29);
		Char->SetSelectedPrimaryWeapon(EGlasslineWeaponId::KP9_Viper);
		TestEqual(TEXT("Re-equipping KP-9 conserves its magazine"), Char->GetPrimaryWeaponComponent()->GetAmmoState().MagazineAmmo, 31);

		// Sidearm: S-4 Talon (15/60)
		TestEqual(TEXT("S-4 initial mag 15"), Char->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 15);
		TestTrue(TEXT("S-4 shot fires"), Char->FireWeaponOnce(&Rng));
		Wrapper.TickTestWorld(0.18f);
		TestEqual(TEXT("S-4 mag == 14"), Char->GetWeaponComponent()->GetAmmoState().MagazineAmmo, 14);
	}

	// 3. Settings JSON Save -> Reset -> Reload persistence check
	const FString TempSettingsPath = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectSavedDir() / TEXT("GlasslineSettings_TestTemp.json"));
	IFileManager::Get().Delete(*TempSettingsPath);

	FGlasslinePersistedSettings Custom;
	Custom.MouseSensitivity = 1.72f;
	Custom.FieldOfView = 103.0f;
	Custom.MasterVolume = 0.37f;
	Custom.VideoPreset = EGlasslineGraphicsPreset::CompetitiveLow;
	Custom.FrameRateCap = 60.0f;
	Custom.PreferredTeam = EGlasslineTeam::Wardens;
	Custom.PreferredDifficulty = EGlasslineDifficultyPreset::Veteran;
	Custom.PreferredPrimaryWeapon = EGlasslineWeaponId::M50_Titan;
	Custom.PreferredSidearm = EGlasslineWeaponId::P8_Wren;
	Custom.PreferredArena = EGlasslineArena::SunbreakDistrict;

	UGlasslineUserSettingsLibrary::SetAndSave(Custom, false, true, TempSettingsPath);
	UGlasslineUserSettingsLibrary::ResetToDefaults();
	TestTrue(TEXT("Reset sensitivity to 1.0"), FMath::IsNearlyEqual(UGlasslineUserSettingsLibrary::Get().MouseSensitivity, 1.0f));

	TestTrue(TEXT("Reload settings from disk"), UGlasslineUserSettingsLibrary::LoadFromDisk(TempSettingsPath));
	const FGlasslinePersistedSettings& Reloaded = UGlasslineUserSettingsLibrary::Get();
	TestTrue(TEXT("Sensitivity persisted"), FMath::IsNearlyEqual(Reloaded.MouseSensitivity, 1.72f, 0.01f));
	TestTrue(TEXT("FOV persisted"), FMath::IsNearlyEqual(Reloaded.FieldOfView, 103.0f, 0.1f));
	TestTrue(TEXT("Volume persisted"), FMath::IsNearlyEqual(Reloaded.MasterVolume, 0.37f, 0.01f));
	TestEqual(TEXT("Video preset persisted"), Reloaded.VideoPreset, EGlasslineGraphicsPreset::CompetitiveLow);
	TestTrue(TEXT("FPS cap persisted"), FMath::IsNearlyEqual(Reloaded.FrameRateCap, 60.0f, 0.1f));
	TestEqual(TEXT("Preferred team persisted"), Reloaded.PreferredTeam, EGlasslineTeam::Wardens);
	TestEqual(TEXT("Preferred primary weapon persisted"), Reloaded.PreferredPrimaryWeapon, EGlasslineWeaponId::M50_Titan);
	TestEqual(TEXT("Preferred sidearm persisted"), Reloaded.PreferredSidearm, EGlasslineWeaponId::P8_Wren);
	TestEqual(TEXT("Preferred map persisted"), Reloaded.PreferredArena, EGlasslineArena::SunbreakDistrict);

	IFileManager::Get().Delete(*TempSettingsPath);
	UGlasslineUserSettingsLibrary::ResetToDefaults();
	Wrapper.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineTwoSiteHalftimeSuddenDeathTest,
	"Glassline.Release.TwoSiteHalftimeAndSuddenDeath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineTwoSiteHalftimeSuddenDeathTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	FTestWorldWrapper Wrapper;
	TestTrue(TEXT("Create two-site world"), Wrapper.CreateTestWorld(EWorldType::Game));
	UWorld* World = Wrapper.GetTestWorld();
	if (!World) { return false; }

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

	FGlasslineMatchRulesConfig Rules;
	Rules.TeamSize = 5;
	Rules.PreparationSeconds = 0.1f;
	Rules.LiveSeconds = 60.0f;
	Rules.ActiveRelaySeconds = 20.0f;
	Rules.IntermissionSeconds = 0.1f;
	Rules.HalftimeSwapAfterRounds = 6;
	Rules.RoundsToWin = 7;

	GM->ConfigureMatchForSlice(Rules, true, EGlasslineDifficultyPreset::Standard, 5150, 0.4f, 0.5f);
	GM->RestartFullMatch();
	Wrapper.TickTestWorld(0.15f);

	TestEqual(TEXT("5v5 spawns 10 participants"), GM->GetParticipantSlots().Num(), 10);

	for (TActorIterator<AGlasslineBotController> It(World); It; ++It)
	{
		if (*It)
		{
			(*It)->SetCombatEnabledForTest(false);
			(*It)->SetActorTickEnabled(false);
		}
	}

	AGlasslineRelaySite* SiteExchange = nullptr;
	AGlasslineRelaySite* SiteArray = nullptr;
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It && (*It)->GetSiteId() == EGlasslineSiteId::Exchange) { SiteExchange = *It; }
		if (*It && (*It)->GetSiteId() == EGlasslineSiteId::Array) { SiteArray = *It; }
	}
	TestNotNull(TEXT("SiteA_Exchange exists"), SiteExchange);
	TestNotNull(TEXT("SiteB_Array exists"), SiteArray);

	AGlasslineCharacter* Carrier = nullptr;
	AGlasslineCharacter* Warden = nullptr;
	for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
	{
		if (Slot.Character && Slot.Character->IsCarryingRelay()) { Carrier = Slot.Character; }
		if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Wardens && !Warden) { Warden = Slot.Character; }
	}
	TestNotNull(TEXT("Carrier exists"), Carrier);
	TestNotNull(TEXT("Warden exists"), Warden);

	if (SiteExchange && SiteArray && Carrier && Warden)
	{
		SiteExchange->ConfigureSite(EGlasslineSiteId::Exchange, 0.4f, 0.5f);
		SiteArray->ConfigureSite(EGlasslineSiteId::Array, 0.4f, 0.5f);
		Carrier->SetActorLocation(SiteArray->GetActorLocation() + FVector(-80.0f, 0.0f, 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		TestTrue(TEXT("Carrier activates Site B: Array"), SiteArray->BeginObjectiveInteraction(Carrier, EGlasslineTeam::Runners));
		for (int32 i = 0; i < 12; ++i)
		{
			Wrapper.TickTestWorld(0.05f);
		}
		TestEqual(TEXT("RelayActive targeting Array"), GS->GetMatchSnapshot().Phase, EGlasslineMatchPhase::RelayActive);
		TestEqual(TEXT("TargetSite == Array"), GS->GetMatchSnapshot().Objective.TargetSite, EGlasslineSiteId::Array);

		// Wardens cannot disable SiteA while SiteB is the active site
		Warden->SetActorLocation(SiteExchange->GetActorLocation() + FVector(80.0f, 0.0f, 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		TestFalse(TEXT("Inactive Exchange rejects Warden disable"), SiteExchange->BeginObjectiveInteraction(Warden, EGlasslineTeam::Wardens));

		// Wardens cleanly disable SiteB
		Warden->SetActorLocation(SiteArray->GetActorLocation() + FVector(80.0f, 0.0f, 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		TestTrue(TEXT("Active Array accepts Warden disable"), SiteArray->BeginObjectiveInteraction(Warden, EGlasslineTeam::Wardens));
		for (int32 i = 0; i < 14; ++i)
		{
			Wrapper.TickTestWorld(0.05f);
		}
		TestEqual(TEXT("Warden awarded point for Site B disable"), GS->GetMatchSnapshot().WardenScore, 1);
	}

	// Verify 6-round halftime swap and 6-6 -> 7-6 sudden death on 5v5 evaluator
	FGlasslineRoundEvaluator Eval;
	Eval.InitializeMatch(Rules);
	for (int32 R = 1; R <= 13; ++R)
	{
		Eval.AdvanceTick(0.1f, FGlasslineTickEvents()); // Prep -> Live
		FGlasslineTickEvents Ev;
		if (R % 2 == 1)
		{
			Ev.AliveRunners = 3;
			Ev.AliveWardens = 0;
		}
		else
		{
			Ev.AliveRunners = 0;
			Ev.AliveWardens = 3;
		}
		Eval.AdvanceTick(1.0f, Ev);
		if (R == 6)
		{
			TestEqual(TEXT("HalftimeSwap after R6"), Eval.GetSnapshot().Phase, EGlasslineMatchPhase::HalftimeSwap);
		}
		if (R < 13)
		{
			Eval.AdvanceTick(0.1f, FGlasslineTickEvents());
			if (R == 6)
			{
				TestTrue(TEXT("Sides swapped entering R7"), Eval.GetSnapshot().bSidesSwapped);
			}
		}
	}
	TestEqual(TEXT("Sudden-death complete"), Eval.GetSnapshot().Phase, EGlasslineMatchPhase::MatchComplete);
	TestEqual(TEXT("Sudden-death 7-6 Runners"), Eval.GetSnapshot().RunnerScore, 7);
	TestEqual(TEXT("Sudden-death Wardens 6"), Eval.GetSnapshot().WardenScore, 6);

	Wrapper.DestroyTestWorld(true);
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineMapEntrancesAndNavMeshAuditTest,
	"Glassline.Release.MapEntrancesAndNavMeshAudit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineMapEntrancesAndNavMeshAuditTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UWorld* World = UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/Glassline/Maps/L_Glassline_Terminal"));
	TestNotNull(TEXT("Loaded production L_Glassline_Terminal.umap"), World);
	if (!World) { return false; }

	bool bFoundExchange = false;
	bool bFoundArray = false;
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It && (*It)->GetSiteId() == EGlasslineSiteId::Exchange) { bFoundExchange = true; }
		if (*It && (*It)->GetSiteId() == EGlasslineSiteId::Array) { bFoundArray = true; }
	}
	TestTrue(TEXT("Map contains SiteA_Exchange_Relay"), bFoundExchange);
	TestTrue(TEXT("Map contains SiteB_Array_Relay"), bFoundArray);

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	TestNotNull(TEXT("NavigationSystem present"), NavSys);
	if (NavSys)
	{
		const FVector RunnerSpawn = AGlasslineTerminalBuilder::GetRunnerSpawnTransforms()[0].GetLocation();
		const FVector WardenSpawn = AGlasslineTerminalBuilder::GetWardenSpawnTransforms()[0].GetLocation();
		const FVector ExchangePoint = AGlasslineTerminalBuilder::GetExchangeSiteLocation() + FVector(-140.0f, 0.0f, 0.0f);
		const FVector ArrayPoint = AGlasslineTerminalBuilder::GetArraySiteLocation() + FVector(-160.0f, 0.0f, 10.0f);
		const FVector MaintWP = AGlasslineTerminalBuilder::GetMaintenanceTunnelWaypoint();
		const FVector SkyWP = AGlasslineTerminalBuilder::GetSkybridgeWaypoint();
		const FVector EastRampWP = AGlasslineTerminalBuilder::GetArrayEastRampWaypoint();

		UNavigationPath* RToMarket = NavSys->FindPathToLocationSynchronously(World, RunnerSpawn, AGlasslineTerminalBuilder::GetStreetMarketWaypoint());
		UNavigationPath* MarketToA = NavSys->FindPathToLocationSynchronously(World, AGlasslineTerminalBuilder::GetStreetMarketWaypoint(), ExchangePoint);
		UNavigationPath* RToService = NavSys->FindPathToLocationSynchronously(World, RunnerSpawn, AGlasslineTerminalBuilder::GetServiceStairsWaypoint());
		UNavigationPath* ServiceToA = NavSys->FindPathToLocationSynchronously(World, AGlasslineTerminalBuilder::GetServiceStairsWaypoint(), ExchangePoint);

		UNavigationPath* RToMaint = NavSys->FindPathToLocationSynchronously(World, RunnerSpawn, MaintWP);
		UNavigationPath* MaintToB = NavSys->FindPathToLocationSynchronously(World, MaintWP, ArrayPoint);
		UNavigationPath* RToSky = NavSys->FindPathToLocationSynchronously(World, RunnerSpawn, SkyWP);
		UNavigationPath* SkyToB = NavSys->FindPathToLocationSynchronously(World, SkyWP, ArrayPoint);
		UNavigationPath* WToEastRamp = NavSys->FindPathToLocationSynchronously(World, WardenSpawn, EastRampWP);
		UNavigationPath* EastRampToB = NavSys->FindPathToLocationSynchronously(World, EastRampWP, ArrayPoint);

		TestTrue(TEXT("Runner->Market->Exchange valid"), RToMarket && !RToMarket->IsPartial() && MarketToA && !MarketToA->IsPartial());
		TestTrue(TEXT("Runner->Service->Exchange valid"), RToService && !RToService->IsPartial() && ServiceToA && !ServiceToA->IsPartial());
		TestTrue(TEXT("Runner->Maintenance->Array West Ramp valid"), RToMaint && !RToMaint->IsPartial() && MaintToB && !MaintToB->IsPartial());
		TestTrue(TEXT("Runner->Skybridge->Array valid"), RToSky && !RToSky->IsPartial() && SkyToB && !SkyToB->IsPartial());
		TestTrue(TEXT("Warden->East Ramp->Array valid"), WToEastRamp && !WToEastRamp->IsPartial() && EastRampToB && !EastRampToB->IsPartial());
	}

	return true;
}
#endif // WITH_EDITOR

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineTwentyFixedSeedBotRoundsTest,
	"Glassline.Release.TwentyFixedSeedBotRounds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineTwentyFixedSeedBotRoundsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	FTestWorldWrapper Wrapper;
	TestTrue(TEXT("Create 20-round soak test world"), Wrapper.CreateTestWorld(EWorldType::Game));
	UWorld* World = Wrapper.GetTestWorld();
	if (!World) { return false; }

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

	const EGlasslineDifficultyPreset Presets[] = {
		EGlasslineDifficultyPreset::Recruit,
		EGlasslineDifficultyPreset::Standard,
		EGlasslineDifficultyPreset::Veteran
	};
	const int32 RoundCounts[] = { 6, 7, 7 }; // 20 unattended fixed-seed 5v5 rounds total

	int32 TotalRoundsCompleted = 0;
	int32 StalledRounds = 0;

	for (int32 Block = 0; Block < 3; ++Block)
	{
		FGlasslineMatchRulesConfig Rules;
		Rules.TeamSize = 5;
		Rules.PreparationSeconds = 0.08f;
		Rules.LiveSeconds = 16.0f;
		Rules.ActiveRelaySeconds = 5.0f;
		Rules.IntermissionSeconds = 0.08f;
		Rules.HalftimeSwapAfterRounds = 6;
		Rules.RoundsToWin = 7;

		GM->ConfigureMatchForSlice(Rules, true, Presets[Block], 9001 + Block * 100, 0.6f, 0.9f);
		GM->RestartFullMatch();

		int32 PrevCompleted = 0;
		for (int32 TargetInBlock = 1; TargetInBlock <= RoundCounts[Block]; ++TargetInBlock)
		{
			bool bResolved = false;
			const float Dt = 0.05f;
			// Max 25s simulated time per accelerated round (more than 16s + 5s + buffer)
			for (int32 Step = 0; Step < 520; ++Step)
			{
				Wrapper.TickTestWorld(Dt);
				const FGlasslineMatchSnapshot Snap = GS->GetMatchSnapshot();
				if (Snap.CompletedRounds > PrevCompleted)
				{
					PrevCompleted = Snap.CompletedRounds;
					TotalRoundsCompleted += 1;
					bResolved = true;
					TestNotEqual(TEXT("Round has valid winner"), Snap.LastRoundWinner, EGlasslineTeam::None);
					TestNotEqual(TEXT("Round has valid reason"), Snap.LastRoundWinReason, EGlasslineRoundWinReason::None);
					break;
				}
				if (Snap.Phase == EGlasslineMatchPhase::MatchComplete)
				{
					GM->RestartFullMatch();
					PrevCompleted = 0;
				}
			}

			if (!bResolved)
			{
				StalledRounds += 1;
				break;
			}
		}
	}

	TestEqual(TEXT("Completed all 20 unattended 5v5 fixed-seed rounds"), TotalRoundsCompleted, 20);
	TestEqual(TEXT("Zero stalled rounds across 20-round bot soak"), StalledRounds, 0);

	Wrapper.DestroyTestWorld(true);
	return (TotalRoundsCompleted == 20 && StalledRounds == 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineArmoryBalanceTest,
	"Glassline.Release.ArmoryBalance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineArmoryBalanceTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	const TArray<FGlasslineWeaponDefinition>& Armory = FGlasslineWeaponDefinition::GetArmory();
	TestEqual(TEXT("All firearm profiles present"), Armory.Num(), 24);
	TSet<EGlasslineWeaponId> Ids;
	for (const FGlasslineWeaponDefinition& Weapon : Armory)
	{
		Ids.Add(Weapon.WeaponEnumId);
		const float NearDamage = Weapon.GetTraceDamage(200.0f) * Weapon.PelletsPerShot;
		switch (Weapon.WeaponClass)
		{
		case EGlasslineWeaponClass::Pistol:
			TestEqual(TEXT("Pistol bullet removes 25 HP"), NearDamage, 25.0f);
			break;
		case EGlasslineWeaponClass::Rifle:
			TestEqual(TEXT("Rifle bullet removes 50 HP"), NearDamage, 50.0f);
			break;
		case EGlasslineWeaponClass::Sniper:
			TestEqual(TEXT("Sniper hit has 110 damage"), NearDamage, 110.0f);
			break;
		case EGlasslineWeaponClass::Shotgun:
			if (!Weapon.bAutomatic)
			{
				TestEqual(TEXT("All close pump pellets total 80 HP"), NearDamage, 80.0f);
				TestTrue(TEXT("Distant pump shots lose damage"), Weapon.GetTraceDamage(1800.0f) * Weapon.PelletsPerShot < NearDamage);
			}
			break;
		default:
			break;
		}
	}
	TestEqual(TEXT("There are no duplicate ids"), Ids.Num(), Armory.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineArmoryViewModelTest,
	"Glassline.Release.ArmoryViewModelSwap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineArmoryViewModelTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) { return false; }
	UWorld* World = Wrapper.GetTestWorld();
	AGlasslineCharacter* Character = World->SpawnActor<AGlasslineCharacter>();
	if (!TestNotNull(TEXT("Spawn armory owner"), Character)) { Wrapper.DestroyTestWorld(true); return false; }
	Character->ResetCharacterForRound(EGlasslineTeam::Runners,FTransform::Identity,false,TEXT("Armory"));
	auto* Model = Character->FindComponentByClass<UProceduralMeshComponent>();
	if (!TestNotNull(TEXT("First-person catalog mesh exists"), Model)) { Wrapper.DestroyTestWorld(true); return false; }
	Character->SetSelectedPrimaryWeapon(EGlasslineWeaponId::M50_Titan);
	TestTrue(TEXT("Titan is visibly equipped"), Model->IsVisible());
	TestFalse(TEXT("Rifle does not render over Titan"), Character->GetFirstPersonRifleMesh()->IsVisible());
	TestTrue(TEXT("Titan has a separate optical lens"), Model->GetProcMeshSection(3) != nullptr);
	const auto* TitanBody = Model->GetProcMeshSection(0);
	const double TitanLength = TitanBody ? TitanBody->SectionLocalBox.GetSize().X : 0;
	TestTrue(TEXT("Heavy sniper has a full length chassis"), TitanLength > 110);
	Character->SetSelectedPrimaryWeapon(EGlasslineWeaponId::S12_Bulwark);
	TestTrue(TEXT("Same-slot shotgun replaces sniper"), Model->IsVisible() && !Model->GetProcMeshSection(3));
	Character->SetSelectedSidearm(EGlasslineWeaponId::P45_Rook);
	Character->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);
	const auto* PistolBody = Model->GetProcMeshSection(0);
	TestTrue(TEXT("Sidearm replaces the long gun"), PistolBody && PistolBody->SectionLocalBox.GetSize().X < 35);
	Character->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
	TestEqual(TEXT("Primary restored after quick swap"), Character->GetWeaponComponent()->GetDefinition().WeaponEnumId,EGlasslineWeaponId::S12_Bulwark);
	Wrapper.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineAlternateArenasTest,
	"Glassline.Release.AlternateArenas",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineAlternateArenasTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	EGlasslineArena Next = EGlasslineArena::Terminal;
	TSet<EGlasslineArena> AvailableArenas;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		AvailableArenas.Add(Next);
		Next = AGlasslineTerminalBuilder::GetNextArena(Next);
	}
	TestEqual(TEXT("Arena picker exposes all four choices"), AvailableArenas.Num(), 4);
	TestEqual(TEXT("Arena picker wraps to Terminal"), Next, EGlasslineArena::Terminal);
	for (const EGlasslineArena Arena : { EGlasslineArena::FreightYard, EGlasslineArena::CoolingWorks, EGlasslineArena::SunbreakDistrict })
	{
		FTestWorldWrapper Wrapper;
		if (!TestTrue(TEXT("Create alternate arena world"), Wrapper.CreateTestWorld(EWorldType::Game)))
		{
			return false;
		}
		UWorld* World = Wrapper.GetTestWorld();
		TestTrue(TEXT("Build original alternate layout"), AGlasslineTerminalBuilder::BuildAlternateArena(World, Arena));
		TSet<EGlasslineSiteId> Sites;
		for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
		{
			const EGlasslineSiteId Site = It->GetSiteId();
			Sites.Add(Site);
			TestTrue(TEXT("Objective queries match the live relay actors"),
				It->GetActorLocation().Equals(AGlasslineTerminalBuilder::GetArenaSiteLocation(Arena, Site)));
		}
		TestEqual(TEXT("The map has both relay sites"), Sites.Num(), 2);
		for (const EGlasslineTeam Team : { EGlasslineTeam::Runners, EGlasslineTeam::Wardens })
		{
			TestEqual(TEXT("The map has five spawn locations for each team"),
				AGlasslineTerminalBuilder::GetArenaSpawns(Arena, Team).Num(), 5);
			for (const EGlasslineSiteId Site : Sites)
			{
				const TArray<FVector> Left = AGlasslineTerminalBuilder::GetArenaApproach(Arena, Site, Team, 0);
				const TArray<FVector> Right = AGlasslineTerminalBuilder::GetArenaApproach(Arena, Site, Team, 1);
				TestTrue(TEXT("Both teams have two distinct approaches to each relay"), !Left.IsEmpty() && !Right.IsEmpty() && Left[0] != Right[0]);
			}
		}
		Wrapper.DestroyTestWorld(true);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineVisualDefaultsTest,
	"Glassline.Release.VisualDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineVisualDefaultsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	const FGlasslinePersistedSettings Previous = UGlasslineUserSettingsLibrary::Get();
	const FString TempPath = FPaths::ProjectSavedDir() / TEXT("GlasslineVisualDefaultsTest.json");
	TestTrue(TEXT("Create legacy graphics settings"), FFileHelper::SaveStringToFile(
		TEXT("{\"version\":1,\"videoPreset\":\"Performance\",\"frameRateCap\":120,\"mouseSensitivity\":1.7}"), *TempPath));
	TestTrue(TEXT("Load legacy default profile"), UGlasslineUserSettingsLibrary::LoadFromDisk(TempPath));
	TestEqual(TEXT("Legacy default uses Visual"), UGlasslineUserSettingsLibrary::Get().VideoPreset, EGlasslineGraphicsPreset::Visual);
	TestEqual(TEXT("Legacy default caps at 60 FPS"), UGlasslineUserSettingsLibrary::Get().FrameRateCap, 60.0f);
	TestEqual(TEXT("Existing control settings retained"), UGlasslineUserSettingsLibrary::Get().MouseSensitivity, 1.7f);

	FGlasslinePersistedSettings Updated = UGlasslineUserSettingsLibrary::Get();
	Updated.VideoPreset = EGlasslineGraphicsPreset::VisualUltra;
	Updated.PreferredArena = EGlasslineArena::SunbreakDistrict;
	UGlasslineUserSettingsLibrary::SetAndSave(Updated, false, true, TempPath);
	TestTrue(TEXT("Load new Ultra profile and arena"), UGlasslineUserSettingsLibrary::LoadFromDisk(TempPath));
	TestEqual(TEXT("Ultra retains its selection"), UGlasslineUserSettingsLibrary::Get().VideoPreset, EGlasslineGraphicsPreset::VisualUltra);
	TestEqual(TEXT("Sunbreak retains its selection"), UGlasslineUserSettingsLibrary::Get().PreferredArena, EGlasslineArena::SunbreakDistrict);
	IFileManager::Get().Delete(*TempPath);
	UGlasslineUserSettingsLibrary::SetAndSave(Previous, false, false);
	return true;
}
