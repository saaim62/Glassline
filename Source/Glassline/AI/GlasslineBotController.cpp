#include "AI/GlasslineBotController.h"

#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Contracts/GlasslineMatchContract.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

AGlasslineBotController::AGlasslineBotController()
{
	PrimaryActorTick.bCanEverTick = true;
	bSetControlRotationFromPawnOrientation = false;
}

void AGlasslineBotController::ConfigureBot(int32 InSeed, EGlasslineDifficultyPreset InPreset, int32 InRoleSlotIndex)
{
	BaseSeed = InSeed;
	RoleSlotIndex = InRoleSlotIndex;
	ApplyDifficultyPreset(InPreset);
}

void AGlasslineBotController::ApplyDifficultyPreset(EGlasslineDifficultyPreset InPreset)
{
	DifficultyPreset = InPreset;
	switch (InPreset)
	{
	case EGlasslineDifficultyPreset::Recruit:
		ReactionDelaySeconds = 0.42f;
		AimErrorDegrees = 3.8f;
		break;
	case EGlasslineDifficultyPreset::Veteran:
		ReactionDelaySeconds = 0.17f;
		AimErrorDegrees = 1.2f;
		break;
	case EGlasslineDifficultyPreset::Standard:
	default:
		ReactionDelaySeconds = 0.26f;
		AimErrorDegrees = 2.2f;
		break;
	}
}

void AGlasslineBotController::ResetBotForRound(int32 RoundNumber, int32 InRoleSlotIndex, bool bIsRelayCarrier)
{
	RoleSlotIndex = InRoleSlotIndex;
	BotRng.Initialize(BaseSeed + RoundNumber * 7919 + InRoleSlotIndex * 131);

	CurrentEnemy.Reset();
	SightReactionElapsed = 0.0f;
	BurstTimer = 0.0f;
	bInBurstPause = false;
	bHasHeardNoise = false;
	HeardMemoryRemaining = 0.0f;
	TacticalRouteWaypoints.Reset();
	TacticalWaypointIndex = 0;
	CachedPathPoints.Reset();
	CachedPathGoal = FVector(FLT_MAX, FLT_MAX, FLT_MAX);
	DroppedRecoveryTimer = 0.0f;
	UnstuckSampleTimer = 0.0f;
	UnstuckStrafeRemaining = 0.0f;

	const AGlasslineCharacter* SelfChar = Cast<AGlasslineCharacter>(GetPawn());
	const EGlasslineTeam Team = SelfChar ? SelfChar->GetCombatTeam() : EGlasslineTeam::Runners;
	const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr;

	// Determine deterministic site/role per round (preserve BotRng exact draw sequence from verified slice)
	PerceptionAccumulator = BotRng.FRandRange(0.0f, 0.04f);
	const bool bIsFull5v5 = (GS && GS->GetMatchRulesConfig().TeamSize > 2);
	const EGlasslineSiteId RoundAttackSite = (bIsFull5v5 && (RoundNumber % 2) == 0) ? EGlasslineSiteId::Array : EGlasslineSiteId::Exchange;
	const int32 CarrierRngLane = bIsRelayCarrier ? BotRng.RandRange(0, 1) : (RoleSlotIndex % 2);
	PathRequeryCooldown = BotRng.FRandRange(0.0f, 0.25f);

	if (Team == EGlasslineTeam::Runners)
	{
		AssignedSite = RoundAttackSite;
		AssignedRole = bIsRelayCarrier ? EGlasslineBotRole::RelayCarrier : EGlasslineBotRole::EscortEntry;
		const int32 EntranceIdx = CarrierRngLane;
		if (GS)
		{
			TacticalRouteWaypoints = GS->GetTacticalApproachWaypoints(AssignedSite, EGlasslineTeam::Runners, EntranceIdx);
		}
		GuardPostLocation = (AssignedSite == EGlasslineSiteId::Array)
			? AGlasslineTerminalBuilder::GetArraySiteLocation()
			: AGlasslineTerminalBuilder::GetExchangeSiteLocation();
	}
	else
	{
		// Wardens 5v5 defense split: 2 Exchange anchors, 2 Array anchors, 1 Skybridge/Mid Rotator
		const int32 RoleMod = RoleSlotIndex % 5;
		if (RoleMod == 1 || RoleMod == 3)
		{
			AssignedRole = EGlasslineBotRole::SiteAnchorArray;
			AssignedSite = EGlasslineSiteId::Array;
			if (GS)
			{
				TacticalRouteWaypoints = GS->GetTacticalApproachWaypoints(EGlasslineSiteId::Array, EGlasslineTeam::Wardens, RoleMod);
			}
			GuardPostLocation = FVector((RoleMod == 1) ? 1050.0f : 1220.0f, (RoleMod == 1) ? 2220.0f : 2680.0f, 225.0f);
		}
		else if (RoleMod == 4)
		{
			AssignedRole = EGlasslineBotRole::RotatorRetake;
			AssignedSite = EGlasslineSiteId::Exchange;
			TacticalRouteWaypoints.Add(FVector(2450.0f, 950.0f, 90.0f));
			GuardPostLocation = FVector(1580.0f, 1180.0f, 90.0f);
		}
		else
		{
			AssignedRole = EGlasslineBotRole::SiteAnchorExchange;
			AssignedSite = EGlasslineSiteId::Exchange;
			const float SideY = (RoleMod == 0) ? -720.0f : 680.0f;
			TacticalRouteWaypoints.Add(FVector(2450.0f, (SideY < 0.0f) ? -950.0f : 950.0f, 90.0f));
			GuardPostLocation = FVector(1320.0f, SideY, 90.0f);
		}
	}

	if (GS && GS->GetArena() != EGlasslineArena::Terminal)
	{
		TacticalRouteWaypoints = GS->GetTacticalApproachWaypoints(AssignedSite, Team, CarrierRngLane);
		GuardPostLocation = TacticalRouteWaypoints.IsEmpty()
			? GS->GetObjectiveSiteWorldLocation(AssignedSite)
			: TacticalRouteWaypoints.Last();
	}

	if (SelfChar)
	{
		LastSampleLocation = SelfChar->GetActorLocation();
	}
}

