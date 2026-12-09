#include "Match/GlasslineBenchmarkArtBuilder.h"

#if WITH_EDITOR

#include "ActorFactories/ActorFactory.h"
#include "AssetExportTask.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Animation/Skeleton.h"
#include "Builders/CubeBuilder.h"
#include "Components/DecalComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/DecalActor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/RectLight.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Exporters/Exporter.h"
#include "Exporters/FbxExportOption.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "Misc/Paths.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogGlasslineArtBuilder, Log, All);

namespace GlasslineArtInternal
{
	void SavePackageObject(UObject* Obj)
	{
		if (!Obj)
		{
			return;
		}
		UPackage* Pkg = Obj->GetOutermost();
		if (!Pkg)
		{
			return;
		}
		Pkg->MarkPackageDirty();
		const FString PkgFilename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		UPackage::SavePackage(Pkg, Obj, *PkgFilename, SaveArgs);
	}

	UObject* ImportSingleFile(const FString& DiskFile, const FString& DestContentFolder, const FString& DesiredAssetName = TEXT(""))
	{
		if (!FPaths::FileExists(DiskFile))
		{
			UE_LOG(LogGlasslineArtBuilder, Warning, TEXT("Missing source file for import: %s"), *DiskFile);
			return nullptr;
		}

		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->DestinationPath = DestContentFolder;
		ImportData->Filenames.Add(DiskFile);

		const TArray<UObject*> Imported = AssetTools.ImportAssetsAutomated(ImportData);
		UStaticMesh* FoundStaticMesh = nullptr;
		UObject* FirstObj = nullptr;
		for (UObject* Obj : Imported)
		{
			if (!Obj)
			{
				continue;
			}
			if (!FirstObj)
			{
				FirstObj = Obj;
			}
			UE_LOG(LogGlasslineArtBuilder, Display, TEXT("Imported object: %s (%s)"), *Obj->GetPathName(), *Obj->GetClass()->GetName());
			SavePackageObject(Obj);
			if (UStaticMesh* SM = Cast<UStaticMesh>(Obj))
			{
				if (!FoundStaticMesh || (!DesiredAssetName.IsEmpty() && SM->GetName() == DesiredAssetName))
				{
					FoundStaticMesh = SM;
				}
			}
		}
		return FoundStaticMesh ? Cast<UObject>(FoundStaticMesh) : FirstObj;
	}

	void ConfigureStaticMeshForWorld(UStaticMesh* Mesh, bool bEnableNanite, bool bEnsureCollision)
	{
		if (!Mesh)
		{
			return;
		}
		bool bChanged = false;
		if (Mesh->GetNaniteSettings().bEnabled != bEnableNanite)
		{
			FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
			Nanite.bEnabled = bEnableNanite;
			Mesh->SetNaniteSettings(Nanite);
			Mesh->NotifyNaniteSettingsChanged();
			bChanged = true;
		}
		if (bEnsureCollision && Mesh->GetBodySetup())
		{
			Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;
			bChanged = true;
		}
		if (bChanged)
		{
			Mesh->Build(false);
			Mesh->PostEditChange();
			SavePackageObject(Mesh);
		}
	}

	UMaterial* CreateOrResetMaterial(const FString& PackagePath)
	{
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *(PackagePath + TEXT(".") + FPackageName::GetShortName(PackagePath))))
		{
			UMaterialEditingLibrary::DeleteAllMaterialExpressions(Existing);
			return Existing;
		}
		UPackage* Pkg = CreatePackage(*PackagePath);
		UMaterial* Mat = NewObject<UMaterial>(Pkg, FName(*FPackageName::GetShortName(PackagePath)), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Mat);
		return Mat;
	}

	UMaterialInstanceConstant* CreateOrUpdateMIC(
		const FString& PackagePath,
		UMaterialInterface* Parent,
		const TMap<FName, UTexture*>& TexParams,
		const TMap<FName, float>& ScalarParams,
		const TMap<FName, FLinearColor>& VectorParams)
	{
		UMaterialInstanceConstant* MIC = LoadObject<UMaterialInstanceConstant>(
			nullptr,
			*(PackagePath + TEXT(".") + FPackageName::GetShortName(PackagePath)));
		if (!MIC)
		{
			UPackage* Pkg = CreatePackage(*PackagePath);
			MIC = NewObject<UMaterialInstanceConstant>(Pkg, FName(*FPackageName::GetShortName(PackagePath)), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(MIC);
		}
		MIC->SetParentEditorOnly(Parent);
		for (const auto& Pair : TexParams)
		{
			if (Pair.Value)
			{
				UMaterialEditingLibrary::SetMaterialInstanceTextureParameterValue(MIC, Pair.Key, Pair.Value);
			}
		}
		for (const auto& Pair : ScalarParams)
		{
			UMaterialEditingLibrary::SetMaterialInstanceScalarParameterValue(MIC, Pair.Key, Pair.Value);
		}
		for (const auto& Pair : VectorParams)
		{
			UMaterialEditingLibrary::SetMaterialInstanceVectorParameterValue(MIC, Pair.Key, Pair.Value);
		}
		MIC->PostEditChange();
		SavePackageObject(MIC);
		return MIC;
	}

	AStaticMeshActor* SpawnMeshActor(
		UWorld* World,
		const FString& Label,
		UStaticMesh* Mesh,
		const FVector& Location,
		const FRotator& Rotation,
		const FVector& Scale,
		UMaterialInterface* OverrideMat0 = nullptr,
		bool bAffectNav = true,
		bool bBlockCollision = true)
	{
		if (!World || !Mesh)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Location, Rotation, Params);
		if (!Actor)
		{
			return nullptr;
		}
		if (UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent())
		{
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetStaticMesh(Mesh);
			Comp->SetWorldScale3D(Scale);
			Comp->SetCanEverAffectNavigation(bAffectNav);
			Comp->SetCollisionEnabled(bBlockCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			Comp->SetCollisionProfileName(bBlockCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
			if (OverrideMat0)
			{
				Comp->SetMaterial(0, OverrideMat0);
			}
		}
		Actor->SetActorLabel(Label);
		return Actor;
	}

	void ApplyMaterialSlotsByName(AStaticMeshActor* Actor, const TMap<FName, UMaterialInterface*>& SlotMap)
	{
		if (!Actor || !Actor->GetStaticMeshComponent())
		{
			return;
		}
		UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
		const TArray<FName> SlotNames = Comp->GetMaterialSlotNames();
		for (int32 i = 0; i < SlotNames.Num(); ++i)
		{
			for (const auto& Pair : SlotMap)
			{
				if (SlotNames[i].ToString().Contains(Pair.Key.ToString()))
				{
					Comp->SetMaterial(i, Pair.Value);
					break;
				}
			}
		}
	}

	ASpotLight* SpawnFixtureSpotLight(
		UWorld* World,
		const FString& Label,
		const FVector& Location,
		const FRotator& Rotation,
		const FLinearColor& Color,
		float Intensity,
		float AttenuationRadius,
		float InnerCone,
		float OuterCone,
		bool bCastShadows)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASpotLight* Light = World->SpawnActor<ASpotLight>(ASpotLight::StaticClass(), Location, Rotation, Params);
		if (Light && Light->SpotLightComponent)
		{
			Light->SpotLightComponent->SetMobility(EComponentMobility::Movable);
			Light->SpotLightComponent->SetLightColor(Color);
			Light->SpotLightComponent->SetIntensity(Intensity);
			Light->SpotLightComponent->SetAttenuationRadius(AttenuationRadius);
			Light->SpotLightComponent->SetInnerConeAngle(InnerCone);
			Light->SpotLightComponent->SetOuterConeAngle(OuterCone);
			Light->SpotLightComponent->SetCastShadows(bCastShadows);
			Light->SpotLightComponent->bUseInverseSquaredFalloff = true;
			Light->SpotLightComponent->MaxDrawDistance = 4800.0f;
			Light->SpotLightComponent->MaxDistanceFadeRange = 800.0f;
			Light->SetActorLabel(Label);
		}
		return Light;
	}

	ARectLight* SpawnFixtureRectLight(
		UWorld* World,
		const FString& Label,
		const FVector& Location,
		const FRotator& Rotation,
		const FLinearColor& Color,
		float Intensity,
		float AttenuationRadius,
		float SourceWidth,
		float SourceHeight,
		bool bCastShadows)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ARectLight* Light = World->SpawnActor<ARectLight>(ARectLight::StaticClass(), Location, Rotation, Params);
		if (Light && Light->RectLightComponent)
		{
			Light->RectLightComponent->SetMobility(EComponentMobility::Movable);
			Light->RectLightComponent->SetLightColor(Color);
			Light->RectLightComponent->SetIntensity(Intensity);
			Light->RectLightComponent->SetAttenuationRadius(AttenuationRadius);
			Light->RectLightComponent->SetSourceWidth(SourceWidth);
			Light->RectLightComponent->SetSourceHeight(SourceHeight);
			Light->RectLightComponent->SetCastShadows(bCastShadows);
			Light->RectLightComponent->MaxDrawDistance = 4800.0f;
			Light->RectLightComponent->MaxDistanceFadeRange = 800.0f;
			Light->SetActorLabel(Label);
		}
		return Light;
	}

	ADecalActor* SpawnWearDecal(
		UWorld* World,
		const FString& Label,
		UMaterialInterface* DecalMat,
		const FVector& Location,
		const FRotator& Rotation,
		const FVector& DecalSize)
	{
		if (!World || !DecalMat)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADecalActor* Decal = World->SpawnActor<ADecalActor>(ADecalActor::StaticClass(), Location, Rotation, Params);
		if (Decal && Decal->GetDecal())
		{
			Decal->GetDecal()->SetDecalMaterial(DecalMat);
			Decal->GetDecal()->DecalSize = DecalSize;
			Decal->SetActorLabel(Label);
		}
		return Decal;
	}
}

void UGlasslineBenchmarkArtBuilder::LogDemoCharacterHierarchy()
{
	if (UBlueprintGeneratedClass* BPGC = LoadObject<UBlueprintGeneratedClass>(
		nullptr, TEXT("/Game/FirstPersonRifleAnimations/Blueprints/BP_DemoCharacter.BP_DemoCharacter_C")))
	{
		if (USimpleConstructionScript* SCS = BPGC->SimpleConstructionScript)
		{
			for (const USCS_Node* Node : SCS->GetAllNodes())
			{
				if (!Node || !Node->ComponentTemplate)
				{
					continue;
				}
				const USceneComponent* SceneComp = Cast<USceneComponent>(Node->ComponentTemplate);
				const FVector Loc = SceneComp ? SceneComp->GetRelativeLocation() : FVector::ZeroVector;
				const FRotator Rot = SceneComp ? SceneComp->GetRelativeRotation() : FRotator::ZeroRotator;
				UE_LOG(LogGlasslineArtBuilder, Display,
					TEXT("BP_DemoCharacter SCS Node=%s Parent=%s AttachSocket=%s RelLoc=(%.2f, %.2f, %.2f) RelRot=(%.2f, %.2f, %.2f)"),
					*Node->GetVariableName().ToString(),
					*Node->ParentComponentOrVariableName.ToString(),
					*Node->AttachToName.ToString(),
					Loc.X, Loc.Y, Loc.Z, Rot.Pitch, Rot.Yaw, Rot.Roll);
			}
		}
	}
}

