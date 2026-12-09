#pragma once

#include "CoreMinimal.h"
#include "Contracts/GlasslineTypes.h"
#include "GameFramework/Actor.h"
#include "GlasslineTerminalBuilder.generated.h"

/**
 * Deterministic graybox arena builder for Glassline's Phase 2a Exchange slice
 * (Runner Spawn, Warden Spawn, Street Market warm amber lane, Service Stairs cool cyan lane,
 * Exchange dispatch floor with cargo cage cover, lighting, NavMesh, and PNG camera capture).
 */
UCLASS()
class GLASSLINE_API AGlasslineTerminalBuilder : public AActor
{
	GENERATED_BODY()

public:

	static const TCHAR* GetArenaName(EGlasslineArena Arena);
	static const TCHAR* GetArenaSiteName(EGlasslineArena Arena, EGlasslineSiteId Site);
	static EGlasslineArena GetNextArena(EGlasslineArena Arena);
	static bool BuildAlternateArena(UWorld* World, EGlasslineArena Arena);
	static void ApplyCombatLighting(UWorld* World, EGlasslineArena Arena);
	static TArray<FTransform> GetArenaSpawns(EGlasslineArena Arena, EGlasslineTeam Team);
	static FVector GetArenaSiteLocation(EGlasslineArena Arena, EGlasslineSiteId Site);
	static TArray<FVector> GetArenaApproach(EGlasslineArena Arena, EGlasslineSiteId Site, EGlasslineTeam Team, int32 EntranceIndex);

	static void EnsureExchangeGrayboxBuilt(UWorld* World);

	static TArray<FTransform> GetRunnerSpawnTransforms();
	static TArray<FTransform> GetWardenSpawnTransforms();
	static FVector GetExchangeSiteLocation();
	static FVector GetArraySiteLocation();
	static FVector GetStreetMarketWaypoint();
	static FVector GetServiceStairsWaypoint();
	static FVector GetSkybridgeWaypoint();
	static FVector GetMaintenanceTunnelWaypoint();
	static FVector GetArrayEastRampWaypoint();

	/** Captures an opaque sRGB PNG from any world camera pose (works under Metal RHI). */
	static bool CaptureWorldCameraToPNG(
		UWorld* World,
		const FVector& CameraLocation,
		const FRotator& CameraRotation,
		float FOVDegrees,
		int32 Width,
		int32 Height,
		const FString& OutputPNGPath);
};
