#include "Match/GlasslineTerminalBuilder.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Match/GlasslineRelaySite.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "RenderingThread.h"
#include "TextureResource.h"

#if WITH_EDITOR
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#endif

namespace GlasslineGrayboxInternal
{
	AStaticMeshActor* SpawnBoxBlock(
		UWorld* World,
		UStaticMesh* CubeMesh,
		UMaterialInterface* BaseMaterial,
		const FString& Label,
		const FVector& Center,
		const FVector& SizeCm,
		const FLinearColor& TintColor,
		const FName& Tag = NAME_None,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (!World || !CubeMesh)
		{
			return nullptr;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Center, Rotation, Params);
		if (!Block)
		{
			return nullptr;
		}

		if (UStaticMeshComponent* MeshComp = Block->GetStaticMeshComponent())
		{
			MeshComp->SetMobility(EComponentMobility::Movable);
			MeshComp->SetStaticMesh(CubeMesh);
			if (!World->IsGameWorld())
			{
				MeshComp->SetMobility(EComponentMobility::Static);
			}
			MeshComp->SetWorldScale3D(SizeCm / 100.0f);
			MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			MeshComp->SetCollisionProfileName(TEXT("BlockAll"));
			MeshComp->SetCanEverAffectNavigation(true);

			if (BaseMaterial)
			{
				if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, Block))
				{
					MID->SetVectorParameterValue(TEXT("Color"), TintColor);
					MeshComp->SetMaterial(0, MID);
				}
			}
		}

		if (Tag != NAME_None)
		{
			Block->Tags.Add(Tag);
		}
#if WITH_EDITOR
		Block->SetActorLabel(Label);
#endif
		return Block;
	}

	void SpawnAccentLight(
		UWorld* World,
		const FString& Label,
		const FVector& Location,
		const FLinearColor& Color,
		float Intensity,
		float AttenuationRadius)
	{
		if (!World)
		{
			return;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APointLight* Light = World->SpawnActor<APointLight>(APointLight::StaticClass(), Location, FRotator::ZeroRotator, Params);
		if (Light && Light->PointLightComponent)
		{
			Light->PointLightComponent->SetMobility(EComponentMobility::Movable);
			Light->PointLightComponent->SetLightColor(Color);
			Light->PointLightComponent->SetIntensity(Intensity);
			Light->PointLightComponent->SetAttenuationRadius(AttenuationRadius);
			Light->PointLightComponent->SetCastShadows(false);
#if WITH_EDITOR
			Light->SetActorLabel(Label);
#endif
		}
	}
}