bool UGlasslineBenchmarkArtBuilder::ImportAllBenchmarkAssets()
{
	const FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());

	// 1. Poly Haven 4K Texture Sets
	const TArray<FString> TextureIds = {
		TEXT("asphalt_02"),
		TEXT("concrete_wall_007"),
		TEXT("concrete_wall_008"),
		TEXT("concrete_tile_facade"),
		TEXT("corrugated_iron_02"),
		TEXT("blue_metal_plate")
	};

	for (const FString& Tid : TextureIds)
	{
		const FString SrcDir = ProjectDir / TEXT("ArtSource/Exports/PolyHaven/Textures") / Tid;
		const FString DestPkgDir = FString::Printf(TEXT("/Game/Glassline/Environment/Textures/%s"), *Tid);

		const FString DiffPath = SrcDir / FString::Printf(TEXT("%s_diff_4k.png"), *Tid);
		if (UObject* Obj = GlasslineArtInternal::ImportSingleFile(DiffPath, DestPkgDir))
		{
			GlasslineArtInternal::SavePackageObject(Obj);
		}

		const FString NorPath = SrcDir / FString::Printf(TEXT("%s_nor_dx_4k.png"), *Tid);
		if (UTexture2D* NorTex = Cast<UTexture2D>(GlasslineArtInternal::ImportSingleFile(NorPath, DestPkgDir)))
		{
			NorTex->CompressionSettings = TC_Normalmap;
			NorTex->SRGB = false;
			NorTex->PostEditChange();
			GlasslineArtInternal::SavePackageObject(NorTex);
		}

		const FString ArmPath = SrcDir / FString::Printf(TEXT("%s_arm_4k.png"), *Tid);
		if (UTexture2D* ArmTex = Cast<UTexture2D>(GlasslineArtInternal::ImportSingleFile(ArmPath, DestPkgDir)))
		{
			ArmTex->CompressionSettings = TC_Masks;
			ArmTex->SRGB = false;
			ArmTex->PostEditChange();
			GlasslineArtInternal::SavePackageObject(ArmTex);
		}
	}

	// 2. Night HDRI
	{
		const FString HdriDisk = ProjectDir / TEXT("ArtSource/Exports/PolyHaven/HDRI/vignaioli_night_4k.exr");
		if (UObject* HdriObj = GlasslineArtInternal::ImportSingleFile(HdriDisk, TEXT("/Game/Glassline/Environment/HDRI")))
		{
			GlasslineArtInternal::SavePackageObject(HdriObj);
		}
	}

	// 3. Poly Haven 7 Normalized Props
	struct FPropSpec
	{
		const TCHAR* Id;
		bool bNanite;
	};
	const FPropSpec Props[] = {
		{ TEXT("caged_hanging_light"), true },
		{ TEXT("modular_airduct_rectangular_01"), true },
		{ TEXT("concrete_road_barrier"), true },
		{ TEXT("modular_chainlink_fence"), false },
		{ TEXT("security_camera_01"), true },
		{ TEXT("utility_box_02"), true },
		{ TEXT("plastic_crate_02"), true }
	};

	for (const FPropSpec& Prop : Props)
	{
		const FString PropSrc = ProjectDir / FString::Printf(TEXT("ArtSource/Exports/PolyHaven/Meshes/%s/SM_%s.fbx"), Prop.Id, Prop.Id);
		const FString PropDest = FString::Printf(TEXT("/Game/Glassline/Environment/Props/%s"), Prop.Id);
		if (UObject* Obj = GlasslineArtInternal::ImportSingleFile(PropSrc, PropDest))
		{
			if (UStaticMesh* SM = Cast<UStaticMesh>(Obj))
			{
				GlasslineArtInternal::ConfigureStaticMeshForWorld(SM, Prop.bNanite, true);
			}
			GlasslineArtInternal::SavePackageObject(Obj);
		}
	}

	// 4. 4 Bespoke Grounded Cyberpunk Architectural Meshes
	const TArray<FString> BespokeNames = {
		TEXT("SM_MarketStall_Hero"),
		TEXT("SM_TransitSignFrame_Exchange"),
		TEXT("SM_ExchangeGlassCurtainWall"),
		TEXT("SM_RelayStation_Hero")
	};
	for (const FString& BName : BespokeNames)
	{
		const FString Src = ProjectDir / FString::Printf(TEXT("ArtSource/Exports/Bespoke/%s.fbx"), *BName);
		if (UObject* Obj = GlasslineArtInternal::ImportSingleFile(Src, TEXT("/Game/Glassline/Environment/Architecture")))
		{
			if (UStaticMesh* SM = Cast<UStaticMesh>(Obj))
			{
				const bool bEnableNanite = (BName != TEXT("SM_ExchangeGlassCurtainWall"));
				GlasslineArtInternal::ConfigureStaticMeshForWorld(SM, bEnableNanite, true);
			}
			GlasslineArtInternal::SavePackageObject(Obj);
		}
	}

	// 5. Procedural Tactical Audio WAVs (weapons, hitmarkers, relay alert, footsteps)
	const TArray<FString> AudioFiles = {
		TEXT("SFX_VX79_Fire.wav"),
		TEXT("SFX_VX79_DryFire.wav"),
		TEXT("SFX_VX79_Equip.wav"),
		TEXT("SFX_VX79_Reload_MagOut.wav"),
		TEXT("SFX_VX79_Reload_MagIn.wav"),
		TEXT("SFX_VX79_Reload_Bolt.wav"),
		TEXT("SFX_KP9_Fire.wav"),
		TEXT("SFX_S4_Fire.wav"),
		TEXT("SFX_Hitmarker.wav"),
		TEXT("SFX_Headshot.wav"),
		TEXT("SFX_RelayAlert.wav"),
		TEXT("SFX_Footstep_WetAsphalt.wav")
	};
	for (const FString& Wav : AudioFiles)
	{
		if (UObject* Obj = GlasslineArtInternal::ImportSingleFile(ProjectDir / TEXT("ArtSource/Audio") / Wav, TEXT("/Game/Glassline/Audio")))
		{
			GlasslineArtInternal::SavePackageObject(Obj);
		}
	}

	LogDemoCharacterHierarchy();
	return true;
}

