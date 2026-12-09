#include "Combat/GlasslineViewModel.h"
#include "Combat/GlasslineWeaponShapes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	using namespace GlasslineWeaponShapes;

	struct FSection
	{
		TArray<FVector> Points;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Indices;

		void Triangle(const FVector& A, const FVector& B, const FVector& C)
		{
			const int32 Start = Points.Num();
			Points.Append({A,B,C});
			const FVector Normal = FVector::CrossProduct(B-A,C-A).GetSafeNormal();
			Normals.Append({Normal,Normal,Normal});
			UVs.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1)});
			// UE front faces are clockwise.
			Indices.Append({Start,Start+2,Start+1});
		}
	};

	struct FMeshWriter
	{
		FSection Sections[4];

		void Loft(float A, float B, float Y, float Z1, float Z2, float W1, float W2,
			float H1, float H2, int Count, bool bBevel, Finish Material)
		{
			static constexpr float Bevel[8][2] = {
				{1,.65f},{.70f,1},{-.70f,1},{-1,.65f},{-1,-.65f},{-.70f,-1},{.70f,-1},{1,-.65f}
			};
			FSection& Section = Sections[static_cast<int32>(Material)];
			FVector Near[24], Far[24];
			for (int I=0; I<Count; ++I)
			{
				const float Angle = 2.0f*PI*I/Count;
				const float U = bBevel ? Bevel[I][0] : FMath::Cos(Angle);
				const float V = bBevel ? Bevel[I][1] : FMath::Sin(Angle);
				Near[I] = FVector(A,Y+U*W1*.5f,Z1+V*H1*.5f);
				Far[I] = FVector(B,Y+U*W2*.5f,Z2+V*H2*.5f);
			}
			for (int I=0; I<Count; ++I)
			{
				const int J = (I+1)%Count;
				Section.Triangle(Near[I],Near[J],Far[J]);
				Section.Triangle(Near[I],Far[J],Far[I]);
				Section.Triangle(FVector(A,Y,Z1),Near[J],Near[I]);
				Section.Triangle(FVector(B,Y,Z2),Far[I],Far[J]);
			}
		}
	};
}

bool GlasslineViewModel::Build(UProceduralMeshComponent& Mesh, EGlasslineWeaponId Id)
{
	const auto* Profile = GlasslineWeaponShapes::Find(Id);
	if (!Profile) { return false; }
	FMeshWriter Writer;
	GlasslineWeaponShapes::Sculpt(*Profile, Writer);
	Mesh.ClearAllMeshSections();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const FLinearColor Coating = Profile->Kind == GlasslineWeaponShapes::Family::Sniper
		? FLinearColor(.22f,.29f,.15f) : FLinearColor(.17f,.21f,.24f);
	const FLinearColor Colors[] = {Coating,FLinearColor(.29f,.32f,.34f),FLinearColor(.058f,.065f,.073f),FLinearColor(.055f,.30f,.38f)};
	for (int32 I=0; I<4; ++I)
	{
		const FSection& S = Writer.Sections[I];
		if (S.Points.IsEmpty()) { continue; }
		Mesh.CreateMeshSection(I,S.Points,S.Indices,S.Normals,S.UVs,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
		if (Base)
		{
			UMaterialInstanceDynamic* Mat = Mesh.CreateDynamicMaterialInstance(I,Base);
			if (Mat) { Mat->SetVectorParameterValue(TEXT("Color"),Colors[I]); }
		}
	}
	return true;
}