void AGlasslineTerminalBuilder::EnsureExchangeGrayboxBuilt(UWorld* World)
{
	if (!World)
	{
		return;
	}

	// Idempotent check: if a RelaySite is already placed, assume the graybox exists.
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		if (*It)
		{
			return;
		}
	}

	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	const FLinearColor AsphaltColor(0.08f, 0.09f, 0.11f, 1.0f);
	const FLinearColor ConcreteColor(0.20f, 0.22f, 0.25f, 1.0f);
	const FLinearColor SteelColor(0.16f, 0.21f, 0.27f, 1.0f);
	const FLinearColor MarketAmberColor(0.75f, 0.42f, 0.15f, 1.0f);
	const FLinearColor TransitCyanColor(0.12f, 0.56f, 0.72f, 1.0f);

	// 1. Floor & perimeter walls (top of floor sits at Z = 0)
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Floor_TerminalSlab"),
		FVector(0.0f, 200.0f, -20.0f), FVector(9400.0f, 7800.0f, 40.0f), AsphaltColor);

	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Wall_PerimeterNorth"),
		FVector(0.0f, -3550.0f, 250.0f), FVector(9400.0f, 120.0f, 500.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Wall_PerimeterSouth"),
		FVector(0.0f, 3950.0f, 250.0f), FVector(9400.0f, 120.0f, 500.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Wall_PerimeterWest"),
		FVector(-4550.0f, 200.0f, 250.0f), FVector(120.0f, 7600.0f, 500.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Wall_PerimeterEast"),
		FVector(4550.0f, 200.0f, 250.0f), FVector(120.0f, 7600.0f, 500.0f), ConcreteColor);

	// 2. Protected Runner & Warden Spawn Sightline Blockers
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Cover_RunnerSpawnShield"),
		FVector(-2550.0f, 0.0f, 180.0f), FVector(140.0f, 1200.0f, 360.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Cover_WardenSpawnShield"),
		FVector(2450.0f, 0.0f, 180.0f), FVector(140.0f, 1300.0f, 360.0f), ConcreteColor);

	// 3. Lane Separators creating two distinct entrances into Exchange (Street Market North & Service Stairs South)
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Wall_LaneDividerNorth"),
		FVector(-1250.0f, -550.0f, 180.0f), FVector(1800.0f, 140.0f, 360.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Wall_LaneDividerSouth"),
		FVector(-1250.0f, 550.0f, 180.0f), FVector(1800.0f, 140.0f, 360.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Cover_CentralSpineBlock"),
		FVector(-1100.0f, 0.0f, 150.0f), FVector(280.0f, 440.0f, 300.0f), SteelColor);

	// 4. Street Market North Lane (Warm Amber benchmark corner entrance)
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Market_Stall_01"),
		FVector(-1650.0f, -1850.0f, 120.0f), FVector(340.0f, 320.0f, 240.0f), MarketAmberColor, TEXT("Glassline_StreetMarket"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Market_Stall_02"),
		FVector(-850.0f, -1850.0f, 120.0f), FVector(340.0f, 320.0f, 240.0f), MarketAmberColor, TEXT("Glassline_StreetMarket"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Market_ExchangeThresholdFrame"),
		FVector(-250.0f, -1350.0f, 180.0f), FVector(160.0f, 650.0f, 360.0f), ConcreteColor);

	// 5. Service Stairs South Corridor (Cool Cyan 2nd entrance)
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Service_Bulkhead_01"),
		FVector(-1650.0f, 1850.0f, 120.0f), FVector(340.0f, 320.0f, 240.0f), TransitCyanColor, TEXT("Glassline_ServiceStairs"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Service_Bulkhead_02"),
		FVector(-850.0f, 1850.0f, 120.0f), FVector(340.0f, 320.0f, 240.0f), TransitCyanColor, TEXT("Glassline_ServiceStairs"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Service_ExchangeThresholdFrame"),
		FVector(-250.0f, 1350.0f, 180.0f), FVector(160.0f, 650.0f, 360.0f), ConcreteColor);

	// 6. Exchange Dispatch Floor Cargo Cage Cover (leaves >= 280 cm walkable corridors around Relay)
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Exchange_CargoCage_NW"),
		FVector(420.0f, -380.0f, 110.0f), FVector(220.0f, 260.0f, 220.0f), SteelColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Exchange_CargoCage_SE"),
		FVector(1080.0f, 380.0f, 110.0f), FVector(220.0f, 260.0f, 220.0f), SteelColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Exchange_DispatchPillar_N"),
		FVector(1550.0f, -950.0f, 180.0f), FVector(220.0f, 220.0f, 360.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Exchange_DispatchPillar_S"),
		FVector(1550.0f, 950.0f, 180.0f), FVector(220.0f, 220.0f, 360.0f), ConcreteColor);

	// 6B. Site B: Array Elevated Deck (Z = 140 cm), Skybridge & Maintenance Tunnel
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Array_ElevatedDeck"),
		FVector(750.0f, 2450.0f, 70.0f), FVector(1500.0f, 1100.0f, 140.0f), ConcreteColor, TEXT("Glassline_Array"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Array_RampWest"),
		FVector(-280.0f, 2450.0f, 52.0f), FVector(610.0f, 380.0f, 44.0f), SteelColor, NAME_None, FRotator(14.04f, 0.0f, 0.0f));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Array_RampEast"),
		FVector(1780.0f, 2450.0f, 52.0f), FVector(610.0f, 380.0f, 44.0f), SteelColor, NAME_None, FRotator(-14.04f, 0.0f, 0.0f));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Array_ServerRack_NW"),
		FVector(420.0f, 2180.0f, 235.0f), FVector(160.0f, 180.0f, 190.0f), SteelColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Array_ServerRack_SE"),
		FVector(1080.0f, 2720.0f, 235.0f), FVector(160.0f, 180.0f, 190.0f), SteelColor);

	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Skybridge_Deck"),
		FVector(650.0f, 1515.0f, 70.0f), FVector(380.0f, 800.0f, 140.0f), SteelColor, TEXT("Glassline_Skybridge"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Skybridge_MidRamp"),
		FVector(200.0f, 1280.0f, 52.0f), FVector(590.0f, 340.0f, 44.0f), SteelColor, NAME_None, FRotator(14.04f, 0.0f, 0.0f));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Skybridge_Cover_01"),
		FVector(515.0f, 1460.0f, 225.0f), FVector(90.0f, 90.0f, 170.0f), ConcreteColor);
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Skybridge_Cover_02"),
		FVector(785.0f, 1700.0f, 225.0f), FVector(90.0f, 90.0f, 170.0f), ConcreteColor);

	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Maintenance_WallDividerW"),
		FVector(-2050.0f, 2000.0f, 180.0f), FVector(1000.0f, 120.0f, 360.0f), ConcreteColor, TEXT("Glassline_Maintenance"));
	GlasslineGrayboxInternal::SpawnBoxBlock(World, CubeMesh, BaseMaterial, TEXT("Maintenance_WallDividerE"),
		FVector(-600.0f, 2000.0f, 180.0f), FVector(1100.0f, 120.0f, 360.0f), ConcreteColor, TEXT("Glassline_Maintenance"));

	// 7. Site A: Exchange Relay Pedestal & Site B: Array Relay Pedestal
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AGlasslineRelaySite* RelaySiteA = World->SpawnActor<AGlasslineRelaySite>(
			AGlasslineRelaySite::StaticClass(),
			GetExchangeSiteLocation(),
			FRotator::ZeroRotator,
			Params);
		if (RelaySiteA)
		{
			RelaySiteA->ConfigureSite(EGlasslineSiteId::Exchange, 3.0f, 4.0f);
#if WITH_EDITOR
			RelaySiteA->SetActorLabel(TEXT("SiteA_Exchange_Relay"));
#endif
		}

		AGlasslineRelaySite* RelaySiteB = World->SpawnActor<AGlasslineRelaySite>(
			AGlasslineRelaySite::StaticClass(),
			GetArraySiteLocation(),
			FRotator::ZeroRotator,
			Params);
		if (RelaySiteB)
		{
			RelaySiteB->ConfigureSite(EGlasslineSiteId::Array, 3.0f, 4.0f);
#if WITH_EDITOR
			RelaySiteB->SetActorLabel(TEXT("SiteB_Array_Relay"));
#endif
		}
	}

	// 8. PlayerStart at Runner Spawn
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const TArray<FTransform> RunnerSpawns = GetRunnerSpawnTransforms();
		if (RunnerSpawns.Num() > 0)
		{
			APlayerStart* Start = World->SpawnActor<APlayerStart>(
				APlayerStart::StaticClass(),
				RunnerSpawns[0].GetLocation(),
				RunnerSpawns[0].GetRotation().Rotator(),
				Params);
#if WITH_EDITOR
			if (Start)
			{
				Start->SetActorLabel(TEXT("PlayerStart_Runner_01"));
			}
#endif
		}
	}

	// 9. Lighting & Atmosphere (grounded industrial transit terminal palette)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ADirectionalLight* MoonLight = World->SpawnActor<ADirectionalLight>(
			ADirectionalLight::StaticClass(),
			FVector(0.0f, 0.0f, 2500.0f),
			FRotator(-55.0f, 35.0f, 0.0f),
			Params);
		if (MoonLight && MoonLight->GetLightComponent())
		{
			if (UDirectionalLightComponent* DirComp = Cast<UDirectionalLightComponent>(MoonLight->GetLightComponent()))
			{
				DirComp->SetIntensity(3.2f);
				DirComp->SetLightColor(FLinearColor(0.72f, 0.84f, 1.0f));
			}
		}

		ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.0f, 0.0f, 1800.0f), FRotator::ZeroRotator, Params);
		if (Sky && Sky->GetLightComponent())
		{
			Sky->GetLightComponent()->SetIntensity(1.6f);
			Sky->GetLightComponent()->SetLightColor(FLinearColor(0.58f, 0.72f, 0.92f));
			Sky->GetLightComponent()->RecaptureSky();
		}

		AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
			AExponentialHeightFog::StaticClass(), FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator, Params);
		if (Fog && Fog->GetComponent())
		{
			Fog->GetComponent()->SetFogDensity(0.008f);
			Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(0.08f, 0.14f, 0.22f));
		}

		APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(
			APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (PPV)
		{
			PPV->bUnbound = true;
			PPV->Settings.bOverride_AutoExposureMinBrightness = true;
			PPV->Settings.AutoExposureMinBrightness = 0.5f;
			PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
			PPV->Settings.AutoExposureMaxBrightness = 1.5f;
		}
	}

	// Warm Amber Street Market lights
	GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_MarketAmber_01"),
		FVector(-1250.0f, -1150.0f, 340.0f), FLinearColor(1.0f, 0.62f, 0.24f), 6500.0f, 1400.0f);
	GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_MarketAmber_02"),
		FVector(-350.0f, -800.0f, 340.0f), FLinearColor(1.0f, 0.62f, 0.24f), 5500.0f, 1200.0f);

	// Cool Cyan Service Stairs & Transit lights
	GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_ServiceCyan_01"),
		FVector(-1250.0f, 1150.0f, 340.0f), FLinearColor(0.18f, 0.82f, 1.0f), 6500.0f, 1400.0f);
	GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_ServiceCyan_02"),
		FVector(-350.0f, 800.0f, 340.0f), FLinearColor(0.18f, 0.82f, 1.0f), 5500.0f, 1200.0f);

	// Spawn bounce lights for clean silhouette readability
	GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_RunnerSpawn_Cyan"),
		FVector(-3400.0f, 0.0f, 380.0f), FLinearColor(0.45f, 0.85f, 1.0f), 7000.0f, 1600.0f);
	GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_WardenSpawn_Neutral"),
		FVector(3300.0f, 0.0f, 380.0f), FLinearColor(0.95f, 0.85f, 0.72f), 7000.0f, 1600.0f);

	// 10. NavMesh Bounds Volume & synchronous rebuild (Editor)
