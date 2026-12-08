#include "Misc/AutomationTest.h"

#include "AI/GlasslineBotController.h"
#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Contracts/GlasslineCombatContract.h"
#include "Contracts/GlasslineMatchContract.h"
#include "Contracts/GlasslineTypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"

namespace GlasslineQASliceHelpers
{
	void SetAllBotsCombatEnabled(UWorld* World, bool bEnabled)
	{
		for (TActorIterator<AGlasslineBotController> It(World); It; ++It)
		{
			if (*It)
			{
				(*It)->SetCombatEnabledForTest(bEnabled);
			}
		}
	}

	int32 CountDroppedRelays(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AGlasslineDroppedRelay> It(World); It; ++It)
		{
			if (*It && IsValid(*It) && !(*It)->IsActorBeingDestroyed())
			{
				++Count;
			}
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineQASliceIndependentAuditTest,
	"Glassline.QA.SliceIndependentAudit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineQASliceIndependentAuditTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	// --- Audit (d): Verify saved terminal map and Phase 2a top-down capture exist on disk and are non-empty ---
	{
		const FString MapDiskPath = FPaths::ConvertRelativePathToFull(
			FPaths::ProjectContentDir() / TEXT("Glassline/Maps/L_Glassline_Terminal.umap"));
		const bool bMapExists = IFileManager::Get().FileExists(*MapDiskPath);
		const int64 MapSize = IFileManager::Get().FileSize(*MapDiskPath);
		TestTrue(TEXT("L_Glassline_Terminal.umap exists on disk"), bMapExists);
		TestTrue(TEXT("L_Glassline_Terminal.umap is non-empty"), MapSize > 0);

		const FString TopDownPngPath = FPaths::ConvertRelativePathToFull(
			FPaths::ProjectDir() / TEXT("Docs/Evidence/Phase2a/Exchange_TopDown.png"));
		const bool bPngExists = IFileManager::Get().FileExists(*TopDownPngPath);
		const int64 PngSize = IFileManager::Get().FileSize(*TopDownPngPath);
		TestTrue(TEXT("Exchange_TopDown.png exists on disk"), bPngExists);
		TestTrue(TEXT("Exchange_TopDown.png is non-empty"), PngSize > 0);
	}

	FTestWorldWrapper Wrapper;
	TestTrue(TEXT("Create QA test world"), Wrapper.CreateTestWorld(EWorldType::Game));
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

	FGlasslineMatchRulesConfig Rules;
	Rules.TeamSize = 2;
	Rules.PreparationSeconds = 0.2f;
	Rules.LiveSeconds = 35.0f;
	Rules.ActiveRelaySeconds = 10.0f;
	Rules.IntermissionSeconds = 0.3f;
	Rules.HalftimeSwapAfterRounds = 6;
	Rules.RoundsToWin = 7;

	GM->ConfigureMatchForSlice(Rules, true /*bInBotOnlyMatch*/, EGlasslineDifficultyPreset::Standard, 2026, 0.5f, 4.0f);
	GM->RestartFullMatch();
	GlasslineQASliceHelpers::SetAllBotsCombatEnabled(World, false);

	const float Dt = 0.05f;

	// --- Audit (a): Dropped-relay recovery and subsequent Exchange activation ---
	{
		// Advance into Live phase
		for (int32 Step = 0; Step < 20 && GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::Preparation; ++Step)
		{
			Wrapper.TickTestWorld(Dt);
		}
		TestEqual(TEXT("Audit (a): Entered Live phase"), GS->GetMatchSnapshot().Phase, EGlasslineMatchPhase::Live);

		AGlasslineCharacter* Carrier = nullptr;
		AGlasslineCharacter* SecondRunner = nullptr;
		for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
		{
			if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Runners)
			{
				if (Slot.Character->IsCarryingRelay())
				{
					Carrier = Slot.Character;
				}
				else
				{
					SecondRunner = Slot.Character;
				}
			}
		}
		TestNotNull(TEXT("Audit (a): Runner carrier found"), Carrier);
		TestNotNull(TEXT("Audit (a): 2nd Runner found"), SecondRunner);

		if (Carrier && SecondRunner)
		{
			const FVector CarrierSpawnLoc = Carrier->GetActorLocation();
			// Let the Runner carrier walk out into Live and separate > 300cm from the 2nd Runner
			for (int32 Step = 0; Step < 80; ++Step)
			{
				Wrapper.TickTestWorld(Dt);
				const float WalkedDist = FVector::Dist2D(Carrier->GetActorLocation(), CarrierSpawnLoc);
				const float Separation = FVector::Dist2D(Carrier->GetActorLocation(), SecondRunner->GetActorLocation());
				if (WalkedDist > 450.0f && Separation > 320.0f)
				{
					break;
				}
			}
			TestEqual(TEXT("Audit (a): Still in Live phase before carrier elimination"), GS->GetMatchSnapshot().Phase, EGlasslineMatchPhase::Live);

			// Eliminate ONLY the carrier via IGlasslineDamageable::ApplyGlasslineDamage
			IGlasslineDamageable* DamageableCarrier = Carrier;
			FGlasslineDamageSpec Lethal;
			Lethal.BaseDamage = 200.0f;
			Lethal.InstigatorTeam = EGlasslineTeam::Wardens;
			const FGlasslineDamageResult DmgResult = DamageableCarrier->ApplyGlasslineDamage(Lethal);

			TestTrue(TEXT("Audit (a): Carrier eliminated by ApplyGlasslineDamage"), DmgResult.bEliminated && !Carrier->IsCombatAlive());
			TestTrue(TEXT("Audit (a): 2nd Runner remains alive"), SecondRunner->IsCombatAlive());
			TestEqual(TEXT("Audit (a): AGlasslineDroppedRelay spawned"), GlasslineQASliceHelpers::CountDroppedRelays(World), 1);

			// Tick once so GameMode updates snapshot with Dropped state
			Wrapper.TickTestWorld(Dt);
			TestEqual(TEXT("Audit (a): Objective RelayState == Dropped"), GS->GetMatchSnapshot().Objective.RelayState, EGlasslineRelayState::Dropped);

			// Tick and verify the 2nd Runner autonomously paths to recover the dropped relay
			bool bRecovered = false;
			for (int32 Step = 0; Step < 400; ++Step)
			{
				Wrapper.TickTestWorld(Dt);
				if (SecondRunner->IsCarryingRelay() && GlasslineQASliceHelpers::CountDroppedRelays(World) == 0)
				{
					bRecovered = true;
					break;
				}
			}
			TestTrue(TEXT("Audit (a): 2nd Runner recovered dropped relay and AGlasslineDroppedRelay destroyed"), bRecovered);

			// Tick and verify the 2nd Runner activates the Relay at Exchange
			bool bActivatedAtExchange = false;
			for (int32 Step = 0; Step < 500; ++Step)
			{
				Wrapper.TickTestWorld(Dt);
				const FGlasslineMatchSnapshot Snap = GS->GetMatchSnapshot();
				if (Snap.Phase == EGlasslineMatchPhase::RelayActive)
				{
					bActivatedAtExchange = (Snap.Objective.TargetSite == EGlasslineSiteId::Exchange);
					break;
				}
			}
			TestTrue(TEXT("Audit (a): 2nd Runner activated Relay at Exchange"), bActivatedAtExchange);
		}
	}