bool UGlasslineBenchmarkArtBuilder::BuildPBRMaterialsAndInstances()
{
	auto LoadTex = [](const FString& Path) -> UTexture2D*
	{
		return LoadObject<UTexture2D>(nullptr, *Path);
	};

	UTexture2D* AsphaltDiff = LoadTex(TEXT("/Game/Glassline/Environment/Textures/asphalt_02/asphalt_02_diff_4k.asphalt_02_diff_4k"));
	UTexture2D* AsphaltNor = LoadTex(TEXT("/Game/Glassline/Environment/Textures/asphalt_02/asphalt_02_nor_dx_4k.asphalt_02_nor_dx_4k"));
	UTexture2D* AsphaltArm = LoadTex(TEXT("/Game/Glassline/Environment/Textures/asphalt_02/asphalt_02_arm_4k.asphalt_02_arm_4k"));

	// 1. M_Glassline_WetAsphalt — world-aligned UVs + multi-scale procedural puddle mask breaking up reflections
	{
		UMaterial* WetMat = GlasslineArtInternal::CreateOrResetMaterial(TEXT("/Game/Glassline/Environment/Materials/M_Glassline_WetAsphalt"));
		UMaterialEditorOnlyData* EdData = WetMat->GetEditorOnlyData();

		auto* WorldPos = Cast<UMaterialExpressionWorldPosition>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionWorldPosition::StaticClass(), -1100, -100));
		auto* MaskXY = Cast<UMaterialExpressionComponentMask>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionComponentMask::StaticClass(), -900, -250));
		MaskXY->R = 1; MaskXY->G = 1; MaskXY->B = 0; MaskXY->A = 0;
		MaskXY->Input.Connect(0, WorldPos);

		auto* TileSize = Cast<UMaterialExpressionScalarParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionScalarParameter::StaticClass(), -900, -120));
		TileSize->ParameterName = TEXT("WorldTileCm");
		TileSize->DefaultValue = 320.0f;

		auto* DivUV = Cast<UMaterialExpressionDivide>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionDivide::StaticClass(), -720, -220));
		DivUV->A.Connect(0, MaskXY);
		DivUV->B.Connect(0, TileSize);

		auto* DiffSample = Cast<UMaterialExpressionTextureSampleParameter2D>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -480, -350));
		DiffSample->ParameterName = TEXT("DiffuseTex");
		DiffSample->Texture = AsphaltDiff;
		DiffSample->SamplerType = SAMPLERTYPE_Color;
		DiffSample->Coordinates.Connect(0, DivUV);

		auto* NorSample = Cast<UMaterialExpressionTextureSampleParameter2D>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -480, 180));
		NorSample->ParameterName = TEXT("NormalTex");
		NorSample->Texture = AsphaltNor;
		NorSample->SamplerType = SAMPLERTYPE_Normal;
		NorSample->Coordinates.Connect(0, DivUV);

		auto* ArmSample = Cast<UMaterialExpressionTextureSampleParameter2D>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -480, -80));
		ArmSample->ParameterName = TEXT("ARMTex");
		ArmSample->Texture = AsphaltArm;
		ArmSample->SamplerType = SAMPLERTYPE_Masks;
		ArmSample->Coordinates.Connect(0, DivUV);

		// Multi-scale organic puddle noise mask driven by world position
		auto* PuddleNoise = Cast<UMaterialExpressionNoise>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionNoise::StaticClass(), -820, 320));
		PuddleNoise->Position.Connect(0, WorldPos);
		PuddleNoise->Scale = 0.0028f;
		PuddleNoise->Levels = 4;
		PuddleNoise->OutputMin = -0.35f;
		PuddleNoise->OutputMax = 1.30f;

		auto* PuddleMask = Cast<UMaterialExpressionClamp>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionClamp::StaticClass(), -600, 320));
		PuddleMask->Input.Connect(0, PuddleNoise);

		// Wet darkening of base color
		auto* WetDarkColor = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionMultiply::StaticClass(), -220, -400));
		auto* DarkFactor = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionConstant::StaticClass(), -420, -450));
		DarkFactor->R = 0.34f;
		WetDarkColor->A.Connect(0, DiffSample);
		WetDarkColor->B.Connect(0, DarkFactor);

		auto* BaseLerp = Cast<UMaterialExpressionLinearInterpolate>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionLinearInterpolate::StaticClass(), -40, -340));
		BaseLerp->A.Connect(0, DiffSample);
		BaseLerp->B.Connect(0, WetDarkColor);
		BaseLerp->Alpha.Connect(0, PuddleMask);

		// Roughness: ARM.G (output 2) modulated toward mirror puddle roughness 0.035 in puddles vs damp 0.62 outside
		auto* RoughScale = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionMultiply::StaticClass(), -240, -60));
		auto* DampMult = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionConstant::StaticClass(), -420, -20));
		DampMult->R = 0.78f;
		RoughScale->A.Connect(2, ArmSample);
		RoughScale->B.Connect(0, DampMult);

		auto* PuddleRough = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionConstant::StaticClass(), -240, 80));
		PuddleRough->R = 0.038f;

		auto* RoughLerp = Cast<UMaterialExpressionLinearInterpolate>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionLinearInterpolate::StaticClass(), -40, 10));
		RoughLerp->A.Connect(0, RoughScale);
		RoughLerp->B.Connect(0, PuddleRough);
		RoughLerp->Alpha.Connect(0, PuddleMask);

		// Flatten normal inside standing puddles (lerp toward flat tangent normal 0,0,1)
		auto* FlatNormal = Cast<UMaterialExpressionConstant3Vector>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionConstant3Vector::StaticClass(), -420, 380));
		FlatNormal->Constant = FLinearColor(0.0f, 0.0f, 1.0f);

		auto* PuddleFlatAlpha = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionMultiply::StaticClass(), -400, 260));
		auto* FlatAmt = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionConstant::StaticClass(), -560, 440));
		FlatAmt->R = 0.88f;
		PuddleFlatAlpha->A.Connect(0, PuddleMask);
		PuddleFlatAlpha->B.Connect(0, FlatAmt);

		auto* NorLerp = Cast<UMaterialExpressionLinearInterpolate>(
			UMaterialEditingLibrary::CreateMaterialExpression(WetMat, UMaterialExpressionLinearInterpolate::StaticClass(), -40, 220));
		NorLerp->A.Connect(0, NorSample);
		NorLerp->B.Connect(0, FlatNormal);
		NorLerp->Alpha.Connect(0, PuddleFlatAlpha);

		EdData->BaseColor.Connect(0, BaseLerp);
		EdData->Roughness.Connect(0, RoughLerp);
		EdData->Normal.Connect(0, NorLerp);
		EdData->AmbientOcclusion.Connect(1, ArmSample);

		WetMat->bUsedWithNanite = true;
		WetMat->PostEditChange();
		UMaterialEditingLibrary::RecompileMaterial(WetMat);
		GlasslineArtInternal::SavePackageObject(WetMat);
	}

	// 2. M_Glassline_PBR_Surface + Material Instances (Concrete, Corrugated, Brushed/Dark Steel)
	UMaterial* PBRMaster = GlasslineArtInternal::CreateOrResetMaterial(TEXT("/Game/Glassline/Environment/Materials/M_Glassline_PBR_Surface"));
	{
		UMaterialEditorOnlyData* EdData = PBRMaster->GetEditorOnlyData();

		auto* TexCoord = Cast<UMaterialExpressionTextureCoordinate>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionTextureCoordinate::StaticClass(), -900, -180));
		auto* UVScale = Cast<UMaterialExpressionScalarParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionScalarParameter::StaticClass(), -900, -60));
		UVScale->ParameterName = TEXT("UVTile");
		UVScale->DefaultValue = 1.0f;

		auto* MulUV = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionMultiply::StaticClass(), -700, -140));
		MulUV->A.Connect(0, TexCoord);
		MulUV->B.Connect(0, UVScale);

		auto* DiffSample = Cast<UMaterialExpressionTextureSampleParameter2D>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -480, -280));
		DiffSample->ParameterName = TEXT("DiffuseTex");
		DiffSample->Texture = LoadTex(TEXT("/Game/Glassline/Environment/Textures/concrete_wall_007/concrete_wall_007_diff_4k.concrete_wall_007_diff_4k"));
		DiffSample->SamplerType = SAMPLERTYPE_Color;
		DiffSample->Coordinates.Connect(0, MulUV);

		auto* TintParam = Cast<UMaterialExpressionVectorParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionVectorParameter::StaticClass(), -480, -440));
		TintParam->ParameterName = TEXT("Tint");
		TintParam->DefaultValue = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

		auto* MulBase = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionMultiply::StaticClass(), -220, -320));
		MulBase->A.Connect(0, DiffSample);
		MulBase->B.Connect(0, TintParam);

		auto* ArmSample = Cast<UMaterialExpressionTextureSampleParameter2D>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -480, -40));
		ArmSample->ParameterName = TEXT("ARMTex");
		ArmSample->Texture = LoadTex(TEXT("/Game/Glassline/Environment/Textures/concrete_wall_007/concrete_wall_007_arm_4k.concrete_wall_007_arm_4k"));
		ArmSample->SamplerType = SAMPLERTYPE_Masks;
		ArmSample->Coordinates.Connect(0, MulUV);

		auto* RoughMult = Cast<UMaterialExpressionScalarParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionScalarParameter::StaticClass(), -420, 120));
		RoughMult->ParameterName = TEXT("RoughnessMult");
		RoughMult->DefaultValue = 1.0f;

		auto* MulRough = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionMultiply::StaticClass(), -200, 40));
		MulRough->A.Connect(2, ArmSample);
		MulRough->B.Connect(0, RoughMult);

		auto* ClampRough = Cast<UMaterialExpressionClamp>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionClamp::StaticClass(), -60, 40));
		ClampRough->MinDefault = 0.04f;
		ClampRough->MaxDefault = 0.98f;
		ClampRough->Input.Connect(0, MulRough);

		auto* MetalMult = Cast<UMaterialExpressionScalarParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionScalarParameter::StaticClass(), -420, 220));
		MetalMult->ParameterName = TEXT("MetallicMult");
		MetalMult->DefaultValue = 1.0f;

		auto* MulMetal = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionMultiply::StaticClass(), -200, 180));
		MulMetal->A.Connect(3, ArmSample);
		MulMetal->B.Connect(0, MetalMult);

		auto* NorSample = Cast<UMaterialExpressionTextureSampleParameter2D>(
			UMaterialEditingLibrary::CreateMaterialExpression(PBRMaster, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -480, 320));
		NorSample->ParameterName = TEXT("NormalTex");
		NorSample->Texture = LoadTex(TEXT("/Game/Glassline/Environment/Textures/concrete_wall_007/concrete_wall_007_nor_dx_4k.concrete_wall_007_nor_dx_4k"));
		NorSample->SamplerType = SAMPLERTYPE_Normal;
		NorSample->Coordinates.Connect(0, MulUV);

		EdData->BaseColor.Connect(0, MulBase);
		EdData->Roughness.Connect(0, ClampRough);
		EdData->Metallic.Connect(0, MulMetal);
		EdData->Normal.Connect(0, NorSample);
		EdData->AmbientOcclusion.Connect(1, ArmSample);

		PBRMaster->bUsedWithNanite = true;
		PBRMaster->bUsedWithSkeletalMesh = true;
		PBRMaster->PostEditChange();
		UMaterialEditingLibrary::RecompileMaterial(PBRMaster);
		GlasslineArtInternal::SavePackageObject(PBRMaster);
	}

	auto CreatePBRInstance = [&](const FString& InstName, const FString& TexId, const FLinearColor& Tint, float UVTile, float RoughMult, float MetalMult)
	{
		TMap<FName, UTexture*> TMapVal;
		TMapVal.Add(TEXT("DiffuseTex"), LoadTex(FString::Printf(TEXT("/Game/Glassline/Environment/Textures/%s/%s_diff_4k.%s_diff_4k"), *TexId, *TexId, *TexId)));
		TMapVal.Add(TEXT("NormalTex"), LoadTex(FString::Printf(TEXT("/Game/Glassline/Environment/Textures/%s/%s_nor_dx_4k.%s_nor_dx_4k"), *TexId, *TexId, *TexId)));
		TMapVal.Add(TEXT("ARMTex"), LoadTex(FString::Printf(TEXT("/Game/Glassline/Environment/Textures/%s/%s_arm_4k.%s_arm_4k"), *TexId, *TexId, *TexId)));

		TMap<FName, float> SMapVal;
		SMapVal.Add(TEXT("UVTile"), UVTile);
		SMapVal.Add(TEXT("RoughnessMult"), RoughMult);
		SMapVal.Add(TEXT("MetallicMult"), MetalMult);

		TMap<FName, FLinearColor> VMapVal;
		VMapVal.Add(TEXT("Tint"), Tint);

		return GlasslineArtInternal::CreateOrUpdateMIC(
			FString::Printf(TEXT("/Game/Glassline/Environment/Materials/%s"), *InstName),
			PBRMaster,
			TMapVal, SMapVal, VMapVal);
	};

	CreatePBRInstance(TEXT("MI_Concrete_Cast"), TEXT("concrete_wall_007"), FLinearColor(0.85f, 0.87f, 0.90f), 1.2f, 0.85f, 0.0f);
	CreatePBRInstance(TEXT("MI_Concrete_Chipped"), TEXT("concrete_wall_008"), FLinearColor(0.82f, 0.84f, 0.86f), 1.4f, 0.88f, 0.0f);
	CreatePBRInstance(TEXT("MI_Concrete_TransitFacade"), TEXT("concrete_tile_facade"), FLinearColor(0.92f, 0.94f, 0.96f), 1.1f, 0.72f, 0.0f);
	CreatePBRInstance(TEXT("MI_Corrugated_Shutter"), TEXT("corrugated_iron_02"), FLinearColor(0.82f, 0.85f, 0.88f), 1.5f, 0.75f, 1.0f);
	CreatePBRInstance(TEXT("MI_Brushed_Metal"), TEXT("blue_metal_plate"), FLinearColor(0.75f, 0.78f, 0.84f), 1.3f, 0.65f, 1.0f);
	CreatePBRInstance(TEXT("MI_Dark_Steel"), TEXT("blue_metal_plate"), FLinearColor(0.22f, 0.24f, 0.28f), 1.5f, 0.58f, 1.0f);
	CreatePBRInstance(TEXT("MI_Tactical_Sleeve"), TEXT("blue_metal_plate"), FLinearColor(0.08f, 0.10f, 0.13f), 4.0f, 0.90f, 0.12f);

	// 3. M_Glassline_ArchitecturalGlass
	{
		UMaterial* GlassMat = GlasslineArtInternal::CreateOrResetMaterial(TEXT("/Game/Glassline/Environment/Materials/M_Glassline_ArchitecturalGlass"));
		GlassMat->BlendMode = BLEND_Translucent;
		GlassMat->TranslucencyLightingMode = TLM_Surface;
		UMaterialEditorOnlyData* EdData = GlassMat->GetEditorOnlyData();

		auto* Col = Cast<UMaterialExpressionConstant3Vector>(
			UMaterialEditingLibrary::CreateMaterialExpression(GlassMat, UMaterialExpressionConstant3Vector::StaticClass(), -300, -100));
		Col->Constant = FLinearColor(0.50f, 0.72f, 0.82f);

		auto* Rough = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(GlassMat, UMaterialExpressionConstant::StaticClass(), -300, 20));
		Rough->R = 0.06f;

		auto* Spec = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(GlassMat, UMaterialExpressionConstant::StaticClass(), -300, 100));
		Spec->R = 0.92f;

		auto* Opacity = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(GlassMat, UMaterialExpressionConstant::StaticClass(), -300, 180));
		Opacity->R = 0.30f;

		EdData->BaseColor.Connect(0, Col);
		EdData->Roughness.Connect(0, Rough);
		EdData->Specular.Connect(0, Spec);
		EdData->Opacity.Connect(0, Opacity);

		GlassMat->bUsedWithSkeletalMesh = true;
		GlassMat->PostEditChange();
		UMaterialEditingLibrary::RecompileMaterial(GlassMat);
		GlasslineArtInternal::SavePackageObject(GlassMat);
	}

	// 4. M_Glassline_Emissive + Emissive Fixture Instances
	UMaterial* EmissiveMaster = GlasslineArtInternal::CreateOrResetMaterial(TEXT("/Game/Glassline/Environment/Materials/M_Glassline_Emissive"));
	{
		UMaterialEditorOnlyData* EdData = EmissiveMaster->GetEditorOnlyData();
		auto* EColor = Cast<UMaterialExpressionVectorParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(EmissiveMaster, UMaterialExpressionVectorParameter::StaticClass(), -420, -100));
		EColor->ParameterName = TEXT("EmissiveColor");
		EColor->DefaultValue = FLinearColor(1.0f, 1.0f, 1.0f);

		auto* EPower = Cast<UMaterialExpressionScalarParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(EmissiveMaster, UMaterialExpressionScalarParameter::StaticClass(), -420, 60));
		EPower->ParameterName = TEXT("EmissiveIntensity");
		EPower->DefaultValue = 5.0f;

		auto* EMul = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(EmissiveMaster, UMaterialExpressionMultiply::StaticClass(), -180, -20));
		EMul->A.Connect(0, EColor);
		EMul->B.Connect(0, EPower);

		auto* DarkBase = Cast<UMaterialExpressionConstant3Vector>(
			UMaterialEditingLibrary::CreateMaterialExpression(EmissiveMaster, UMaterialExpressionConstant3Vector::StaticClass(), -180, -160));
		DarkBase->Constant = FLinearColor(0.05f, 0.05f, 0.05f);

		EdData->BaseColor.Connect(0, DarkBase);
		EdData->EmissiveColor.Connect(0, EMul);

		EmissiveMaster->bUsedWithNanite = true;
		EmissiveMaster->bUsedWithSkeletalMesh = true;
		EmissiveMaster->PostEditChange();
		UMaterialEditingLibrary::RecompileMaterial(EmissiveMaster);
		GlasslineArtInternal::SavePackageObject(EmissiveMaster);
	}

	auto CreateEmissiveMIC = [&](const FString& Name, const FLinearColor& Col, float Intensity)
	{
		TMap<FName, UTexture*> NoTex;
		TMap<FName, float> SMap;
		SMap.Add(TEXT("EmissiveIntensity"), Intensity);
		TMap<FName, FLinearColor> VMap;
		VMap.Add(TEXT("EmissiveColor"), Col);
		GlasslineArtInternal::CreateOrUpdateMIC(FString::Printf(TEXT("/Game/Glassline/Environment/Materials/%s"), *Name), EmissiveMaster, NoTex, SMap, VMap);
	};

	CreateEmissiveMIC(TEXT("MI_Emissive_Amber"), FLinearColor(1.0f, 0.52f, 0.14f), 6.0f);
	CreateEmissiveMIC(TEXT("MI_Emissive_Cyan"), FLinearColor(0.14f, 0.85f, 1.0f), 7.5f);
	CreateEmissiveMIC(TEXT("MI_Emissive_NeutralLamp"), FLinearColor(0.92f, 0.96f, 1.0f), 9.0f);
	CreateEmissiveMIC(TEXT("MI_Emissive_Magenta"), FLinearColor(0.95f, 0.12f, 0.68f), 8.5f);

	// 5. M_Glassline_WetPuddleDecal (Glossy puddle & oil sheen deferred decal)
	{
		UMaterial* DecalMat = GlasslineArtInternal::CreateOrResetMaterial(TEXT("/Game/Glassline/Environment/Materials/M_Glassline_WetPuddleDecal"));
		DecalMat->MaterialDomain = MD_DeferredDecal;
		DecalMat->BlendMode = BLEND_Translucent;
		DecalMat->DecalBlendMode = DBM_Translucent;
		UMaterialEditorOnlyData* EdData = DecalMat->GetEditorOnlyData();

		auto* Col = Cast<UMaterialExpressionConstant3Vector>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionConstant3Vector::StaticClass(), -360, -180));
		Col->Constant = FLinearColor(0.025f, 0.030f, 0.038f);

		auto* Rough = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionConstant::StaticClass(), -360, -60));
		Rough->R = 0.025f;

		auto* WorldPosDecal = Cast<UMaterialExpressionWorldPosition>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionWorldPosition::StaticClass(), -780, 120));
		auto* PuddleNoise = Cast<UMaterialExpressionNoise>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionNoise::StaticClass(), -580, 120));
		PuddleNoise->Position.Connect(0, WorldPosDecal);
		PuddleNoise->Scale = 0.0085f;
		PuddleNoise->Levels = 3;
		PuddleNoise->OutputMin = -0.25f;
		PuddleNoise->OutputMax = 1.15f;

		auto* ClampMask = Cast<UMaterialExpressionClamp>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionClamp::StaticClass(), -420, 120));
		ClampMask->Input.Connect(0, PuddleNoise);

		auto* OpMul = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionMultiply::StaticClass(), -260, 120));
		auto* OpStr = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(DecalMat, UMaterialExpressionConstant::StaticClass(), -420, 260));
		OpStr->R = 0.78f;
		OpMul->A.Connect(0, ClampMask);
		OpMul->B.Connect(0, OpStr);

		EdData->BaseColor.Connect(0, Col);
		EdData->Roughness.Connect(0, Rough);
		EdData->Opacity.Connect(0, OpMul);

		UMaterialEditingLibrary::RecompileMaterial(DecalMat);
		GlasslineArtInternal::SavePackageObject(DecalMat);
	}

	return true;
}

