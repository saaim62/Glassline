#include "Match/GlasslineTerminalBuilder.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/DecalActor.h"
#include "Engine/Light.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyAtmosphere.h"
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
#include "Match/GlasslineSunbreakArena.h"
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

const TCHAR* AGlasslineTerminalBuilder::GetArenaName(EGlasslineArena Arena)
{
	switch (Arena)
	{
	case EGlasslineArena::FreightYard:
		return TEXT("Freight Yard");
	case EGlasslineArena::CoolingWorks:
		return TEXT("Cooling Works");
	case EGlasslineArena::SunbreakDistrict:
		return TEXT("Sunbreak District");
	default:
		return TEXT("Terminal");
	}
}

const TCHAR* AGlasslineTerminalBuilder::GetArenaSiteName(EGlasslineArena Arena, EGlasslineSiteId Site)
{
	const bool bSecond = Site == EGlasslineSiteId::Array;
	if (Arena == EGlasslineArena::SunbreakDistrict)
	{
		return bSecond ? TEXT("Solar Yard") : TEXT("Cistern Court");
	}
	return bSecond ? TEXT("Array") : TEXT("Exchange");
}

EGlasslineArena AGlasslineTerminalBuilder::GetNextArena(EGlasslineArena Arena)
{
	switch (Arena)
	{
	case EGlasslineArena::Terminal: return EGlasslineArena::FreightYard;
	case EGlasslineArena::FreightYard: return EGlasslineArena::CoolingWorks;
	case EGlasslineArena::CoolingWorks: return EGlasslineArena::SunbreakDistrict;
	default: return EGlasslineArena::Terminal;
	}
}

TArray<FTransform> AGlasslineTerminalBuilder::GetArenaSpawns(EGlasslineArena Arena, EGlasslineTeam Team)
{
	const bool bRunner = Team == EGlasslineTeam::Runners;
	if (Arena == EGlasslineArena::Terminal)
	{
		return bRunner ? GetRunnerSpawnTransforms() : GetWardenSpawnTransforms();
	}

	TArray<FTransform> Spawns;
	const float Side = bRunner ? -1.0f : 1.0f;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float Lane = static_cast<float>(Index - 2) * 165.0f;
		if (Arena == EGlasslineArena::FreightYard)
		{
			Spawns.Emplace(FRotator(0.0f, bRunner ? 0.0f : 180.0f, 0.0f), FVector(Side * 3380.0f, Lane, 110.0f));
		}
		else if (Arena == EGlasslineArena::CoolingWorks)
		{
			Spawns.Emplace(FRotator(0.0f, bRunner ? 90.0f : -90.0f, 0.0f), FVector(Lane, Side * 2790.0f, 110.0f));
		}
		else
		{
			const FVector Center = bRunner ? FVector(-3100, -2440, 110) : FVector(3130, 2050, 110);
			Spawns.Emplace(FRotator(0.0f, bRunner ? 32.0f : -143.0f, 0.0f), Center + FVector(0, Lane, 0));
		}
	}
	return Spawns;
}

FVector AGlasslineTerminalBuilder::GetArenaSiteLocation(EGlasslineArena Arena, EGlasslineSiteId Site)
{
	const bool bSecond = Site == EGlasslineSiteId::Array;
	switch (Arena)
	{
	case EGlasslineArena::FreightYard:
		return bSecond ? FVector(-320.0f, 2100.0f, 20.0f) : FVector(650.0f, -2100.0f, 20.0f);
	case EGlasslineArena::CoolingWorks:
		return bSecond ? FVector(2680.0f, 480.0f, 20.0f) : FVector(-2480.0f, -430.0f, 20.0f);
	case EGlasslineArena::SunbreakDistrict:
		return bSecond ? FVector(2000, 760, 20) : FVector(-1900, 1680, 20);
	default:
		return bSecond ? GetArraySiteLocation() : GetExchangeSiteLocation();
	}
}