#if WITH_EDITOR
	bool bHasNavVolume = false;
	for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
	{
		if (*It)
		{
			bHasNavVolume = true;
			break;
		}
	}

	if (!bHasNavVolume)
	{
		FActorSpawnParameters NavParams;
		NavParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANavMeshBoundsVolume* NavVolume = World->SpawnActor<ANavMeshBoundsVolume>(
			ANavMeshBoundsVolume::StaticClass(),
			FVector(0.0f, 200.0f, 320.0f),
			FRotator::ZeroRotator,
			NavParams);
		if (NavVolume)
		{
			UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
			CubeBuilder->X = 9600.0f;
			CubeBuilder->Y = 8200.0f;
			CubeBuilder->Z = 1800.0f;
			UActorFactory::CreateBrushForVolumeActor(NavVolume, CubeBuilder);
			NavVolume->ReregisterAllComponents();
#if WITH_EDITOR
			NavVolume->SetActorLabel(TEXT("NavMeshBounds_Terminal"));
#endif
			if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{
				NavSys->RemoveNavigationBuildLock(
					ENavigationBuildLock::AsyncLoadLock | ENavigationBuildLock::InitialLock,
					UNavigationSystemV1::ELockRemovalRebuildAction::NoRebuild);
				NavSys->OnNavigationBoundsAdded(NavVolume);
				NavSys->OnNavigationBoundsUpdated(NavVolume);
				NavSys->Tick(0.05f);
				NavSys->Build();
				NavSys->Tick(0.05f);
			}
		}
	}
