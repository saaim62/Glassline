#include "Misc/AutomationTest.h"

#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Match/GlasslineBenchmarkArtBuilder.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"

#if WITH_EDITOR
#include "FileHelpers.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineImportAndBuildBenchmarkTest,
	"Glassline.Art.ImportAndBuildExchangeBenchmark",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineImportAndBuildBenchmarkTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	TestTrue(TEXT("Import benchmark assets (Poly Haven, Bespoke, Audio)"), UGlasslineBenchmarkArtBuilder::ImportAllBenchmarkAssets());
	TestTrue(TEXT("Build PBR wet-puddle materials & instances"), UGlasslineBenchmarkArtBuilder::BuildPBRMaterialsAndInstances());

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

	TestTrue(TEXT("Build photorealistic Exchange benchmark in world"), UGlasslineBenchmarkArtBuilder::BuildExchangeVisualBenchmarkWorld(World));

	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		const FVector RunnerSpawn = AGlasslineTerminalBuilder::GetRunnerSpawnTransforms()[0].GetLocation();
		const FVector WardenSpawn = AGlasslineTerminalBuilder::GetWardenSpawnTransforms()[0].GetLocation();
		const FVector ExchangeLoc = AGlasslineTerminalBuilder::GetExchangeSiteLocation() + FVector(-140.0f, 0.0f, 0.0f);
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
	TestTrue(TEXT("Saved production L_Glassline_Terminal.umap"), bSaved);
	return bSaved;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineExportWeaponRefTest,
	"Glassline.Art.ExportWeaponRefFBXs",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineExportWeaponRefTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	TestTrue(TEXT("Rebuild skeletal-compatible PBR materials"), UGlasslineBenchmarkArtBuilder::BuildPBRMaterialsAndInstances());
	TestTrue(TEXT("Export Wraith and Weapon ref FBXs"), UGlasslineBenchmarkArtBuilder::ExportWeaponReferenceFBXs());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineImportCyberRifleTest,
	"Glassline.Art.ImportCyberRifle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineImportCyberRifleTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	TestTrue(TEXT("Import SKM_VX79_CyberRifle bound to SK_Weapon_Full"), UGlasslineBenchmarkArtBuilder::ImportCyberRifleSkeletalMesh());
	USkeletalMesh* Loaded = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_VX79_CyberRifle.SKM_VX79_CyberRifle"));
	USkeletalMesh* RefRifle = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Meshes/Weapon/SKM_Weapon_Full.SKM_Weapon_Full"));
	TestNotNull(TEXT("SKM_VX79_CyberRifle loads from Content/Glassline/Weapons"), Loaded);
	if (Loaded)
	{
		TestTrue(TEXT("CyberRifle has material slots bound"), Loaded->GetMaterials().Num() > 0);
		const FBoxSphereBounds NewBounds = Loaded->GetImportedBounds();
		const FBoxSphereBounds RefBounds = RefRifle ? RefRifle->GetImportedBounds() : FBoxSphereBounds();
		UE_LOG(LogTemp, Display, TEXT("CyberRifle ImportedBounds Origin=%s BoxExtent=%s | RefRifle BoxExtent=%s"),
			*NewBounds.Origin.ToString(), *NewBounds.BoxExtent.ToString(), *RefBounds.BoxExtent.ToString());
		TestTrue(TEXT("CyberRifle has full tactical rifle scale (~43cm half-extent)"),
			NewBounds.BoxExtent.GetMax() > 25.0f && NewBounds.BoxExtent.GetMax() < 70.0f);
	}
	return Loaded != nullptr;
}
#endif // WITH_EDITOR

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineCharacterAndWeaponProofTest,
	"Glassline.Art.CharacterAndWeaponProof",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineCharacterAndWeaponProofTest::RunTest(const FString& Parameters)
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
	TestNotNull(TEXT("GameMode exists"), GM);
	TestNotNull(TEXT("GameState exists"), GS);
	if (!GM || !GS)
	{
		Wrapper.DestroyTestWorld(true);
		return false;
	}

	FGlasslineMatchRulesConfig Rules;
	Rules.TeamSize = 2;
	Rules.PreparationSeconds = 0.1f;
	Rules.LiveSeconds = 30.0f;
	Rules.ActiveRelaySeconds = 10.0f;
	Rules.IntermissionSeconds = 0.2f;
	GM->ConfigureMatchForSlice(Rules, true, EGlasslineDifficultyPreset::Standard, 1337, 2.0f, 3.0f);
	GM->RestartFullMatch();
	Wrapper.TickTestWorld(0.15f);

	AGlasslineCharacter* RunnerChar = nullptr;
	AGlasslineCharacter* WardenChar = nullptr;
	for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
	{
		if (!Slot.Character)
		{
			continue;
		}
		if (Slot.CurrentTeam == EGlasslineTeam::Runners && !RunnerChar)
		{
			RunnerChar = Slot.Character;
		}
		else if (Slot.CurrentTeam == EGlasslineTeam::Wardens && !WardenChar)
		{
			WardenChar = Slot.Character;
		}
	}

	TestNotNull(TEXT("Runner character exists"), RunnerChar);
	TestNotNull(TEXT("Warden character exists"), WardenChar);
	if (!RunnerChar || !WardenChar)
	{
		Wrapper.DestroyTestWorld(true);
		return false;
	}

	// 1. Distinct team silhouettes & rigged non-T-pose third person meshes
	const USkeletalMesh* Runner3PMesh = RunnerChar->GetMesh() ? RunnerChar->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	const USkeletalMesh* Warden3PMesh = WardenChar->GetMesh() ? WardenChar->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	TestNotNull(TEXT("Runner has rigged 3P human skeletal mesh"), Runner3PMesh);
	TestNotNull(TEXT("Warden has rigged 3P human skeletal mesh"), Warden3PMesh);
	TestTrue(TEXT("Runners and Wardens use distinct skeletal mesh silhouettes"), Runner3PMesh != Warden3PMesh);

	// 2. First-person arms + gloves + rigged rifle attached cleanly
	TestNotNull(TEXT("FP Arms skeletal mesh bound"), RunnerChar->GetFirstPersonArmsMesh()->GetSkeletalMeshAsset());
	TestNotNull(TEXT("FP Gloves skeletal mesh bound"), RunnerChar->GetFirstPersonGlovesMesh()->GetSkeletalMeshAsset());
	TestNotNull(TEXT("FP Rigged Rifle skeletal mesh bound"), RunnerChar->GetFirstPersonRifleMesh()->GetSkeletalMeshAsset());

	// 3. Prove 3P bot states: idle -> walk -> strafe -> crouch -> aim (pause AI steering cleanly during deterministic pose assertions)
	if (AGlasslineBotController* WardenBot = Cast<AGlasslineBotController>(WardenChar->GetController()))
	{
		WardenBot->SetCombatEnabledForTest(false);
		WardenBot->SetActorTickEnabled(false);
	}
	WardenChar->EndADS();
	WardenChar->EndCrouchInput();
	if (UCharacterMovementComponent* Move = WardenChar->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	for (int32 i = 0; i < 8; ++i)
	{
		Wrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Bot Idle animation active (not T-pose)"), WardenChar->GetActiveThirdPersonAnimName().Contains(TEXT("Idle")));

	// Walk forward
	for (int32 i = 0; i < 8; ++i)
	{
		WardenChar->MoveForwardInput(1.0f);
		Wrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Bot Walk Forward animation active"), WardenChar->GetActiveThirdPersonAnimName().Contains(TEXT("Jog_Fwd")));

	// Let velocity settle cleanly, then strafe right
	if (UCharacterMovementComponent* Move = WardenChar->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	Wrapper.TickTestWorld(0.05f);
	for (int32 i = 0; i < 8; ++i)
	{
		WardenChar->MoveRightInput(1.0f);
		Wrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Bot Strafe Right animation active"), WardenChar->GetActiveThirdPersonAnimName().Contains(TEXT("Jog_Right")));

	// Aim stationary + Crouch
	if (UCharacterMovementComponent* Move = WardenChar->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	WardenChar->BeginADS();
	WardenChar->BeginCrouchInput();
	for (int32 i = 0; i < 4; ++i)
	{
		Wrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Bot Crouched state active"), WardenChar->bIsCrouched);
	TestTrue(TEXT("Bot Aim animation active"), WardenChar->GetActiveThirdPersonAnimName().Contains(TEXT("RMB")));

	// 4. Prove 1P player states: equip (after reset), ADS aim, fire, reload (pause RunnerBot tick so AI doesn't override manual ADS)
	if (AGlasslineBotController* RunnerBot = Cast<AGlasslineBotController>(RunnerChar->GetController()))
	{
		RunnerBot->SetCombatEnabledForTest(false);
		RunnerBot->SetActorTickEnabled(false);
	}
	TestTrue(TEXT("Player initial FP anim populated (Equip/Draw)"), RunnerChar->IsFirstPersonRigAnimated());
	RunnerChar->BeginADS();
	if (UCharacterMovementComponent* RunnerMove = RunnerChar->GetCharacterMovement())
	{
		RunnerMove->StopMovementImmediately();
	}
	for (int32 i = 0; i < 6; ++i)
	{
		Wrapper.TickTestWorld(0.05f);
	}
	TestTrue(TEXT("Player ADS pose active"), RunnerChar->GetActiveFirstPersonAnimName().Contains(TEXT("ADS")));

	FRandomStream ShotRng(12);
	TestTrue(TEXT("Player fire shot succeeds"), RunnerChar->FireWeaponOnce(&ShotRng));
	TestTrue(TEXT("Player fire anim triggered"), RunnerChar->GetActiveFirstPersonAnimName().Contains(TEXT("Fire")));
	RunnerChar->EndADS();

	TestTrue(TEXT("Player reload starts"), RunnerChar->StartWeaponReload());
	TestTrue(TEXT("Player reload anim active"), RunnerChar->GetActiveFirstPersonAnimName().Contains(TEXT("Reload")));

	// Verify Graphics Preset diagnostics work cleanly
	UGlasslineGraphicsPresetLibrary::ApplyPreset(EGlasslineGraphicsPreset::Visual, false);
	const FGlasslineRenderingDiagnostics VisualDiag = UGlasslineGraphicsPresetLibrary::CollectRenderingDiagnostics();
	TestEqual(TEXT("Visual preset screen percentage == 75"), VisualDiag.ScreenPercentage, 75.0f);
	TestEqual(TEXT("Visual preset Software Lumen GI active"), VisualDiag.DynamicGlobalIlluminationMethod, 1);
	TestEqual(TEXT("Visual preset Lumen HWRT == 0"), VisualDiag.LumenHardwareRayTracingCVar, 0);

	UGlasslineGraphicsPresetLibrary::ApplyPreset(EGlasslineGraphicsPreset::Performance, false);
	const FGlasslineRenderingDiagnostics PerfDiag = UGlasslineGraphicsPresetLibrary::CollectRenderingDiagnostics();
	TestEqual(TEXT("Performance preset screen percentage == 67"), PerfDiag.ScreenPercentage, 67.0f);
	TestEqual(TEXT("Performance preset Lumen GI disabled for 120 FPS target"), PerfDiag.DynamicGlobalIlluminationMethod, 0);

	Wrapper.DestroyTestWorld(true);
	return true;
}