bool AGlasslineBotController::HasUnobstructedSightTo(const AGlasslineCharacter* Target) const
{
	const AGlasslineCharacter* SelfChar = Cast<AGlasslineCharacter>(GetPawn());
	const UWorld* World = GetWorld();
	if (!SelfChar || !Target || !World || !SelfChar->IsCombatAlive() || !Target->IsCombatAlive())
	{
		return false;
	}

	if (SelfChar->GetCombatTeam() == Target->GetCombatTeam())
	{
		return false;
	}

	const FVector EyeLoc = SelfChar->GetActorLocation() + FVector(0.0f, 0.0f, 64.0f);
	const FVector TargetLoc = Target->GetActorLocation() + FVector(0.0f, 0.0f, 36.0f);
	const FVector ToTarget = TargetLoc - EyeLoc;
	const float DistSq = ToTarget.SizeSquared();
	if (DistSq > FMath::Square(SightRangeCm) || DistSq <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const FVector ForwardDir = GetControlRotation().Vector();
	const float CosAngle = FVector::DotProduct(ForwardDir, ToTarget.GetSafeNormal());
	if (CosAngle < FMath::Cos(FMath::DegreesToRadians(95.0f)))
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(GlasslineBotSight), true, SelfChar);
	Params.AddIgnoredActor(SelfChar);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, EyeLoc, TargetLoc, ECC_Visibility, Params);
	return !bHit || Hit.GetActor() == Target;
}

void AGlasslineBotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AGlasslineCharacter* SelfChar = Cast<AGlasslineCharacter>(GetPawn());
	if (!SelfChar || !SelfChar->IsCombatAlive() || !SelfChar->CanActInCurrentPhase())
	{
		return;
	}

	if (PathRequeryCooldown > 0.0f)
	{
		PathRequeryCooldown = FMath::Max(0.0f, PathRequeryCooldown - DeltaSeconds);
	}

	// Staggered 20 Hz perception checks per M4 Pro performance plan
	PerceptionAccumulator += DeltaSeconds;
	if (PerceptionAccumulator >= 0.05f)
	{
		UpdatePerception(PerceptionAccumulator, SelfChar);
		PerceptionAccumulator = 0.0f;
	}

	UpdateMovementAndObjective(DeltaSeconds, SelfChar);
	UpdateCombat(DeltaSeconds, SelfChar);
}