bool UGlasslineBenchmarkArtBuilder::BuildExchangeVisualBenchmarkWorld(UWorld* World)
{
	if (!World)
	{
		return false;
	}

	// Load materials
	UMaterialInterface* MatWetAsphalt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/M_Glassline_WetAsphalt.M_Glassline_WetAsphalt"));
	UMaterialInterface* MatConcreteCast = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Concrete_Cast.MI_Concrete_Cast"));
	UMaterialInterface* MatConcreteChipped = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Concrete_Chipped.MI_Concrete_Chipped"));
	UMaterialInterface* MatConcreteFacade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Concrete_TransitFacade.MI_Concrete_TransitFacade"));
	UMaterialInterface* MatCorrugated = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Corrugated_Shutter.MI_Corrugated_Shutter"));
	UMaterialInterface* MatBrushedMetal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Brushed_Metal.MI_Brushed_Metal"));
	UMaterialInterface* MatDarkSteel = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Dark_Steel.MI_Dark_Steel"));
	UMaterialInterface* MatGlass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/M_Glassline_ArchitecturalGlass.M_Glassline_ArchitecturalGlass"));
	UMaterialInterface* MatEmitAmber = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Emissive_Amber.MI_Emissive_Amber"));
	UMaterialInterface* MatEmitCyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Emissive_Cyan.MI_Emissive_Cyan"));
	UMaterialInterface* MatPuddleDecal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/M_Glassline_WetPuddleDecal.M_Glassline_WetPuddleDecal"));

	// Load meshes
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));

	UStaticMesh* MarketStallMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Architecture/SM_MarketStall_Hero.SM_MarketStall_Hero"));
	UStaticMesh* TransitSignMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Architecture/SM_TransitSignFrame_Exchange.SM_TransitSignFrame_Exchange"));
	UStaticMesh* GlassWallMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Architecture/SM_ExchangeGlassCurtainWall.SM_ExchangeGlassCurtainWall"));

	UStaticMesh* CagedLightMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/caged_hanging_light/SM_caged_hanging_light.SM_caged_hanging_light"));
	UStaticMesh* AirductMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/modular_airduct_rectangular_01/SM_modular_airduct_rectangular_01.SM_modular_airduct_rectangular_01"));
	UStaticMesh* BarrierMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/concrete_road_barrier/SM_concrete_road_barrier.SM_concrete_road_barrier"));
	UStaticMesh* ChainlinkMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/modular_chainlink_fence/SM_modular_chainlink_fence.SM_modular_chainlink_fence"));
	UStaticMesh* CameraMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/security_camera_01/SM_security_camera_01.SM_security_camera_01"));
	UStaticMesh* UtilityBoxMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/utility_box_02/SM_utility_box_02.SM_utility_box_02"));
	UStaticMesh* CrateMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Props/plastic_crate_02/SM_plastic_crate_02.SM_plastic_crate_02"));

	// NY_Subway & ModularSubwayTunnels installed Fab assets
	UStaticMesh* TurnstileFullMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Turnstile_Full_01.SM_RSG_Subway_Turnstile_Full_01"));
	UStaticMesh* TicketVendingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Ticket_Vending_01.SM_RSG_Subway_Ticket_Vending_01"));
	UStaticMesh* SnackVendingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Vending_Machine_Snacks.SM_RSG_Subway_Vending_Machine_Snacks"));
	UStaticMesh* WaterVendingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Vending_Machine_Water.SM_RSG_Subway_Vending_Machine_Water"));
	UStaticMesh* InfoStandMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Information_Stand_01.SM_RSG_Subway_Information_Stand_01"));
	UStaticMesh* LightboxMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Lightbox_01.SM_RSG_Subway_Lightbox_01"));
	UStaticMesh* HelpPointMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NY_Subway/Meshes/SM_RSG_Subway_Help_Point_01.SM_RSG_Subway_Help_Point_01"));

	UStaticMesh* SubwayWallPlane = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Tunnel/SM_Plane_0.SM_Plane_0"));
	UStaticMesh* SubwayDoor = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Doors/SM_Door_1.SM_Door_1"));
	UStaticMesh* SubwaySupport = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Support_object/SM_metall_support_1.SM_metall_support_1"));
	UStaticMesh* SubwayFence = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Support_object/SM_metal_fencing.SM_metal_fencing"));
	UStaticMesh* SubwayLattice = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Support_object/SM_lattice.SM_lattice"));
	UStaticMesh* SubwayWire = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Wire/SM_Wire_tunnel_1.SM_Wire_tunnel_1"));
	UStaticMesh* SubwayElecPanel = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Electrical_equipment/SM_Electrical_Panel_1.SM_Electrical_Panel_1"));
	UStaticMesh* SubwayControlPanel = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Electrical_equipment/SM_Control_panel_1a.SM_Control_panel_1a"));
	UStaticMesh* SubwayWoodBox = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Wood_box_Workshop/SM_wood_box_1.SM_wood_box_1"));
	UStaticMesh* SubwayLightGalogen = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/light/SM_light_light_light_galogen_1_big.SM_light_light_light_galogen_1_big"));
	UStaticMesh* SubwaySignElectric = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Doors/SM_Plate_electric.SM_Plate_electric"));
	UStaticMesh* SubwaySignRestricted = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ModularSubwayTunnels/Meshes/Doors/SM_Plate_no_unauthorized_entry.SM_Plate_no_unauthorized_entry"));

	// Build Material Slot Maps for our multi-slot bespoke Blender meshes
	TMap<FName, UMaterialInterface*> MarketSlotMap;
	MarketSlotMap.Add(TEXT("MI_DarkSteel"), MatDarkSteel);
	MarketSlotMap.Add(TEXT("MI_CorrugatedMetal"), MatCorrugated);
	MarketSlotMap.Add(TEXT("MI_Concrete"), MatConcreteChipped);
	MarketSlotMap.Add(TEXT("MI_EmissiveAmber"), MatEmitAmber);

	TMap<FName, UMaterialInterface*> SignSlotMap;
	SignSlotMap.Add(TEXT("MI_DarkSteel"), MatDarkSteel);
	SignSlotMap.Add(TEXT("MI_EmissiveCyan"), MatEmitCyan);

	TMap<FName, UMaterialInterface*> GlassWallSlotMap;
	GlassWallSlotMap.Add(TEXT("MI_Concrete"), MatConcreteFacade);
	GlassWallSlotMap.Add(TEXT("MI_DarkSteel"), MatDarkSteel);
	GlassWallSlotMap.Add(TEXT("MI_ArchitecturalGlass"), MatGlass);

	// 1. Solid Wet Asphalt Slab (top at exact Z=0, eliminating coplanar Z-fighting with sub-slab)
	GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Floor_TerminalWetAsphalt"), CubeMesh,
		FVector(0.0f, 200.0f, -25.0f), FRotator::ZeroRotator,
		FVector(96.0f, 80.0f, 0.5f),
		MatWetAsphalt, true, true);

	// Raised concrete transit curb platform apron around Exchange Relay (Z: 0..20cm)
	if (CubeMesh && MatConcreteFacade)
	{
		GlasslineArtInternal::SpawnMeshActor(
			World, TEXT("Exchange_RelayPlatformApron"), CubeMesh,
			FVector(750.0f, 0.0f, 10.0f), FRotator::ZeroRotator,
			FVector(3.4f, 3.4f, 0.20f), MatConcreteFacade, true, true);
	}

	// 2. Perimeter Walls & Tactical Dividers dressed with real concrete PBR + ModularSubwayTunnels panels
	auto SpawnConcreteWall = [&](const FString& Label, const FVector& Loc, const FVector& SizeCm, UMaterialInterface* Mat)
	{
		GlasslineArtInternal::SpawnMeshActor(
			World, Label, CubeMesh, Loc, FRotator::ZeroRotator, SizeCm / 100.0f, Mat, true, true);
	};

	SpawnConcreteWall(TEXT("Wall_PerimeterNorth"), FVector(0.0f, -3550.0f, 270.0f), FVector(9400.0f, 120.0f, 540.0f), MatConcreteCast);
	SpawnConcreteWall(TEXT("Wall_PerimeterSouth"), FVector(0.0f, 3950.0f, 270.0f), FVector(9400.0f, 120.0f, 540.0f), MatConcreteCast);
	SpawnConcreteWall(TEXT("Wall_PerimeterWest"), FVector(-4550.0f, 200.0f, 270.0f), FVector(120.0f, 7600.0f, 540.0f), MatConcreteCast);
	SpawnConcreteWall(TEXT("Wall_PerimeterEast"), FVector(4550.0f, 200.0f, 270.0f), FVector(120.0f, 7600.0f, 540.0f), MatConcreteCast);

	SpawnConcreteWall(TEXT("Cover_RunnerSpawnShield"), FVector(-2550.0f, 0.0f, 180.0f), FVector(140.0f, 1200.0f, 360.0f), MatConcreteFacade);
	SpawnConcreteWall(TEXT("Cover_WardenSpawnShield"), FVector(2450.0f, 0.0f, 180.0f), FVector(140.0f, 1300.0f, 360.0f), MatConcreteFacade);
	SpawnConcreteWall(TEXT("Wall_LaneDividerNorth"), FVector(-1250.0f, -550.0f, 190.0f), FVector(1800.0f, 140.0f, 380.0f), MatConcreteChipped);
	SpawnConcreteWall(TEXT("Wall_LaneDividerSouth"), FVector(-1250.0f, 550.0f, 190.0f), FVector(1800.0f, 140.0f, 380.0f), MatConcreteChipped);
	SpawnConcreteWall(TEXT("Cover_CentralSpineBlock"), FVector(-1100.0f, 0.0f, 150.0f), FVector(280.0f, 440.0f, 300.0f), MatDarkSteel);

	// 3. BENCHMARK ZONE 1: STREET MARKET ENTRANCE -> THRESHOLD (zero proxy geometry!)
	// Bespoke Market Stalls along South wall of Market lane facing +Y
	if (AStaticMeshActor* Stall1 = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Market_Stall_Hero_01"), MarketStallMesh,
		FVector(-1650.0f, -1850.0f, 0.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, true, true))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(Stall1, MarketSlotMap);
	}
	if (AStaticMeshActor* Stall2 = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Market_Stall_Hero_02"), MarketStallMesh,
		FVector(-850.0f, -1850.0f, 0.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, true, true))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(Stall2, MarketSlotMap);
	}
	// Third market booth anchoring the far West street-market corner
	if (AStaticMeshActor* Stall3 = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Market_Stall_Hero_WestEntry"), MarketStallMesh,
		FVector(-2250.0f, -1350.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(0.92f), nullptr, true, true))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(Stall3, MarketSlotMap);
	}

	// North Market corridor architectural façade cladding (along Wall_LaneDividerNorth Y=-625, facing -Y into market)
	for (int32 Bay = 0; Bay < 4; ++Bay)
	{
		const float BayX = -1850.0f + Bay * 420.0f;
		if (SubwayWallPlane)
		{
			GlasslineArtInternal::SpawnMeshActor(
				World, FString::Printf(TEXT("Market_WallFacade_%02d"), Bay), SubwayWallPlane,
				FVector(BayX, -630.0f, 0.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), MatConcreteFacade, false, false);
		}
		if (SubwaySupport)
		{
			GlasslineArtInternal::SpawnMeshActor(
				World, FString::Printf(TEXT("Market_SteelColumn_%02d"), Bay), SubwaySupport,
				FVector(BayX - 180.0f, -650.0f, 0.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, false, false);
		}
	}

	// Doors, electrical panels, vending, and crates along Street Market
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_ServiceDoor_01"), SubwayDoor, FVector(-1400.0f, -635.0f, 0.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, false);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_ElecPanel_01"), SubwayElecPanel, FVector(-1080.0f, -640.0f, 110.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, false);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_UtilityBox_01"), UtilityBoxMesh, FVector(-680.0f, -655.0f, 0.0f), FRotator(0.0f, -90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_SecurityCam_01"), CameraMesh, FVector(-340.0f, -670.0f, 330.0f), FRotator(-15.0f, -135.0f, 0.0f), FVector(1.0f), nullptr, false, false);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_SignPlate_Elec"), SubwaySignElectric, FVector(-1080.0f, -652.0f, 225.0f), FRotator::ZeroRotator, FVector(1.2f), nullptr, false, false);

	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_Vending_Snacks"), SnackVendingMesh, FVector(-1250.0f, -1840.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_Vending_Water"), WaterVendingMesh, FVector(-520.0f, -1840.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_Crate_01"), CrateMesh, FVector(-1460.0f, -1580.0f, 0.0f), FRotator(0.0f, 18.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_Crate_02"), CrateMesh, FVector(-1410.0f, -1595.0f, 26.0f), FRotator(0.0f, -12.0f, 0.0f), FVector(1.0f), nullptr, false, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Market_Barrier_Entry"), BarrierMesh, FVector(-1950.0f, -1480.0f, 0.0f), FRotator(0.0f, 75.0f, 0.0f), FVector(1.0f), nullptr, true, true);

	// 4. BENCHMARK ZONE 2: EXCHANGE THRESHOLD PORTAL (Glass Curtain Wall + Turnstiles + Cyan Transit Sign)
	if (AStaticMeshActor* CurtainNorth = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Exchange_Threshold_GlassWallNorth"), GlassWallMesh,
		FVector(-250.0f, -1450.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(CurtainNorth, GlassWallSlotMap);
	}
	if (AStaticMeshActor* CurtainConcourseN = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Exchange_Concourse_GlassWallN"), GlassWallMesh,
		FVector(420.0f, -1580.0f, 0.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, true, true))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(CurtainConcourseN, GlassWallSlotMap);
	}
	if (AStaticMeshActor* CurtainConcourseN2 = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Exchange_Concourse_GlassWallN2"), GlassWallMesh,
		FVector(860.0f, -1580.0f, 0.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, true, true))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(CurtainConcourseN2, GlassWallSlotMap);
	}

	// Suspended Cyan Exchange Transit Sign above the Street Market -> Exchange threshold!
	if (AStaticMeshActor* TransitSign = GlasslineArtInternal::SpawnMeshActor(
		World, TEXT("Exchange_TransitSign_Hero"), TransitSignMesh,
		FVector(-250.0f, -960.0f, 315.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, false, false))
	{
		GlasslineArtInternal::ApplyMaterialSlotsByName(TransitSign, SignSlotMap);
	}
	// Turnstiles & Fare Gate flanking the walkable Market -> Exchange threshold (leaves clear >320 cm center lane at Y=-900..-1150)
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_Turnstile_Bank_N"), TurnstileFullMesh, FVector(-240.0f, -660.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_TicketVending_01"), TicketVendingMesh, FVector(-50.0f, -1480.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_Sign_Restricted"), SubwaySignRestricted, FVector(-250.0f, -1280.0f, 220.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.2f), nullptr, false, false);

	// 5. BENCHMARK ZONE 3: EXCHANGE DISPATCH HALL & RELAY PLATFORM
	// Overhead terminal ceiling structure + ducts + cables + hanging industrial fixtures
	for (int32 GridX = -1500; GridX <= 1500; GridX += 750)
	{
		GlasslineArtInternal::SpawnMeshActor(
			World, FString::Printf(TEXT("Exchange_Airduct_%d"), GridX), AirductMesh,
			FVector(static_cast<float>(GridX), -350.0f, 520.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, false, false);
		GlasslineArtInternal::SpawnMeshActor(
			World, FString::Printf(TEXT("Exchange_WireConduit_%d"), GridX), SubwayWire,
			FVector(static_cast<float>(GridX), -850.0f, 455.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, false, false);
	}

	// Visible overhead light fixtures (Street Market -> Threshold -> Exchange Dispatch -> Relay)
	const FVector FixtureLocs[] = {
		FVector(-1250.0f, -1120.0f, 445.0f),
		FVector(-450.0f, -960.0f, 445.0f),
		FVector(250.0f, -450.0f, 465.0f),
		FVector(750.0f, 0.0f, 480.0f),
		FVector(1250.0f, -350.0f, 465.0f),
		FVector(750.0f, 550.0f, 465.0f)
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(FixtureLocs); ++i)
	{
		GlasslineArtInternal::SpawnMeshActor(
			World, FString::Printf(TEXT("Fixture_CagedHanging_%02d"), i + 1), CagedLightMesh,
			FixtureLocs[i], FRotator(0.0f, (i % 2 == 0) ? 0.0f : 90.0f, 0.0f), FVector(1.0f), nullptr, false, false);
	}
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Fixture_ExchangeGalogen_N"), SubwayLightGalogen, FVector(450.0f, -1050.0f, 410.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, false, false);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Fixture_ExchangeGalogen_S"), SubwayLightGalogen, FVector(1050.0f, 950.0f, 410.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, false, false);

	// Cargo Cage NW (420, -380) & SE (1080, 380) built from chainlink fence, concrete barriers, control panels, wood crates
	auto BuildCargoCageCover = [&](const FString& Prefix, const FVector& Center)
	{
		GlasslineArtInternal::SpawnMeshActor(World, Prefix + TEXT("_BaseCore"), CubeMesh, Center + FVector(0.0f, 0.0f, 105.0f), FRotator::ZeroRotator, FVector(2.0f, 2.4f, 2.1f), MatDarkSteel, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, Prefix + TEXT("_Fence"), ChainlinkMesh, Center + FVector(0.0f, 0.0f, 0.0f), FRotator::ZeroRotator, FVector(0.28f, 1.0f, 0.92f), nullptr, false, false);
		GlasslineArtInternal::SpawnMeshActor(World, Prefix + TEXT("_Barrier"), BarrierMesh, Center + FVector(-140.0f, 0.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, Prefix + TEXT("_WoodBox"), SubwayWoodBox, Center + FVector(135.0f, -55.0f, 0.0f), FRotator(0.0f, 12.0f, 0.0f), FVector(1.0f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, Prefix + TEXT("_ControlPanel"), SubwayControlPanel, Center + FVector(0.0f, 138.0f, 0.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, true);
	};
	BuildCargoCageCover(TEXT("Exchange_CargoCage_NW"), FVector(420.0f, -380.0f, 0.0f));
	BuildCargoCageCover(TEXT("Exchange_CargoCage_SE"), FVector(1080.0f, 380.0f, 0.0f));

	// Exchange structural columns & concourse props
	SpawnConcreteWall(TEXT("Exchange_DispatchPillar_N"), FVector(1550.0f, -950.0f, 260.0f), FVector(220.0f, 220.0f, 520.0f), MatConcreteFacade);
	SpawnConcreteWall(TEXT("Exchange_DispatchPillar_S"), FVector(1550.0f, 950.0f, 260.0f), FVector(220.0f, 220.0f, 520.0f), MatConcreteFacade);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_PillarSupport_N"), SubwaySupport, FVector(1425.0f, -950.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.2f), nullptr, false, false);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_PillarSupport_S"), SubwaySupport, FVector(1425.0f, 950.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.2f), nullptr, false, false);

	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_InfoStand"), InfoStandMesh, FVector(180.0f, -1250.0f, 0.0f), FRotator(0.0f, -35.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_HelpPoint"), HelpPointMesh, FVector(1420.0f, -820.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, false, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_Lightbox_Sign"), LightboxMesh, FVector(1100.0f, -1480.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_FloorGrate_1"), SubwayLattice, FVector(520.0f, -720.0f, 2.0f), FRotator::ZeroRotator, FVector(1.2f), nullptr, false, false);
	GlasslineArtInternal::SpawnMeshActor(World, TEXT("Exchange_FloorGrate_2"), SubwayLattice, FVector(980.0f, 650.0f, 2.0f), FRotator::ZeroRotator, FVector(1.2f), nullptr, false, false);

	// 6. Service Stairs South Corridor (kept clean & functional with real concrete + cyan transit accent)
	SpawnConcreteWall(TEXT("Service_Bulkhead_01"), FVector(-1650.0f, 1850.0f, 120.0f), FVector(340.0f, 320.0f, 240.0f), MatBrushedMetal);
	SpawnConcreteWall(TEXT("Service_Bulkhead_02"), FVector(-850.0f, 1850.0f, 120.0f), FVector(340.0f, 320.0f, 240.0f), MatBrushedMetal);
	SpawnConcreteWall(TEXT("Service_ExchangeThresholdFrame"), FVector(-250.0f, 1350.0f, 190.0f), FVector(160.0f, 650.0f, 380.0f), MatConcreteCast);
	if (SubwayFence)
	{
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Service_RailFence"), SubwayFence, FVector(-250.0f, 750.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
	}

	// 6B. SITE B: ARRAY (Elevated Relay Platform at Z=140cm), SKYBRIDGE & MAINTENANCE TUNNEL
	{
		auto SpawnPBRBlockRot = [&](const FString& Label, const FVector& Loc, const FVector& SizeCm, const FRotator& Rot, UMaterialInterface* Mat)
		{
			GlasslineArtInternal::SpawnMeshActor(World, Label, CubeMesh, Loc, Rot, SizeCm / 100.0f, Mat, true, true);
		};

		// Array Deck + Apron + 2 Walkable 14-deg Steel/Concrete Ramps (West & East)
		SpawnPBRBlockRot(TEXT("Array_ElevatedDeck"), FVector(750.0f, 2450.0f, 70.0f), FVector(1500.0f, 1100.0f, 140.0f), FRotator::ZeroRotator, MatConcreteFacade);
		SpawnPBRBlockRot(TEXT("Array_RelayApron"), FVector(750.0f, 2450.0f, 142.5f), FVector(340.0f, 340.0f, 5.0f), FRotator::ZeroRotator, MatDarkSteel);
		SpawnPBRBlockRot(TEXT("Array_RampWest"), FVector(-280.0f, 2450.0f, 52.0f), FVector(610.0f, 380.0f, 44.0f), FRotator(14.04f, 0.0f, 0.0f), MatBrushedMetal);
		SpawnPBRBlockRot(TEXT("Array_RampEast"), FVector(1780.0f, 2450.0f, 52.0f), FVector(610.0f, 380.0f, 44.0f), FRotator(-14.04f, 0.0f, 0.0f), MatBrushedMetal);

		// Array Server Racks, Utility Cabinets, Cargo & Safety Balustrades
		SpawnPBRBlockRot(TEXT("Array_ServerRack_NW"), FVector(420.0f, 2180.0f, 235.0f), FVector(160.0f, 180.0f, 190.0f), FRotator::ZeroRotator, MatDarkSteel);
		SpawnPBRBlockRot(TEXT("Array_ServerRack_SE"), FVector(1080.0f, 2720.0f, 235.0f), FVector(160.0f, 180.0f, 190.0f), FRotator::ZeroRotator, MatDarkSteel);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_ControlPanel_NW"), SubwayControlPanel, FVector(420.0f, 2295.0f, 140.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, true);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_UtilityBox_NE"), UtilityBoxMesh, FVector(1340.0f, 2060.0f, 140.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.1f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_Barrier_SW"), BarrierMesh, FVector(210.0f, 2820.0f, 140.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, true, true);
		if (SubwayFence)
		{
			GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_Balustrade_S"), SubwayFence, FVector(750.0f, 2970.0f, 140.0f), FRotator::ZeroRotator, FVector(1.5f, 1.0f, 1.0f), nullptr, true, true);
			GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_Balustrade_N"), SubwayFence, FVector(1220.0f, 1920.0f, 140.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, true, true);
		}
		if (AStaticMeshActor* ArraySign = GlasslineArtInternal::SpawnMeshActor(
			World, TEXT("Array_TransitSign_Hero"), TransitSignMesh,
			FVector(750.0f, 2100.0f, 430.0f), FRotator(0.0f, 0.0f, 0.0f), FVector(1.0f), nullptr, false, false))
		{
			GlasslineArtInternal::ApplyMaterialSlotsByName(ArraySign, SignSlotMap);
		}
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_HangingLight_Center"), CagedLightMesh, FVector(750.0f, 2450.0f, 495.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, false);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Array_Airduct_Overhead"), AirductMesh, FVector(750.0f, 2550.0f, 540.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, false);

		// Skybridge Elevated Crossover + Mid Ramp + Cover Breaks + Glass Balustrade
		SpawnPBRBlockRot(TEXT("Skybridge_Deck"), FVector(650.0f, 1515.0f, 70.0f), FVector(380.0f, 800.0f, 140.0f), FRotator::ZeroRotator, MatBrushedMetal);
		SpawnPBRBlockRot(TEXT("Skybridge_MidRamp"), FVector(200.0f, 1280.0f, 52.0f), FVector(590.0f, 340.0f, 44.0f), FRotator(14.04f, 0.0f, 0.0f), MatBrushedMetal);
		SpawnPBRBlockRot(TEXT("Skybridge_Cover_01"), FVector(515.0f, 1460.0f, 225.0f), FVector(90.0f, 90.0f, 170.0f), FRotator::ZeroRotator, MatDarkSteel);
		SpawnPBRBlockRot(TEXT("Skybridge_Cover_02"), FVector(785.0f, 1700.0f, 225.0f), FVector(90.0f, 90.0f, 170.0f), FRotator::ZeroRotator, MatDarkSteel);
		if (SubwayFence)
		{
			GlasslineArtInternal::SpawnMeshActor(World, TEXT("Skybridge_Rail_E"), SubwayFence, FVector(835.0f, 1550.0f, 140.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.3f, 1.0f, 1.0f), nullptr, true, true);
		}
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Skybridge_HangingLight"), CagedLightMesh, FVector(650.0f, 1520.0f, 470.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, false, false);

		// Maintenance Tunnel (Sheltered Lower Rotation)
		SpawnConcreteWall(TEXT("Maintenance_WallDividerW"), FVector(-2050.0f, 2000.0f, 190.0f), FVector(1000.0f, 120.0f, 380.0f), MatConcreteChipped);
		SpawnConcreteWall(TEXT("Maintenance_WallDividerE"), FVector(-600.0f, 2000.0f, 190.0f), FVector(1100.0f, 120.0f, 380.0f), MatConcreteChipped);
		for (int32 Bay = 0; Bay < 4; ++Bay)
		{
			const float TunX = -2250.0f + Bay * 480.0f;
			if (SubwayWallPlane)
			{
				GlasslineArtInternal::SpawnMeshActor(World, FString::Printf(TEXT("Maintenance_WallClad_%02d"), Bay), SubwayWallPlane,
					FVector(TunX, 3450.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), MatConcreteCast, false, false);
			}
			if (SubwaySupport)
			{
				GlasslineArtInternal::SpawnMeshActor(World, FString::Printf(TEXT("Maintenance_Rib_%02d"), Bay), SubwaySupport,
					FVector(TunX, 2090.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, false, false);
			}
			GlasslineArtInternal::SpawnMeshActor(World, FString::Printf(TEXT("Maintenance_Galogen_%02d"), Bay), SubwayLightGalogen,
				FVector(TunX, 2650.0f, 410.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, false, false);
			GlasslineArtInternal::SpawnMeshActor(World, FString::Printf(TEXT("Maintenance_Wire_%02d"), Bay), SubwayWire,
				FVector(TunX, 2400.0f, 445.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, false, false);
		}
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Maintenance_Door_01"), SubwayDoor, FVector(-1720.0f, 2065.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, false, false);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Maintenance_ElecPanel"), SubwayElecPanel, FVector(-950.0f, 2070.0f, 110.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, false, false);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("Maintenance_Barrier_Cover"), BarrierMesh, FVector(-1120.0f, 2720.0f, 0.0f), FRotator(0.0f, 80.0f, 0.0f), FVector(1.0f), nullptr, true, true);

		// Enclosed Industrial Night Transit Roof Trusses (prevents open void sky while preserving moonlight slots)
		for (int32 TrussX = -3000; TrussX <= 3000; TrussX += 1000)
		{
			GlasslineArtInternal::SpawnMeshActor(World, FString::Printf(TEXT("Terminal_RoofTruss_%d"), TrussX), CubeMesh,
				FVector(static_cast<float>(TrussX), 200.0f, 580.0f), FRotator::ZeroRotator, FVector(0.65f, 76.0f, 0.45f), MatDarkSteel, false, false);
		}
		for (int32 BeamY : {-1200, 0, 1200, 2450})
		{
			GlasslineArtInternal::SpawnMeshActor(World, FString::Printf(TEXT("Terminal_SpineBeam_%d"), BeamY), CubeMesh,
				FVector(0.0f, static_cast<float>(BeamY), 555.0f), FRotator::ZeroRotator, FVector(88.0f, 0.55f, 0.40f), MatDarkSteel, false, false);
		}

		// Dressed 5v5 Runner West & Warden East Spawn Concourses (turnstiles tucked cleanly along perimeter sides)
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("RunnerSpawn_Turnstiles"), TurnstileFullMesh, FVector(-3950.0f, -1350.0f, 0.0f), FRotator::ZeroRotator, FVector(1.0f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("RunnerSpawn_TicketKiosk"), TicketVendingMesh, FVector(-3950.0f, -650.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("RunnerSpawn_InfoStand"), InfoStandMesh, FVector(-3100.0f, 650.0f, 0.0f), FRotator(0.0f, 35.0f, 0.0f), FVector(1.0f), nullptr, true, true);

		GlasslineArtInternal::SpawnMeshActor(World, TEXT("WardenSpawn_Turnstiles"), TurnstileFullMesh, FVector(3900.0f, 1350.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f), FVector(1.0f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("WardenSpawn_TicketKiosk"), TicketVendingMesh, FVector(3900.0f, 650.0f, 0.0f), FRotator(0.0f, -90.0f, 0.0f), FVector(1.0f), nullptr, true, true);
		GlasslineArtInternal::SpawnMeshActor(World, TEXT("WardenSpawn_HelpPoint"), HelpPointMesh, FVector(3050.0f, -620.0f, 0.0f), FRotator(0.0f, -45.0f, 0.0f), FVector(1.0f), nullptr, false, true);
	}

	// 7. Wear, Leak & Puddle Decals where wear naturally occurs (edges, stalls, threshold, cargo cages, relay apron)
	UMaterialInterface* DirtDecals[4] = {
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModularSubwayTunnels/Materials/Decals/MI_Dirt_1.MI_Dirt_1")),
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModularSubwayTunnels/Materials/Decals/MI_Dirt_3.MI_Dirt_3")),
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModularSubwayTunnels/Materials/Decals/MI_Dirt_5.MI_Dirt_5")),
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModularSubwayTunnels/Materials/Decals/MI_Dirt_7.MI_Dirt_7"))
	};

	const FVector PuddleLocations[] = {
		FVector(-1480.0f, -1220.0f, 2.0f),
		FVector(-980.0f, -1100.0f, 2.0f),
		FVector(-520.0f, -980.0f, 2.0f),
		FVector(-120.0f, -880.0f, 2.0f),
		FVector(360.0f, -760.0f, 2.0f),
		FVector(620.0f, -260.0f, 2.0f),
		FVector(960.0f, -160.0f, 2.0f)
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(PuddleLocations); ++i)
	{
		GlasslineArtInternal::SpawnWearDecal(
			World,
			FString::Printf(TEXT("Decal_WetPuddle_%02d"), i + 1),
			MatPuddleDecal,
			PuddleLocations[i],
			FRotator(-90.0f, i * 37.0f, 0.0f),
			FVector(35.0f, 210.0f + (i % 3) * 55.0f, 175.0f + (i % 2) * 60.0f));
	}

	for (int32 i = 0; i < 10; ++i)
	{
		UMaterialInterface* DMat = DirtDecals[i % 4];
		const FVector Loc(-1700.0f + i * 280.0f, (i % 2 == 0) ? -1450.0f : -660.0f, (i % 2 == 0) ? 2.0f : 120.0f);
		const FRotator Rot = (i % 2 == 0) ? FRotator(-90.0f, i * 23.0f, 0.0f) : FRotator(0.0f, 90.0f, 0.0f);
		GlasslineArtInternal::SpawnWearDecal(
			World,
			FString::Printf(TEXT("Decal_SurfaceWear_%02d"), i + 1),
			DMat,
			Loc,
			Rot,
			FVector(45.0f, 130.0f, 130.0f));
	}

	// 8. Objective Relay Site (uses bespoke SM_RelayStation_Hero in BeginPlay) & PlayerStart
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AGlasslineRelaySite* RelaySiteA = World->SpawnActor<AGlasslineRelaySite>(
			AGlasslineRelaySite::StaticClass(),
			AGlasslineTerminalBuilder::GetExchangeSiteLocation(),
			FRotator::ZeroRotator,
			Params);
		if (RelaySiteA)
		{
			RelaySiteA->ConfigureSite(EGlasslineSiteId::Exchange, 3.0f, 4.0f);
			RelaySiteA->SetActorLabel(TEXT("SiteA_Exchange_Relay"));
		}

		AGlasslineRelaySite* RelaySiteB = World->SpawnActor<AGlasslineRelaySite>(
			AGlasslineRelaySite::StaticClass(),
			AGlasslineTerminalBuilder::GetArraySiteLocation(),
			FRotator::ZeroRotator,
			Params);
		if (RelaySiteB)
		{
			RelaySiteB->ConfigureSite(EGlasslineSiteId::Array, 3.0f, 4.0f);
			RelaySiteB->SetActorLabel(TEXT("SiteB_Array_Relay"));
		}

		const TArray<FTransform> RunnerSpawns = AGlasslineTerminalBuilder::GetRunnerSpawnTransforms();
		if (RunnerSpawns.Num() > 0)
		{
			if (APlayerStart* Start = World->SpawnActor<APlayerStart>(
				APlayerStart::StaticClass(), RunnerSpawns[0].GetLocation(), RunnerSpawns[0].GetRotation().Rotator(), Params))
			{
				Start->SetActorLabel(TEXT("PlayerStart_Runner_01"));
			}
		}
	}

	// 9. Fixture-Motivated Night Lighting, HDRI SkyLight & Grounded Exposure (before rain/fog)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ADirectionalLight* MoonLight = World->SpawnActor<ADirectionalLight>(
			ADirectionalLight::StaticClass(), FVector(0.0f, 0.0f, 2500.0f), FRotator(-52.0f, 38.0f, 0.0f), Params);
		if (MoonLight && MoonLight->GetComponent())
		{
			if (UDirectionalLightComponent* DirComp = Cast<UDirectionalLightComponent>(MoonLight->GetComponent()))
			{
				DirComp->SetIntensity(0.95f);
				DirComp->SetLightColor(FLinearColor(0.68f, 0.80f, 1.0f));
				DirComp->SetCastShadows(true);
			}
			MoonLight->SetActorLabel(TEXT("Light_MoonKey"));
		}

		ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.0f, 0.0f, 1800.0f), FRotator::ZeroRotator, Params);
		if (Sky && Sky->GetLightComponent())
		{
			Sky->GetLightComponent()->SourceType = SLS_CapturedScene;
			Sky->GetLightComponent()->SetIntensity(0.48f);
			Sky->GetLightComponent()->SetLightColor(FLinearColor(0.66f, 0.78f, 0.96f));
			Sky->GetLightComponent()->RecaptureSky();
			Sky->SetActorLabel(TEXT("SkyLight_NightCaptured"));
		}

		AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
			AExponentialHeightFog::StaticClass(), FVector(0.0f, 0.0f, 90.0f), FRotator::ZeroRotator, Params);
		if (Fog && Fog->GetComponent())
		{
			Fog->GetComponent()->SetFogDensity(0.0018f);
			Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(0.05f, 0.09f, 0.14f));
			Fog->GetComponent()->SetVolumetricFog(true);
			Fog->GetComponent()->SetVolumetricFogScatteringDistribution(0.45f);
			Fog->SetActorLabel(TEXT("Fog_TerminalNightMist"));
		}

		APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(
			APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (PPV)
		{
			PPV->bUnbound = true;
			PPV->Settings.bOverride_AutoExposureMethod = true;
			PPV->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
			PPV->Settings.bOverride_AutoExposureMinBrightness = true;
			PPV->Settings.AutoExposureMinBrightness = 0.25f;
			PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
			PPV->Settings.AutoExposureMaxBrightness = 1.6f;
			PPV->Settings.bOverride_AutoExposureBias = true;
			PPV->Settings.AutoExposureBias = 0.15f;
			PPV->Settings.bOverride_BloomIntensity = true;
			PPV->Settings.BloomIntensity = 0.35f;
			PPV->Settings.bOverride_BloomThreshold = true;
			PPV->Settings.BloomThreshold = 1.2f;
			PPV->Settings.bOverride_VignetteIntensity = true;
			PPV->Settings.VignetteIntensity = 0.25f;
			PPV->SetActorLabel(TEXT("PPV_TerminalPhotorealExposure"));
		}

		// Warm 2800K Amber light from Market Stall awning LED troughs
		GlasslineArtInternal::SpawnFixtureRectLight(
			World, TEXT("Light_Fixture_MarketStall_01"),
			FVector(-1650.0f, -1660.0f, 215.0f), FRotator(-65.0f, 90.0f, 0.0f),
			FLinearColor(1.0f, 0.56f, 0.20f), 9500.0f, 1300.0f, 240.0f, 35.0f, true);
		GlasslineArtInternal::SpawnFixtureRectLight(
			World, TEXT("Light_Fixture_MarketStall_02"),
			FVector(-850.0f, -1660.0f, 215.0f), FRotator(-65.0f, 90.0f, 0.0f),
			FLinearColor(1.0f, 0.56f, 0.20f), 9500.0f, 1300.0f, 240.0f, 35.0f, true);
		GlasslineArtInternal::SpawnFixtureRectLight(
			World, TEXT("Light_Fixture_MarketStall_West"),
			FVector(-2060.0f, -1350.0f, 215.0f), FRotator(-65.0f, 0.0f, 0.0f),
			FLinearColor(1.0f, 0.56f, 0.20f), 8000.0f, 1100.0f, 220.0f, 35.0f, false);

		// Cool 6500K Cyan light from suspended Transit Sign gantry at Threshold
		GlasslineArtInternal::SpawnFixtureRectLight(
			World, TEXT("Light_Fixture_TransitSign_Cyan"),
			FVector(-250.0f, -960.0f, 305.0f), FRotator(-90.0f, 0.0f, 0.0f),
			FLinearColor(0.18f, 0.84f, 1.0f), 8500.0f, 1250.0f, 360.0f, 45.0f, true);
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_Fixture_ServiceCyan"),
			FVector(-1100.0f, 1150.0f, 380.0f), FRotator(-85.0f, 0.0f, 0.0f),
			FLinearColor(0.18f, 0.84f, 1.0f), 7500.0f, 1350.0f, 32.0f, 65.0f, false);

		// Industrial hanging cage overhead spotlights along Exchange corridor (shadow-casting hero pair + non-shadowing fills)
		for (int32 i = 0; i < UE_ARRAY_COUNT(FixtureLocs); ++i)
		{
			const bool bHeroShadow = (i == 2 || i == 3);
			GlasslineArtInternal::SpawnFixtureSpotLight(
				World,
				FString::Printf(TEXT("Light_Fixture_Cage_%02d"), i + 1),
				FixtureLocs[i] + FVector(0.0f, 0.0f, -72.0f),
				FRotator(-90.0f, 0.0f, 0.0f),
				FLinearColor(0.88f, 0.94f, 1.0f),
				bHeroShadow ? 14000.0f : 9000.0f,
				1500.0f,
				28.0f,
				64.0f,
				bHeroShadow);
		}

		// Spawn readability bounce lights (cool cyan west / warm tungsten east)
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_SpawnKey_Runner"),
			FVector(-3400.0f, 0.0f, 410.0f), FRotator(-85.0f, 0.0f, 0.0f),
			FLinearColor(0.45f, 0.85f, 1.0f), 8500.0f, 1600.0f, 38.0f, 72.0f, false);
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_SpawnKey_Warden"),
			FVector(3300.0f, 0.0f, 410.0f), FRotator(-85.0f, 0.0f, 0.0f),
			FLinearColor(0.95f, 0.85f, 0.72f), 8500.0f, 1600.0f, 38.0f, 72.0f, false);

		// Site B: Array & Skybridge & Maintenance Tunnel lights
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_Fixture_ArrayHero"),
			FVector(750.0f, 2450.0f, 455.0f), FRotator(-90.0f, 0.0f, 0.0f),
			FLinearColor(0.84f, 0.93f, 1.0f), 14500.0f, 1650.0f, 34.0f, 72.0f, true);
		GlasslineArtInternal::SpawnFixtureRectLight(
			World, TEXT("Light_Fixture_ArraySign_Cyan"),
			FVector(750.0f, 2100.0f, 420.0f), FRotator(-75.0f, 90.0f, 0.0f),
			FLinearColor(0.18f, 0.84f, 1.0f), 7500.0f, 1250.0f, 320.0f, 45.0f, false);
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_Fixture_Skybridge"),
			FVector(650.0f, 1520.0f, 440.0f), FRotator(-90.0f, 0.0f, 0.0f),
			FLinearColor(0.95f, 0.72f, 0.34f), 8500.0f, 1300.0f, 32.0f, 68.0f, false);
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_Fixture_MaintenanceW"),
			FVector(-1850.0f, 2650.0f, 390.0f), FRotator(-88.0f, 0.0f, 0.0f),
			FLinearColor(0.95f, 0.68f, 0.30f), 7200.0f, 1200.0f, 35.0f, 72.0f, false);
		GlasslineArtInternal::SpawnFixtureSpotLight(
			World, TEXT("Light_Fixture_MaintenanceE"),
			FVector(-850.0f, 2550.0f, 390.0f), FRotator(-88.0f, 0.0f, 0.0f),
			FLinearColor(0.24f, 0.84f, 1.0f), 7200.0f, 1200.0f, 35.0f, 72.0f, false);
	}

	// 10. NavMesh Bounds Volume & synchronous rebuild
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
			ANavMeshBoundsVolume::StaticClass(), FVector(0.0f, 200.0f, 320.0f), FRotator::ZeroRotator, NavParams);
		if (NavVolume)
		{
			UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
			CubeBuilder->X = 9600.0f;
			CubeBuilder->Y = 8200.0f;
			CubeBuilder->Z = 1800.0f;
			UActorFactory::CreateBrushForVolumeActor(NavVolume, CubeBuilder);
			NavVolume->ReregisterAllComponents();
			NavVolume->SetActorLabel(TEXT("NavMeshBounds_Terminal"));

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

	return true;
}