	// Reset match cleanly before Audits (b) and (c)
	GM->RestartFullMatch();
	GlasslineQASliceHelpers::SetAllBotsCombatEnabled(World, false);
	for (int32 Step = 0; Step < 20 && GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::Preparation; ++Step)
	{
		Wrapper.TickTestWorld(Dt);
	}
	TestEqual(TEXT("Audit (b/c): Entered Live phase after clean reset"), GS->GetMatchSnapshot().Phase, EGlasslineMatchPhase::Live);

	// --- Audit (b): Occluded-sight enforcement across Cover_CentralSpineBlock and open LOS ---
	{
		AGlasslineCharacter* RunnerChar = nullptr;
		AGlasslineCharacter* WardenChar = nullptr;
		AGlasslineBotController* RunnerBot = nullptr;
		AGlasslineBotController* WardenBot = nullptr;

		for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
		{
			if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Runners && !RunnerChar)
			{
				RunnerChar = Slot.Character;
				RunnerBot = Cast<AGlasslineBotController>(Slot.Controller);
			}
			else if (Slot.Character && Slot.CurrentTeam == EGlasslineTeam::Wardens && !WardenChar)
			{
				WardenChar = Slot.Character;
				WardenBot = Cast<AGlasslineBotController>(Slot.Controller);
			}
		}