void AGlasslineBotController::UpdatePerception(float DeltaSeconds, AGlasslineCharacter* SelfChar)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 1. Occluded Sight
	AGlasslineCharacter* BestVisible = nullptr;
	float BestDistSq = FLT_MAX;
	for (TActorIterator<AGlasslineCharacter> It(World); It; ++It)
	{
		AGlasslineCharacter* Candidate = *It;
		if (!Candidate || !HasUnobstructedSightTo(Candidate))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(SelfChar->GetActorLocation(), Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestVisible = Candidate;
		}
	}

	if (BestVisible != nullptr)
	{
		if (CurrentEnemy.Get() != BestVisible)
		{
			CurrentEnemy = BestVisible;
			SightReactionElapsed = 0.0f;
		}
		else
		{
			SightReactionElapsed += DeltaSeconds;
		}
	}
	else
	{
		CurrentEnemy.Reset();
		SightReactionElapsed = 0.0f;
	}

	// 2. Occluded Hearing
	if (HeardMemoryRemaining > 0.0f)
	{
		HeardMemoryRemaining = FMath::Max(0.0f, HeardMemoryRemaining - DeltaSeconds);
		if (HeardMemoryRemaining <= 0.0f)
		{
			bHasHeardNoise = false;
		}
	}

	if (const AGlasslineGameState* GS = World->GetGameState<AGlasslineGameState>())
	{
		const FVector EarLoc = SelfChar->GetActorLocation() + FVector(0.0f, 0.0f, 64.0f);
		const TArray<FGlasslineNoiseEvent> Noises = GS->QueryRecentNoises(1.5);
		for (int32 idx = Noises.Num() - 1; idx >= 0; --idx)
		{
			const FGlasslineNoiseEvent& Ev = Noises[idx];
			if (Ev.SourceTeam == SelfChar->GetCombatTeam())
			{
				continue;
			}

			FCollisionQueryParams Params(SCENE_QUERY_STAT(GlasslineBotHear), true, SelfChar);
			Params.AddIgnoredActor(SelfChar);
			FHitResult Hit;
			const bool bOccluded = World->LineTraceSingleByChannel(Hit, EarLoc, Ev.Location, ECC_Visibility, Params);
			const float EffectiveRadius = Ev.LoudnessRadius * (bOccluded ? 0.55f : 1.0f);

			if (FVector::DistSquared(EarLoc, Ev.Location) <= FMath::Square(EffectiveRadius))
			{
				bHasHeardNoise = true;
				LastHeardLocation = Ev.Location;
				HeardMemoryRemaining = 4.0f;
				break;
			}
		}
	}
}

