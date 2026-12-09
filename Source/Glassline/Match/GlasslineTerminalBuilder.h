#pragma once

#include "CoreMinimal.h"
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