TArray<FVector> AGlasslineTerminalBuilder::GetArenaApproach(
	EGlasslineArena Arena, EGlasslineSiteId Site, EGlasslineTeam Team, int32 EntranceIndex)
{
	const FVector Target = GetArenaSiteLocation(Arena, Site);
	const float Side = Team == EGlasslineTeam::Runners ? -1.0f : 1.0f;
	const float Lane = (EntranceIndex % 2 == 0) ? -1.0f : 1.0f;
	if (Arena == EGlasslineArena::FreightYard)
	{
		const float CorridorY = Target.Y + Lane * 410.0f;
		return { FVector(Side * 2300.0f, CorridorY, 90.0f), FVector(Target.X + Side * 540.0f, CorridorY, 90.0f) };
	}

	if (Arena == EGlasslineArena::SunbreakDistrict)
	{
		const bool bRunner = Team == EGlasslineTeam::Runners;
		const bool bFirstRoute = Lane < 0.0f;
		if (Site == EGlasslineSiteId::Exchange)
		{
			if (bRunner)
			{
				return bFirstRoute
					? TArray<FVector>{ FVector(-3610, -620, 90), FVector(-3130, 870, 90), FVector(-2260, 1540, 90) }
					: TArray<FVector>{ FVector(-1430, -1600, 90), FVector(-1650, 180, 90), FVector(-1840, 970, 90) };
			}
			return bFirstRoute
				? TArray<FVector>{ FVector(1580, 2720, 90), FVector(-210, 2510, 90), FVector(-1830, 2310, 90) }
				: TArray<FVector>{ FVector(1660, 820, 90), FVector(230, 845, 90), FVector(-1520, 1010, 90) };
		}
		if (bRunner)
		{
			return bFirstRoute
				? TArray<FVector>{ FVector(-1270, -2000, 90), FVector(525, -1650, 90), FVector(1790, -765, 90) }
				: TArray<FVector>{ FVector(-1520, -1680, 90), FVector(-41, -50, 90), FVector(1410, 440, 90) };
		}
		return bFirstRoute
			? TArray<FVector>{ FVector(3100, 1080, 90), FVector(2480, 700, 90) }
			: TArray<FVector>{ FVector(1760, 2250, 90), FVector(1510, 1480, 90), FVector(1700, 680, 90) };
	}

	const float CorridorX = Target.X + Lane * 440.0f;
	return { FVector(CorridorX, Side * 2140.0f, 90.0f), FVector(CorridorX, Target.Y + Side * 480.0f, 90.0f) };
}