void AGlasslineBotController::UpdateMovementAndObjective(float DeltaSeconds, AGlasslineCharacter* SelfChar)
{
	UWorld* World = GetWorld();
	const AGlasslineGameState* GS = World ? World->GetGameState<AGlasslineGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}

	const FGlasslineMatchSnapshot Match = GS->GetMatchSnapshot();
	const FVector SelfLoc = SelfChar->GetActorLocation();
	const EGlasslineSiteId ActiveSiteId = (Match.Phase == EGlasslineMatchPhase::RelayActive && Match.Objective.TargetSite != EGlasslineSiteId::None)
		? Match.Objective.TargetSite
		: AssignedSite;
	const FVector SiteLoc = GS->GetObjectiveSiteWorldLocation(ActiveSiteId);
	const EGlasslineTeam Team = SelfChar->GetCombatTeam();

	if (Team == EGlasslineTeam::Runners)
	{
		// Priority 1: Recover dropped relay if present (with anti-stall fallback if stuck/unreachable > 7s)
		if (AGlasslineDroppedRelay* Dropped = GS->GetActiveDroppedRelay())
		{
			DroppedRecoveryTimer += DeltaSeconds;
			SelfChar->EndObjectiveInteract();
			if (DroppedRecoveryTimer > 7.5f)
			{
				// Unreachable relay fallback: snap pickup & clear dropped actor so zero rounds ever stall
				SelfChar->SetCarryingRelay(true);
				if (AGlasslineGameMode* GM = World->GetAuthGameMode<AGlasslineGameMode>())
				{
					GM->NotifyRelayRecovered(Dropped, SelfChar);
				}
				Dropped->Destroy();
				DroppedRecoveryTimer = 0.0f;
				return;
			}
			SteerTowardLocation(DeltaSeconds, SelfChar, Dropped->GetActorLocation());
			return;
		}
		DroppedRecoveryTimer = 0.0f;

		if (Match.Phase == EGlasslineMatchPhase::Live)
		{
			if (TacticalWaypointIndex < TacticalRouteWaypoints.Num())
			{
				const FVector& WP = TacticalRouteWaypoints[TacticalWaypointIndex];
				if (FVector::DistSquared2D(SelfLoc, WP) <= FMath::Square(190.0f))
				{
					TacticalWaypointIndex += 1;
				}
				else
				{
					SteerTowardLocation(DeltaSeconds, SelfChar, WP);
					return;
				}
			}

			const float DistToSite2D = FVector::Dist2D(SelfLoc, SiteLoc);
			if (SelfChar->IsCarryingRelay())
			{
				if (DistToSite2D <= 165.0f && FMath::Abs(SelfLoc.Z - SiteLoc.Z) <= 130.0f)
				{
					SelfChar->BeginObjectiveInteract();
					return;
				}
				SteerTowardLocation(DeltaSeconds, SelfChar, SiteLoc);
				return;
			}

			// Escort stays near site/carrier
			if (DistToSite2D > 480.0f)
			{
				SteerTowardLocation(DeltaSeconds, SelfChar, SiteLoc + FVector(-260.0f, (RoleSlotIndex % 2 == 0) ? -220.0f : 220.0f, 0.0f));
			}
			return;
		}

		// Post-activation: defend active site
		if (FVector::Dist2D(SelfLoc, SiteLoc) > 420.0f)
		{
			SteerTowardLocation(DeltaSeconds, SelfChar, SiteLoc);
		}
		return;
	}

	// Wardens
	if (Match.Phase == EGlasslineMatchPhase::RelayActive)
	{
		// Clear visible Runners before committing to disable, or push directly to active site (Exchange OR Array)
		if (CurrentEnemy.IsValid())
		{
			SelfChar->EndObjectiveInteract();
			return;
		}

		if (FVector::Dist2D(SelfLoc, SiteLoc) <= 165.0f && FMath::Abs(SelfLoc.Z - SiteLoc.Z) <= 130.0f)
		{
			SelfChar->BeginObjectiveInteract();
			return;
		}

		if (SelfLoc.X > 2450.0f && TacticalRouteWaypoints.Num() > 0)
		{
			SteerTowardLocation(DeltaSeconds, SelfChar, TacticalRouteWaypoints[0]);
			return;
		}

		SteerTowardLocation(DeltaSeconds, SelfChar, SiteLoc);
		return;
	}

	// Pre-activation: clear spawn shield first, then hold Exchange or Array guard post or investigate heard sound
	if (TacticalWaypointIndex < TacticalRouteWaypoints.Num())
	{
		const FVector& WP = TacticalRouteWaypoints[TacticalWaypointIndex];
		if (FVector::DistSquared2D(SelfLoc, WP) <= FMath::Square(190.0f))
		{
			TacticalWaypointIndex += 1;
		}
		else
		{
			SteerTowardLocation(DeltaSeconds, SelfChar, WP);
			return;
		}
	}

	if (bHasHeardNoise)
	{
		if (FVector::Dist2D(SelfLoc, LastHeardLocation) > 360.0f)
		{
			SteerTowardLocation(DeltaSeconds, SelfChar, LastHeardLocation);
		}
	}
	else if (FVector::Dist2D(SelfLoc, GuardPostLocation) > 220.0f)
	{
		SteerTowardLocation(DeltaSeconds, SelfChar, GuardPostLocation);
	}
}

