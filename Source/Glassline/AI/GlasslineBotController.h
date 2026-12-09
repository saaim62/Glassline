#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Contracts/GlasslineTypes.h"
#include "GlasslineBotController.generated.h"

class AGlasslineCharacter;

/**
 * Local tactical AI controller for Glassline bots.
 * Uses strictly occluded sight and occluded hearing, symmetric difficulty presets,
 * NavMesh/lane steering, and explicit Runner/Warden objective interaction.
 */
UCLASS()
class GLASSLINE_API AGlasslineBotController : public AAIController
{
	GENERATED_BODY()

public:
	AGlasslineBotController();

	virtual void Tick(float DeltaSeconds) override;

	void ConfigureBot(int32 InSeed, EGlasslineDifficultyPreset InPreset, int32 InRoleSlotIndex);
	void ResetBotForRound(int32 RoundNumber, int32 InRoleSlotIndex, bool bIsRelayCarrier);

	/** Exposes line-of-sight occlusion check for verification and QA tests. */
	bool HasUnobstructedSightTo(const AGlasslineCharacter* Target) const;

	void SetCombatEnabledForTest(bool bEnabled) { bCombatEnabled = bEnabled; }
	bool IsEnemyCurrentlyDetected() const { return CurrentEnemy.IsValid() && SightReactionElapsed >= ReactionDelaySeconds; }
	FVector GetLastHeardLocation() const { return LastHeardLocation; }
	bool HasHeardRecentNoise() const { return bHasHeardNoise; }

private:
	void ApplyDifficultyPreset(EGlasslineDifficultyPreset InPreset);
	void UpdatePerception(float DeltaSeconds, AGlasslineCharacter* SelfChar);
	void UpdateMovementAndObjective(float DeltaSeconds, AGlasslineCharacter* SelfChar);
	void UpdateCombat(float DeltaSeconds, AGlasslineCharacter* SelfChar);
	void SteerTowardLocation(float DeltaSeconds, AGlasslineCharacter* SelfChar, const FVector& GoalLocation);

	FRandomStream BotRng;
	int32 BaseSeed = 1337;
	int32 RoleSlotIndex = 0;
	EGlasslineDifficultyPreset DifficultyPreset = EGlasslineDifficultyPreset::Standard;
	EGlasslineBotRole AssignedRole = EGlasslineBotRole::EscortEntry;
	EGlasslineSiteId AssignedSite = EGlasslineSiteId::Exchange;

	float ReactionDelaySeconds = 0.26f;
	float AimErrorDegrees = 2.2f;
	float SightRangeCm = 6500.0f;

	TWeakObjectPtr<AGlasslineCharacter> CurrentEnemy;
	float SightReactionElapsed = 0.0f;
	float BurstTimer = 0.0f;
	bool bInBurstPause = false;

	bool bHasHeardNoise = false;
	FVector LastHeardLocation = FVector::ZeroVector;
	float HeardMemoryRemaining = 0.0f;

	TArray<FVector> TacticalRouteWaypoints;
	int32 TacticalWaypointIndex = 0;
	FVector GuardPostLocation = FVector::ZeroVector;

	// Cached NavMesh path (avoids synchronous pathfind every tick per bot)
	TArray<FVector> CachedPathPoints;
	FVector CachedPathGoal = FVector(FLT_MAX, FLT_MAX, FLT_MAX);
	float PathRequeryCooldown = 0.0f;
	float DroppedRecoveryTimer = 0.0f;

	float UnstuckSampleTimer = 0.0f;
	FVector LastSampleLocation = FVector::ZeroVector;
	float UnstuckStrafeRemaining = 0.0f;
	float UnstuckStrafeSign = 1.0f;

	float PerceptionAccumulator = 0.0f;
	bool bCombatEnabled = true;
};