bool UGlasslineBenchmarkArtBuilder::ExportWeaponReferenceFBXs()
{
	const FString OutDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()) / TEXT("ArtSource/Exports/WeaponRef");
	IFileManager::Get().MakeDirectory(*OutDir, true);

	auto ExportSkeletalMeshFBX = [&](const TCHAR* AssetPath, const TCHAR* OutFileName) -> bool
	{
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, AssetPath);
		if (!Mesh)
		{
			UE_LOG(LogGlasslineArtBuilder, Error, TEXT("Missing SkeletalMesh for export: %s"), AssetPath);
			return false;
		}

		UFbxExportOption* Options = NewObject<UFbxExportOption>();
		Options->bASCII = false;
		Options->bForceFrontXAxis = false;
		Options->LevelOfDetail = false;
		Options->Collision = false;
		Options->bExportMorphTargets = false;
		Options->VertexColor = false;
		Options->BakeMaterialInputs = EFbxMaterialBakeMode::Disabled;

		UAssetExportTask* Task = NewObject<UAssetExportTask>();
		Task->Object = Mesh;
		Task->Filename = OutDir / OutFileName;
		Task->bSelected = false;
		Task->bReplaceIdentical = true;
		Task->bPrompt = false;
		Task->bAutomated = true;
		Task->bUseFileArchive = false;
		Task->bWriteEmptyFiles = false;
		Task->Options = Options;

		const bool bOk = UExporter::RunAssetExportTask(Task);
		UE_LOG(LogGlasslineArtBuilder, Display, TEXT("Exported %s -> %s (ok=%s)"), AssetPath, *Task->Filename, bOk ? TEXT("true") : TEXT("false"));
		return bOk;
	};

	const bool bWraithOk = ExportSkeletalMeshFBX(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Meshes/Wraith.Wraith"),
		TEXT("Wraith_Source.fbx"));
	const bool bRefOk = ExportSkeletalMeshFBX(
		TEXT("/Game/FirstPersonRifleAnimations/Meshes/Weapon/SKM_Weapon_Full.SKM_Weapon_Full"),
		TEXT("SKM_Weapon_Full_Ref.fbx"));

	return bWraithOk && bRefOk;
}