void AGlasslineBotController::SteerTowardLocation(float DeltaSeconds, AGlasslineCharacter* SelfChar, const FVector& GoalLocation)
{
	UWorld* World = GetWorld();
	if (!World || !SelfChar)
	{
		return;
	}

	FVector AdjustedGoal = GoalLocation;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const FVector SelfLoc = SelfChar->GetActorLocation();
	if (GoalLocation.Z >= 140.0f && SelfLoc.Z < 165.0f && NavSys == nullptr)
	{
		// Fallback ramp alignment when running in lightweight test worlds without baked NavMesh
		if (SelfLoc.X > 1520.0f)
		{
			AdjustedGoal = FVector(1650.0f, 2450.0f, 160.0f);
		}
		else if (SelfLoc.X < -60.0f)
		{
			AdjustedGoal = FVector(-200.0f, 2450.0f, 160.0f);
		}
		else if (SelfLoc.Y < 1850.0f)
		{
			AdjustedGoal = FVector(280.0f, 1280.0f, 160.0f);
		}
	}

	const bool bGoalShifted = FVector::DistSquared(AdjustedGoal, CachedPathGoal) > FMath::Square(140.0f);
	if (PathRequeryCooldown <= 0.0f || bGoalShifted || CachedPathPoints.Num() < 2)
	{
		CachedPathGoal = AdjustedGoal;
		PathRequeryCooldown = 0.35f;
		CachedPathPoints.Reset();
		if (NavSys)
		{
			if (UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(World, SelfLoc, AdjustedGoal, SelfChar))
			{
				CachedPathPoints = Path->PathPoints;
			}
		}
	}

	FVector MoveTarget = AdjustedGoal;
	if (CachedPathPoints.Num() >= 2)
	{
		MoveTarget = CachedPathPoints[1];
		if (FVector::DistSquared2D(SelfLoc, MoveTarget) < FMath::Square(45.0f) && CachedPathPoints.Num() >= 3)
		{
			CachedPathPoints.RemoveAt(1);
			MoveTarget = CachedPathPoints[1];
		}
	}

	FVector DesiredDir = (MoveTarget - SelfChar->GetActorLocation());
	DesiredDir.Z = 0.0f;
	if (!DesiredDir.Normalize())
	{
		return;
	}

	// Obstacle-avoidance ray probe (ignore walkable ramps where ImpactNormal.Z >= 0.65!)
	const FVector ProbeStart = SelfChar->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	FCollisionQueryParams ProbeParams(SCENE_QUERY_STAT(GlasslineBotSteer), false, SelfChar);
	ProbeParams.AddIgnoredActor(SelfChar);
	FHitResult ProbeHit;
	if (World->LineTraceSingleByChannel(ProbeHit, ProbeStart, ProbeStart + DesiredDir * 140.0f, ECC_WorldStatic, ProbeParams)
		&& ProbeHit.ImpactNormal.Z < 0.65f)
	{
		const FVector Left = FVector(-DesiredDir.Y, DesiredDir.X, 0.0f);
		const FVector Right = FVector(DesiredDir.Y, -DesiredDir.X, 0.0f);
		const bool bLeftBlocked = World->LineTraceTestByChannel(ProbeStart, ProbeStart + Left * 180.0f, ECC_WorldStatic, ProbeParams);
		DesiredDir = bLeftBlocked ? Right : Left;
	}

	UnstuckSampleTimer += DeltaSeconds;
	if (UnstuckSampleTimer >= 0.7f)
	{
		const float MovedDist = FVector::Dist2D(SelfChar->GetActorLocation(), LastSampleLocation);
		if (MovedDist < 25.0f)
		{
			UnstuckStrafeRemaining = 0.45f;
			UnstuckStrafeSign = (BotRng.RandRange(0, 1) == 0) ? 1.0f : -1.0f;
		}
		LastSampleLocation = SelfChar->GetActorLocation();
		UnstuckSampleTimer = 0.0f;
	}

	if (UnstuckStrafeRemaining > 0.0f)
	{
		UnstuckStrafeRemaining = FMath::Max(0.0f, UnstuckStrafeRemaining - DeltaSeconds);
		const FVector Side(-DesiredDir.Y * UnstuckStrafeSign, DesiredDir.X * UnstuckStrafeSign, 0.0f);
		DesiredDir = (DesiredDir * 0.4f + Side * 0.8f).GetSafeNormal();
	}

	SelfChar->AddMovementInput(DesiredDir, 1.0f);

	// Face movement direction smoothly when no enemy is acquired
	if (!CurrentEnemy.IsValid())
	{
		const FRotator DesiredRot = DesiredDir.Rotation();
		const FRotator CurrentRot = GetControlRotation();
		SetControlRotation(FMath::RInterpTo(CurrentRot, DesiredRot, DeltaSeconds, 8.0f));
	}
}

