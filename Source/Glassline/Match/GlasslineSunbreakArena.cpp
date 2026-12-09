#include "Match/GlasslineSunbreakArena.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyAtmosphere.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/BulkData.h"

DEFINE_LOG_CATEGORY_STATIC(LogGlasslineSunbreak, Log, All);

namespace
{
	// The checked-in DDS maps contain all mip levels. Preserve those levels instead
	// of decoding to one large mip, which would shimmer across paving and walls.
	UTexture2D* LoadSurface(const FString& Filename, bool bNormal, bool bColor)
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}

		TArray<uint8> Bytes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Glassline/DesertSurfaces") / Filename;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 128)
		{
			UE_LOG(LogGlasslineSunbreak, Warning, TEXT("Missing Sunbreak surface: %s"), *Filename);
			return nullptr;
		}
		const auto ReadU32 = [&Bytes](int32 Offset)
		{
			return static_cast<uint32>(Bytes[Offset]) | (static_cast<uint32>(Bytes[Offset + 1]) << 8)
				| (static_cast<uint32>(Bytes[Offset + 2]) << 16) | (static_cast<uint32>(Bytes[Offset + 3]) << 24);
		};
		const uint32 Width = ReadU32(16);
		const uint32 Height = ReadU32(12);
		const uint32 LevelCount = ReadU32(28);
		const uint32 FourCC = bNormal ? 0x32495441 : 0x31545844; // ATI2 (BC5) or DXT1 (BC1)
		if (ReadU32(0) != 0x20534444 || ReadU32(4) != 124 || ReadU32(84) != FourCC
			|| Width != Height || (Width != 512 && Width != 1024)
			|| LevelCount != static_cast<uint32>(FMath::FloorLog2(Width) + 1))
		{
			UE_LOG(LogGlasslineSunbreak, Warning, TEXT("Invalid DDS header: %s"), *Filename);
			return nullptr;
		}

		struct FMipSpan
		{
			int32 Size;
			int32 Offset;
			int32 Bytes;
		};
		TArray<FMipSpan, TInlineAllocator<11>> Mips;
		int32 Offset = 128;
		for (uint32 Level = 0; Level < LevelCount; ++Level)
		{
			const int32 Size = static_cast<int32>(Width >> Level);
			const int32 Blocks = (Size + 3) / 4;
			const int32 Length = Blocks * Blocks * (bNormal ? 16 : 8);
			if (Length > Bytes.Num() - Offset)
			{
				UE_LOG(LogGlasslineSunbreak, Warning, TEXT("Truncated DDS mip data: %s"), *Filename);
				return nullptr;
			}
			Mips.Add({ Size, Offset, Length });
			Offset += Length;
		}
		if (Offset != Bytes.Num())
		{
			return nullptr;
		}

		UTexture2D* Texture = UTexture2D::CreateTransient(static_cast<int32>(Width), static_cast<int32>(Height),
			bNormal ? PF_BC5 : PF_DXT1);
		if (!Texture || !Texture->GetPlatformData())
		{
			return nullptr;
		}
		Texture->SRGB = bColor;
		Texture->NeverStream = true;
		Texture->AddressX = TA_Wrap;
		Texture->AddressY = TA_Wrap;

		FTexturePlatformData* PlatformData = Texture->GetPlatformData();
		PlatformData->Mips.Empty();
		for (const FMipSpan& Span : Mips)
		{
			FTexture2DMipMap* Mip = new FTexture2DMipMap();
			Mip->SizeX = Span.Size;
			Mip->SizeY = Span.Size;
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Mip->BulkData.Realloc(Span.Bytes), Bytes.GetData() + Span.Offset, Span.Bytes);
			Mip->BulkData.Unlock();
			PlatformData->Mips.Add(Mip);
		}
		Texture->UpdateResource();
		return Texture;
	}

	struct FSurfaceMaps
	{
		UTexture2D* Color = nullptr;
		UTexture2D* Normal = nullptr;
		UTexture2D* Surface = nullptr;

		explicit FSurfaceMaps(const TCHAR* Name)
		{
			const FString Prefix(Name);
			Color = LoadSurface(Prefix + TEXT("_albedo.dds"), false, true);
			Normal = LoadSurface(Prefix + TEXT("_normal.dds"), true, false);
			Surface = LoadSurface(Prefix + TEXT("_surface.dds"), false, false);
		}

		bool IsComplete() const { return Color && Normal && Surface; }
	};

	struct FArenaPieces;

	struct FSurfaceGroup
	{
		FArenaPieces* Scene = nullptr;
		UMaterialInterface* Material = nullptr;
		bool bSolid = false;
		bool bRound = false;
	};

	struct FArenaPieces
	{
		AActor* Owner = nullptr;
		USceneComponent* Root = nullptr;
		UStaticMesh* Cube = nullptr;
		UStaticMesh* Cylinder = nullptr;
		UMaterialInterface* PBR = nullptr;
		UMaterialInterface* Basic = nullptr;
		TArray<UStaticMeshComponent*> Meshes;

		bool Init(UWorld* World)
		{
			Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			PBR = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/M_Glassline_PBR_Surface.M_Glassline_PBR_Surface"));
			Basic = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			if (!Cube)
			{
				return false;
			}
			Owner = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
			if (!Owner)
			{
				return false;
			}
			Owner->Tags.Add(FName(TEXT("GlasslineArenaGeometry")));
			Root = NewObject<USceneComponent>(Owner);
			Owner->AddInstanceComponent(Root);
			Owner->SetRootComponent(Root);
			Root->RegisterComponent();
			return true;
		}

		UMaterialInterface* Material(const FSurfaceMaps& Maps, const FLinearColor& Tint, float UVScale, float Roughness = 1.0f)
		{
			const bool bPBR = PBR && Maps.IsComplete();
			UMaterialInterface* Parent = bPBR ? PBR : Basic;
			if (!Parent)
			{
				return nullptr;
			}
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Parent, Owner);
			if (!MID)
			{
				return Parent;
			}
			if (bPBR)
			{
				MID->SetTextureParameterValue(TEXT("DiffuseTex"), Maps.Color);
				MID->SetTextureParameterValue(TEXT("NormalTex"), Maps.Normal);
				MID->SetTextureParameterValue(TEXT("ARMTex"), Maps.Surface);
				MID->SetVectorParameterValue(TEXT("Tint"), Tint);
				MID->SetScalarParameterValue(TEXT("UVTile"), UVScale);
				MID->SetScalarParameterValue(TEXT("MetallicMult"), 0.0f);
				MID->SetScalarParameterValue(TEXT("RoughnessMult"), Roughness);
			}
			else
			{
				MID->SetVectorParameterValue(TEXT("Color"), Tint);
			}
			return MID;
		}

		FSurfaceGroup Batch(UMaterialInterface* Material, bool bSolid, bool bRound = false)
		{
			return { this, Material, bSolid, bRound };
		}

		void Add(const FSurfaceGroup& Group, const FTransform& Transform)
		{
			UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner);
			Owner->AddInstanceComponent(Component);
			Component->SetupAttachment(Root);
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetStaticMesh(Group.bRound && Cylinder ? Cylinder : Cube);
			Component->SetRelativeTransform(Transform);
			if (Group.Material)
			{
				Component->SetMaterial(0, Group.Material);
			}
			Component->SetCollisionProfileName(FName(Group.bSolid ? TEXT("BlockAllDynamic") : TEXT("NoCollision")));
			Component->SetCanEverAffectNavigation(Group.bSolid);
			Meshes.Add(Component);
		}

		void Finish()
		{
			for (UStaticMeshComponent* Component : Meshes)
			{
				Component->RegisterComponent();
			}
		}
	};

	void Place(const FSurfaceGroup& Group, const FVector& Center, const FVector& Size,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		Group.Scene->Add(Group, FTransform(Rotation, Center, Size / 100.0));
	}

	void AddDaylight(UWorld* World)
	{
		World->SpawnActor<ASkyAtmosphere>();
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
			ADirectionalLight::StaticClass(), FVector(0, 0, 2100), FRotator(-42, -37, 0)))
		{
			if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				Light->SetMobility(EComponentMobility::Movable);
				Light->bAtmosphereSunLight = true;
				Light->SetIntensity(28000.0f);
				Light->SetLightColor(FLinearColor(1.0f, 0.90f, 0.76f));
			}
		}
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>())
		{
			if (USkyLightComponent* Light = Sky->GetLightComponent())
			{
				Light->SetMobility(EComponentMobility::Movable);
				Light->SetIntensity(0.85f);
				Light->RecaptureSky();
			}
		}
	}
}