		TestNotNull(TEXT("Audit (b): RunnerBot exists"), RunnerBot);
		TestNotNull(TEXT("Audit (b): WardenBot exists"), WardenBot);
		if (RunnerChar && WardenChar && RunnerBot && WardenBot)
		{
			// Opposite sides of Cover_CentralSpineBlock (-1100, 0, 150)
			RunnerChar->SetActorLocation(FVector(-1450.0f, 0.0f, 110.0f), false, nullptr, ETeleportType::TeleportPhysics);
			RunnerBot->SetControlRotation(FRotator(0.0f, 0.0f, 0.0f)); // +X
			WardenChar->SetActorLocation(FVector(-750.0f, 0.0f, 110.0f), false, nullptr, ETeleportType::TeleportPhysics);
			WardenBot->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f)); // -X

			TestFalse(TEXT("Audit (b): RunnerBot sight occluded by Cover_CentralSpineBlock"), RunnerBot->HasUnobstructedSightTo(WardenChar));
			TestFalse(TEXT("Audit (b): WardenBot sight occluded by Cover_CentralSpineBlock"), WardenBot->HasUnobstructedSightTo(RunnerChar));

			// Open line-of-sight
			RunnerChar->SetActorLocation(FVector(-1450.0f, -900.0f, 110.0f), false, nullptr, ETeleportType::TeleportPhysics);
			RunnerBot->SetControlRotation(FRotator(0.0f, 0.0f, 0.0f)); // +X
			WardenChar->SetActorLocation(FVector(-950.0f, -900.0f, 110.0f), false, nullptr, ETeleportType::TeleportPhysics);
			WardenBot->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f)); // -X

			TestTrue(TEXT("Audit (b): RunnerBot has unobstructed sight in open LOS"), RunnerBot->HasUnobstructedSightTo(WardenChar));
			TestTrue(TEXT("Audit (b): WardenBot has unobstructed sight in open LOS"), WardenBot->HasUnobstructedSightTo(RunnerChar));
		}
	}

	// --- Audit (c): Weapon-swap reload cancellation ---
	{
		AGlasslineCharacter* Shooter = nullptr;
		for (const FGlasslineParticipantSlot& Slot : GM->GetParticipantSlots())
		{
			if (Slot.Character && Slot.Character->IsCombatAlive())
			{
				Shooter = Slot.Character;
				break;
			}
		}
		TestNotNull(TEXT("Audit (c): Shooter exists"), Shooter);
		if (Shooter && Shooter->GetWeaponComponent())
		{
			UGlasslineWeaponComponent* Weapon = Shooter->GetWeaponComponent();
			FRandomStream ShotRng(1234);

			for (int32 i = 0; i < 4; ++i)
			{
				TestTrue(TEXT("Audit (c): Fired shot"), Shooter->FireWeaponOnce(&ShotRng));
				Wrapper.TickTestWorld(0.11f);
			}
			TestEqual(TEXT("Audit (c): Mag == 26 after 4 shots"), Weapon->GetAmmoState().MagazineAmmo, 26);
			TestEqual(TEXT("Audit (c): Reserve == 90 after 4 shots"), Weapon->GetAmmoState().ReserveAmmo, 90);

			TestTrue(TEXT("Audit (c): Start weapon reload"), Shooter->StartWeaponReload());
			TestTrue(TEXT("Audit (c): Reloading active immediately"), Weapon->GetAmmoState().bReloading);

			Wrapper.TickTestWorld(0.6f);
			TestTrue(TEXT("Audit (c): Still reloading at 0.6s"), Weapon->GetAmmoState().bReloading);

			Shooter->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);
			const FGlasslineWeaponAmmoState PostSwap = Weapon->GetAmmoState();
			TestFalse(TEXT("Audit (c): bReloading == false after swap"), PostSwap.bReloading);
			TestEqual(TEXT("Audit (c): MagazineAmmo == 26 preserved after swap"), PostSwap.MagazineAmmo, 26);
			TestEqual(TEXT("Audit (c): ReserveAmmo == 90 preserved after swap"), PostSwap.ReserveAmmo, 90);
		}
	}

	Wrapper.DestroyTestWorld(true);
	return true;
}