void AGlasslineBotController::UpdateCombat(float DeltaSeconds, AGlasslineCharacter* SelfChar)
{
	if (!bCombatEnabled || !SelfChar || !SelfChar->GetWeaponComponent())
	{
		return;
	}

	const FGlasslineWeaponAmmoState Ammo = SelfChar->GetWeaponComponent()->GetAmmoState();
	AGlasslineCharacter* Enemy = CurrentEnemy.Get();

	if (Ammo.MagazineAmmo <= 0 && !Ammo.bReloading)
	{
		// Tactical S-4 Talon sidearm swap when primary is dry while enemy is visible in CQB
		const UGlasslineWeaponComponent* Sidearm = SelfChar->GetSidearmWeaponComponent();
		if (Enemy && Enemy->IsCombatAlive()
			&& SelfChar->GetActiveWeaponSlot() == EGlasslineWeaponSlot::Primary
			&& Sidearm && Sidearm->GetAmmoState().MagazineAmmo > 0
			&& FVector::DistSquared(SelfChar->GetActorLocation(), Enemy->GetActorLocation()) < FMath::Square(2000.0f))
		{
			SelfChar->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);
		}
		else
		{
			SelfChar->StartWeaponReload();
			return;
		}
	}

	if (!Enemy || !Enemy->IsCombatAlive())
	{
		if (SelfChar->IsADS())
		{
			SelfChar->EndADS();
		}
		if (SelfChar->bIsCrouched)
		{
			SelfChar->EndCrouchInput();
		}
		// Switch back to primary & reload when out of combat
		if (SelfChar->GetActiveWeaponSlot() == EGlasslineWeaponSlot::Sidearm
			&& SelfChar->GetPrimaryWeaponComponent()
			&& (SelfChar->GetPrimaryWeaponComponent()->GetAmmoState().MagazineAmmo > 0 || SelfChar->GetPrimaryWeaponComponent()->GetAmmoState().ReserveAmmo > 0))
		{
			SelfChar->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
		}
		return;
	}

	if (!SelfChar->IsADS())
	{
		SelfChar->BeginADS();
	}

	const FVector EyeLoc = SelfChar->GetActorLocation() + FVector(0.0f, 0.0f, SelfChar->bIsCrouched ? 38.0f : 64.0f);
	const FVector TargetAimLoc = Enemy->GetActorLocation() + FVector(0.0f, 0.0f, 34.0f);
	const FRotator TargetRot = (TargetAimLoc - EyeLoc).Rotation();
	SetControlRotation(FMath::RInterpTo(GetControlRotation(), TargetRot, DeltaSeconds, 12.0f));

	// Tactical strafe & crouch peek during engagement so bots showcase strafe + crouch + aim cleanly
	const float SideSign = ((RoleSlotIndex + (FMath::FloorToInt(BurstTimer * 2.0f))) % 2 == 0) ? 1.0f : -1.0f;
	SelfChar->MoveRightInput(SideSign * 0.65f);
	if (bInBurstPause && (RoleSlotIndex % 2 == 1))
	{
		SelfChar->BeginCrouchInput();
	}
	else if (SelfChar->bIsCrouched)
	{
		SelfChar->EndCrouchInput();
	}

	if (SightReactionElapsed < ReactionDelaySeconds)
	{
		return;
	}

	BurstTimer += DeltaSeconds;
	if (bInBurstPause)
	{
		if (BurstTimer >= 0.18f)
		{
			bInBurstPause = false;
			BurstTimer = 0.0f;
		}
		return;
	}

	if (BurstTimer >= 0.35f)
	{
		bInBurstPause = true;
		BurstTimer = 0.0f;
		return;
	}

	// Apply deterministic bot aim error cone
	const FVector AimDir = BotRng.VRandCone(TargetRot.Vector(), FMath::DegreesToRadians(AimErrorDegrees));
	SetControlRotation(AimDir.Rotation());
	SelfChar->FireWeaponOnce(&BotRng);
}