bool GlasslineSunbreak::Build(UWorld* World)
{
	FArenaPieces Scene;
	if (!World || !Scene.Init(World))
	{
		return false;
	}

	const FSurfaceMaps Stone(TEXT("sandstone_blocks_04"));
	const FSurfaceMaps Plaster(TEXT("clay_plaster"));
	const FSurfaceMaps Ground(TEXT("dry_ground_rocks"));
	const bool bFullSurfaces = Stone.IsComplete() && Plaster.IsComplete() && Ground.IsComplete() && Scene.PBR;
	UE_LOG(LogGlasslineSunbreak, Display, TEXT("Sunbreak scanned surfaces active: %s"),
		bFullSurfaces ? TEXT("yes") : TEXT("fallback materials in use"));

	const auto SandFloor = Scene.Batch(Scene.Material(Ground, FLinearColor(1.0f, 0.96f, 0.88f), 4.5f), true);
	const auto StoneWall = Scene.Batch(Scene.Material(Stone, FLinearColor(0.94f, 0.84f, 0.69f), 2.5f), true);
	const auto ClayWall = Scene.Batch(Scene.Material(Plaster, FLinearColor(1.0f, 0.86f, 0.72f), 1.6f), true);
	const auto PaleTrim = Scene.Batch(Scene.Material(Stone, FLinearColor(1.0f, 0.96f, 0.86f), 1.4f), false);
	const auto Blue = Scene.Batch(Scene.Material(Plaster, FLinearColor(0.35f, 0.63f, 0.67f), 0.9f), false);
	const auto Dark = Scene.Batch(Scene.Material(Plaster, FLinearColor(0.27f, 0.28f, 0.26f), 1.3f), false);
	const auto CourtCover = Scene.Batch(Scene.Material(Stone, FLinearColor(0.90f, 0.81f, 0.70f), 1.0f), true);
	const auto Tank = Scene.Batch(Scene.Material(Plaster, FLinearColor(0.90f, 0.76f, 0.56f), 2.0f), false, true);

	for (int32 Column = 0; Column < 8; ++Column)
	{
		for (int32 Row = 0; Row < 6; ++Row)
		{
			Place(SandFloor, FVector(-3570 + Column * 1020, -2650 + Row * 1060, -20), FVector(1020, 1060, 40));
		}
	}
	for (float Side : { -1.0f, 1.0f })
	{
		for (int32 Span = -2; Span <= 2; ++Span)
		{
			Place(StoneWall, FVector(Side * 3980, Span * 1260, 235), FVector(120, 1260, 470));
		}
		for (int32 Span = -3; Span <= 3; ++Span)
		{
			Place(StoneWall, FVector(Span * 1140, Side * 3070, 255), FVector(1140, 110, 510));
		}
	}

	// Independent buildings leave several continuous routes around the market and utility courts.
	struct FBuilding
	{
		FVector Center;
		FVector Size;
		bool bClay;
	};
	const FBuilding Buildings[] = {
		{ FVector(-2310, -980, 290), FVector(1570, 690, 580), true },
		{ FVector(-970, 180, 330), FVector(850, 1250, 660), true },
		{ FVector(710, -760, 248), FVector(1430, 850, 496), false },
		{ FVector(1600, -2130, 190), FVector(1020, 550, 380), true },
		{ FVector(-750, 2130, 285), FVector(760, 630, 570), false },
		{ FVector(915, 1500, 305), FVector(800, 960, 610), true },
		{ FVector(2860, -370, 205), FVector(870, 770, 410), false },
		{ FVector(-3140, 165, 222), FVector(530, 930, 444), false },
		{ FVector(2500, 2500, 240), FVector(790, 470, 480), true }
	};
	for (const FBuilding& Building : Buildings)
	{
		Place(Building.bClay ? ClayWall : StoneWall, Building.Center, Building.Size);
		const double Height = Building.Size.Z;
		const double FaceY = Building.Center.Y - Building.Size.Y / 2.0;
		Place(PaleTrim, FVector(Building.Center.X, FaceY - 3, 54),
			FVector(Building.Size.X + 28, 28, 105));
		Place(PaleTrim, FVector(Building.Center.X, Building.Center.Y, Height - 40),
			FVector(Building.Size.X + 30, Building.Size.Y + 30, 30));
		const int32 Bays = FMath::Max(2, FMath::FloorToInt(Building.Size.X / 210.0));
		for (int32 Bay = 0; Bay < Bays; ++Bay)
		{
			const double X = Building.Center.X + (static_cast<double>(Bay + 1) / (Bays + 1) - 0.5) * Building.Size.X;
			const double Z = Height - 157.0;
			Place(Dark, FVector(X, FaceY - 4, Z), FVector(83, 14, 113));
			Place(Blue, FVector(X, FaceY - 12, Z - 2), FVector(68, 12, 96));
			Place(PaleTrim, FVector(X, FaceY - 16, Z - 61), FVector(108, 35, 13));
		}
	}

	// Relay A: a raised cistern beside the shade market.
	Place(CourtCover, FVector(-2750, 1830, 125), FVector(440, 440, 250));
	Place(Tank, FVector(-2750, 1830, 405), FVector(320, 320, 305));
	Place(Tank, FVector(-2750, 1830, 562), FVector(340, 340, 16));
	Place(CourtCover, FVector(-1500, 1280, 54), FVector(250, 180, 108));
	for (int32 Rib = 0; Rib < 7; ++Rib)
	{
		const double X = -2340 + Rib * 102.0;
		Place((Rib % 2 == 0) ? Blue : PaleTrim, FVector(X, 1240, 276), FVector(100, 380, 12),
			FRotator(-10, 0, 0));
	}
	for (double X : { -2394.0, -1668.0 })
	{
		Place(Dark, FVector(X, 1065, 130), FVector(22, 22, 260));
	}

	// Relay B: angled solar shades and asymmetric service cover.
	for (int32 Panel = 0; Panel < 3; ++Panel)
	{
		const double X = 1770 + 225.0 * Panel;
		Place(Dark, FVector(X, 1120, 278), FVector(215, 390, 19), FRotator(14, 0, 0));
		Place(Blue, FVector(X, 1120, 289), FVector(195, 363, 9), FRotator(14, 0, 0));
		Place(Dark, FVector(X, 1250, 130), FVector(21, 21, 260));
	}
	Place(CourtCover, FVector(2480, 1645, 56), FVector(210, 260, 112));
	Place(CourtCover, FVector(2230, -870, 62), FVector(290, 170, 124));
	Place(CourtCover, FVector(-340, 1120, 58), FVector(400, 160, 116));
	Place(PaleTrim, FVector(-1900, 1680, 3), FVector(300, 300, 6));
	Place(PaleTrim, FVector(2000, 760, 3), FVector(300, 300, 6));

	Scene.Finish();
	AddDaylight(World);
	return true;
}