bool UGlasslineBenchmarkArtBuilder::ImportCyberRifleSkeletalMesh()
{
	const FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	USkeleton* WeaponSkel = LoadObject<USkeleton>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Meshes/Weapon/SK_Weapon_Full.SK_Weapon_Full"));
	if (!WeaponSkel)
	{
		UE_LOG(LogGlasslineArtBuilder, Error, TEXT("Missing weapon skeleton SK_Weapon_Full"));
		return false;
	}

	UMaterialInterface* MatWraithGun = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Materials/M_Wraith_Gun.M_Wraith_Gun"));
	UMaterialInterface* MatWraithGunLunarOps = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Skins/LunarOps/Materials/M_Wraith_Gun_LunarOps.M_Wraith_Gun_LunarOps"));
	UMaterialInterface* MatBrushedMetal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Brushed_Metal.MI_Brushed_Metal"));
	UMaterialInterface* MatDarkSteel = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Dark_Steel.MI_Dark_Steel"));
	UMaterialInterface* MatEmitCyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Emissive_Cyan.MI_Emissive_Cyan"));
	UMaterialInterface* MatEmitAmber = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Emissive_Amber.MI_Emissive_Amber"));
	UMaterialInterface* MatGlass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/M_Glassline_ArchitecturalGlass.M_Glassline_ArchitecturalGlass"));

	const TArray<FString> WeaponNames = {
		TEXT("SKM_VX79_CyberRifle"),
		TEXT("SKM_KP9_CyberSMG"),
		TEXT("SKM_S4_CyberSidearm")
	};

	bool bAllSucceeded = true;
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();

	for (const FString& WepName : WeaponNames)
	{
		const FString FbxFile = ProjectDir / FString::Printf(TEXT("ArtSource/Exports/Bespoke/%s.fbx"), *WepName);
		if (!FPaths::FileExists(FbxFile))
		{
			UE_LOG(LogGlasslineArtBuilder, Error, TEXT("Missing bespoke weapon FBX: %s"), *FbxFile);
			bAllSucceeded = false;
			continue;
		}

		UFbxFactory* FbxFactory = NewObject<UFbxFactory>();
		FbxFactory->AddToRoot();
		FbxFactory->SetDetectImportTypeOnImport(false);
		if (FbxFactory->ImportUI)
		{
			FbxFactory->ImportUI->bAutomatedImportShouldDetectType = false;
			FbxFactory->ImportUI->bImportAsSkeletal = true;
			FbxFactory->ImportUI->bImportMesh = true;
			FbxFactory->ImportUI->bImportAnimations = false;
			FbxFactory->ImportUI->bImportMaterials = false;
			FbxFactory->ImportUI->bImportTextures = false;
			FbxFactory->ImportUI->bCreatePhysicsAsset = false;
			FbxFactory->ImportUI->bOverrideFullName = true;
			FbxFactory->ImportUI->MeshTypeToImport = FBXIT_SkeletalMesh;
			FbxFactory->ImportUI->Skeleton = WeaponSkel;
		}

		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->DestinationPath = TEXT("/Game/Glassline/Weapons");
		ImportData->Filenames.Add(FbxFile);
		ImportData->Factory = FbxFactory;

		const TArray<UObject*> Imported = AssetTools.ImportAssetsAutomated(ImportData);
		FbxFactory->RemoveFromRoot();

		USkeletalMesh* ImportedWeapon = nullptr;
		for (UObject* Obj : Imported)
		{
			if (USkeletalMesh* SkelMesh = Cast<USkeletalMesh>(Obj))
			{
				ImportedWeapon = SkelMesh;
				break;
			}
		}

		if (!ImportedWeapon)
		{
			ImportedWeapon = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Glassline/Weapons/%s.%s"), *WepName, *WepName));
		}
		if (!ImportedWeapon)
		{
			UE_LOG(LogGlasslineArtBuilder, Error, TEXT("Failed to import %s from %s"), *WepName, *FbxFile);
			bAllSucceeded = false;
			continue;
		}

		TArray<FSkeletalMaterial>& Mats = ImportedWeapon->GetMaterials();
		for (FSkeletalMaterial& MatSlot : Mats)
		{
			const FString SlotStr = MatSlot.MaterialSlotName.ToString();
			if (SlotStr.Contains(TEXT("LunarOps")))
			{
				if (MatWraithGunLunarOps) { MatSlot.MaterialInterface = MatWraithGunLunarOps; }
			}
			else if (SlotStr.Contains(TEXT("Wraith")))
			{
				if (MatWraithGun) { MatSlot.MaterialInterface = MatWraithGun; }
			}
			else if (SlotStr.Contains(TEXT("Amber")))
			{
				if (MatEmitAmber) { MatSlot.MaterialInterface = MatEmitAmber; }
			}
			else if (SlotStr.Contains(TEXT("Emissive")) || SlotStr.Contains(TEXT("Cyan")))
			{
				if (MatEmitCyan) { MatSlot.MaterialInterface = MatEmitCyan; }
			}
			else if (SlotStr.Contains(TEXT("Glass")))
			{
				if (MatGlass) { MatSlot.MaterialInterface = MatGlass; }
			}
			else if (SlotStr.Contains(TEXT("Brushed")))
			{
				if (MatBrushedMetal) { MatSlot.MaterialInterface = MatBrushedMetal; }
			}
			else
			{
				if (MatDarkSteel) { MatSlot.MaterialInterface = MatDarkSteel; }
			}
			UE_LOG(LogGlasslineArtBuilder, Display, TEXT("%s slot '%s' -> %s"),
				*WepName, *SlotStr, MatSlot.MaterialInterface ? *MatSlot.MaterialInterface->GetPathName() : TEXT("null"));
		}

		ImportedWeapon->SetSkeleton(WeaponSkel);
		ImportedWeapon->PostEditChange();
		GlasslineArtInternal::SavePackageObject(ImportedWeapon);
	}

	return bAllSucceeded;
}

#endif // WITH_EDITOR