bool AGlasslineTerminalBuilder::BuildAlternateArena(UWorld* World, EGlasslineArena Arena)
{
	if (!World || Arena == EGlasslineArena::Terminal)
	{
		return false;
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Cube)
	{
		return false;
	}

	// Replace the authored Terminal only in the newly loaded game world. Its packaged
	// navigation volume stays in place and covers both of the separately laid-out arenas.
	TArray<AActor*> PreviousArenaActors;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->ActorHasTag(FName(TEXT("GlasslineArenaGeometry")))
			|| Actor->IsA<AStaticMeshActor>() || Actor->IsA<ADecalActor>() || Actor->IsA<ALight>()
			|| Actor->IsA<ASkyLight>() || Actor->IsA<ASkyAtmosphere>() || Actor->IsA<AExponentialHeightFog>()
			|| Actor->IsA<APostProcessVolume>() || Actor->IsA<AGlasslineRelaySite>())
		{
			PreviousArenaActors.Add(Actor);
		}
	}
	for (AActor* Actor : PreviousArenaActors)
	{
		Actor->Destroy();
	}

	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(
		nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const bool bFreight = Arena == EGlasslineArena::FreightYard;
	const bool bSunbreak = Arena == EGlasslineArena::SunbreakDistrict;
	if (bSunbreak && !GlasslineSunbreak::Build(World))
	{
		return false;
	}
	const FLinearColor Floor(0.21f, 0.24f, 0.26f);
	const FLinearColor Wall(0.32f, 0.37f, 0.40f);
	const FLinearColor Accent = bFreight ? FLinearColor(0.39f, 0.24f, 0.11f) : FLinearColor(0.14f, 0.35f, 0.38f);
	const auto Block = [World, Cube, BaseMaterial](const TCHAR* Label, const FVector& Center,
		const FVector& Size, const FLinearColor& Color)
	{
		GlasslineGrayboxInternal::SpawnBoxBlock(World, Cube, BaseMaterial, Label, Center, Size, Color);
	};
	if (!bSunbreak)
	{
		Block(TEXT("Arena Slab"), FVector(0, 0, -20), FVector(8200, 6600, 40), Floor);
		for (float Side : { -1.0f, 1.0f })
		{
			Block(TEXT("Arena Boundary"), FVector(Side * 4060, 0, 230), FVector(80, 6600, 460), Wall);
			Block(TEXT("Arena Boundary"), FVector(0, Side * 3260, 230), FVector(8200, 80, 460), Wall);
		}

		if (bFreight)
		{
			// Long outer freight lanes and alternating containers in the cross-yard.
			Block(TEXT("North Container Bank"), FVector(-1420, -890, 142), FVector(970, 410, 284), Accent);
			Block(TEXT("South Container Bank"), FVector(1390, 910, 142), FVector(1040, 440, 284), Accent);
			Block(TEXT("Center Gantry Base"), FVector(110, 20, 195), FVector(650, 1040, 390), Wall);
			Block(TEXT("Runner Unloading Shelter"), FVector(-2730, -210, 128), FVector(480, 720, 256), Wall);
			Block(TEXT("Warden Unloading Shelter"), FVector(2730, 260, 128), FVector(480, 720, 256), Wall);
			Block(TEXT("Freight Low Cover"), FVector(-220, -1470, 64), FVector(420, 220, 128), Accent);
			Block(TEXT("Freight Low Cover"), FVector(420, 1450, 64), FVector(420, 220, 128), Accent);
		}
		else
		{
			// North/south spawns and asymmetric service aisles around central cooling equipment.
			Block(TEXT("Cooling Turbine Hall"), FVector(0, 0, 210), FVector(1570, 720, 420), Accent);
			Block(TEXT("West Pump Bank"), FVector(-1480, 570, 152), FVector(620, 920, 304), Wall);
			Block(TEXT("East Pump Bank"), FVector(1470, -560, 152), FVector(620, 900, 304), Wall);
			Block(TEXT("South Baffle"), FVector(-330, -1930, 150), FVector(1250, 210, 300), Accent);
			Block(TEXT("North Baffle"), FVector(350, 1930, 150), FVector(1250, 210, 300), Accent);
			Block(TEXT("Low Pipe Barrier"), FVector(-2840, 370, 58), FVector(440, 170, 116), Accent);
			Block(TEXT("Low Pipe Barrier"), FVector(2640, -430, 58), FVector(440, 170, 116), Accent);
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (EGlasslineSiteId Site : { EGlasslineSiteId::Exchange, EGlasslineSiteId::Array })
	{
		const FVector Location = GetArenaSiteLocation(Arena, Site);
		if (!bSunbreak)
		{
			Block(TEXT("Relay Site Pad"), Location - FVector(0, 0, 16), FVector(450, 450, 8), Accent);
		}
		if (AGlasslineRelaySite* Relay = World->SpawnActor<AGlasslineRelaySite>(
			AGlasslineRelaySite::StaticClass(), Location, FRotator::ZeroRotator, Params))
		{
			Relay->ConfigureSite(Site, 3.0f, 4.0f);
		}
	}
	if (!bSunbreak)
	{
		if (ADirectionalLight* Key = World->SpawnActor<ADirectionalLight>(
			ADirectionalLight::StaticClass(), FVector(0, 0, 1400), FRotator(-52, 42, 0), Params))
		{
			if (ULightComponent* Component = Key->GetLightComponent())
			{
				Component->SetMobility(EComponentMobility::Movable);
				Component->SetIntensity(bFreight ? 5.0f : 3.0f);
				Component->SetLightColor(FLinearColor(0.80f, 0.89f, 1.0f));
			}
		}
	}

	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		Nav->Build();
	}
	return true;
}

void AGlasslineTerminalBuilder::ApplyCombatLighting(UWorld* World, EGlasslineArena Arena)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const bool bDaylight = Arena == EGlasslineArena::SunbreakDistrict;
	if (APostProcessVolume* Exposure = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		Exposure->bUnbound = true;
		Exposure->Priority = 100.0f;
		FPostProcessSettings& Settings = Exposure->Settings;
		Settings.bOverride_AutoExposureMethod = true;
		Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
		Settings.bOverride_AutoExposureMinBrightness = true;
		Settings.bOverride_AutoExposureMaxBrightness = true;
		// Equal exposure limits eliminate the bright/dark pumping after bright signs or gunfire.
		Settings.AutoExposureMinBrightness = bDaylight ? 13.0f : 0.25f;
		Settings.AutoExposureMaxBrightness = Settings.AutoExposureMinBrightness;
		Settings.bOverride_AutoExposureBias = true;
		Settings.AutoExposureBias = bDaylight ? 0.15f : 0.50f;
		Settings.bOverride_LocalExposureHighlightContrastScale = true;
		Settings.LocalExposureHighlightContrastScale = 0.82f;
		Settings.bOverride_LocalExposureShadowContrastScale = true;
		Settings.LocalExposureShadowContrastScale = 0.76f;
		Settings.bOverride_VignetteIntensity = true;
		Settings.VignetteIntensity = 0.05f;
		Settings.bOverride_BloomIntensity = true;
		Settings.BloomIntensity = 0.20f;
		Settings.bOverride_MotionBlurAmount = true;
		Settings.MotionBlurAmount = 0.0f;
	}

	if (bDaylight)
	{
		return;
	}

	// Constant neutral fill on playable routes, including presets where Lumen is disabled.
	const TArray<FVector> Positions = Arena == EGlasslineArena::Terminal
		? TArray<FVector>{ FVector(-3100, 0, 410), FVector(-1670, -880, 410), FVector(-1320, 950, 410),
			FVector(620, -680, 390), FVector(2800, 200, 420), FVector(-870, 2450, 300),
			FVector(640, 1660, 515), FVector(750, 2460, 640), FVector(2080, 2450, 450),
			FVector(-2170, 2480, 335), FVector(3500, 880, 435) }
		: TArray<FVector>{ FVector(-2600, -1750, 530), FVector(-2600, 1750, 530),
			FVector(2600, -1750, 530), FVector(2600, 1750, 530), FVector(-2550, 0, 510),
			FVector(2550, 0, 510), FVector(0, -2400, 530), FVector(0, 2400, 530) };
	for (const FVector& Location : Positions)
	{
		GlasslineGrayboxInternal::SpawnAccentLight(World, TEXT("Light_CombatFill"), Location,
			FLinearColor(0.81f, 0.89f, 1.0f), 4200.0f, 1400.0f);
	}
}