#endif
}

TArray<FTransform> AGlasslineTerminalBuilder::GetRunnerSpawnTransforms()
{
	TArray<FTransform> Spawns;
	for (int32 Idx = 0; Idx < 5; ++Idx)
	{
		const float OffsetY = -360.0f + static_cast<float>(Idx) * 180.0f;
		Spawns.Add(FTransform(FRotator(0.0f, 0.0f, 0.0f), FVector(-3450.0f, OffsetY, 110.0f)));
	}
	return Spawns;
}

TArray<FTransform> AGlasslineTerminalBuilder::GetWardenSpawnTransforms()
{
	TArray<FTransform> Spawns;
	for (int32 Idx = 0; Idx < 5; ++Idx)
	{
		const float OffsetY = -360.0f + static_cast<float>(Idx) * 180.0f;
		Spawns.Add(FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(3350.0f, OffsetY, 110.0f)));
	}
	return Spawns;
}

FVector AGlasslineTerminalBuilder::GetExchangeSiteLocation()
{
	return FVector(750.0f, 0.0f, 20.0f);
}

FVector AGlasslineTerminalBuilder::GetArraySiteLocation()
{
	return FVector(750.0f, 2450.0f, 145.0f);
}

FVector AGlasslineTerminalBuilder::GetStreetMarketWaypoint()
{
	return FVector(-1200.0f, -1150.0f, 90.0f);
}

FVector AGlasslineTerminalBuilder::GetServiceStairsWaypoint()
{
	return FVector(-1200.0f, 1150.0f, 90.0f);
}

FVector AGlasslineTerminalBuilder::GetSkybridgeWaypoint()
{
	return FVector(650.0f, 1580.0f, 225.0f);
}

FVector AGlasslineTerminalBuilder::GetMaintenanceTunnelWaypoint()
{
	return FVector(-1450.0f, 2650.0f, 90.0f);
}

FVector AGlasslineTerminalBuilder::GetArrayEastRampWaypoint()
{
	return FVector(2150.0f, 2450.0f, 90.0f);
}

bool AGlasslineTerminalBuilder::CaptureWorldCameraToPNG(
	UWorld* World,
	const FVector& CameraLocation,
	const FRotator& CameraRotation,
	float FOVDegrees,
	int32 Width,
	int32 Height,
	const FString& OutputPNGPath)
{
	if (!World || Width <= 0 || Height <= 0)
	{
		return false;
	}

	UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
	if (!RT)
	{
		return false;
	}
	RT->InitCustomFormat(Width, Height, PF_B8G8R8A8, false);
	RT->UpdateResourceImmediate(true);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* CaptureActor = World->SpawnActor<AActor>(AActor::StaticClass(), CameraLocation, CameraRotation, Params);
	if (!CaptureActor)
	{
		return false;
	}

	USceneCaptureComponent2D* CaptureComp = NewObject<USceneCaptureComponent2D>(CaptureActor, TEXT("SceneCapture"));
	CaptureComp->RegisterComponent();
	CaptureActor->SetRootComponent(CaptureComp);
	CaptureComp->SetWorldLocationAndRotation(CameraLocation, CameraRotation);
	CaptureComp->FOVAngle = FOVDegrees;
	CaptureComp->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	CaptureComp->bCaptureEveryFrame = false;
	CaptureComp->bCaptureOnMovement = false;
	CaptureComp->TextureTarget = RT;
	CaptureComp->CaptureScene();

	FlushRenderingCommands();

	FTextureRenderTargetResource* RTResource = RT->GameThread_GetRenderTargetResource();
	TArray<FColor> Pixels;
	bool bSaved = false;
	if (RTResource)
	{
		FReadSurfaceDataFlags ReadFlags(RCM_UNorm);
		ReadFlags.SetLinearToGamma(true);
		if (RTResource->ReadPixels(Pixels, ReadFlags) && Pixels.Num() == Width * Height)
		{
			for (FColor& Px : Pixels)
			{
				Px.A = 255;
			}
			const FString Directory = FPaths::GetPath(OutputPNGPath);
			IFileManager::Get().MakeDirectory(*Directory, true);
			const FImageView ImageView(Pixels.GetData(), Width, Height, EGammaSpace::sRGB);
			bSaved = FImageUtils::SaveImageByExtension(*OutputPNGPath, ImageView);
		}
	}

	CaptureActor->Destroy();
	return bSaved;
}
