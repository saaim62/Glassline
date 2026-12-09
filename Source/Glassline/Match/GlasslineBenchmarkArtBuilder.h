#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GlasslineBenchmarkArtBuilder.generated.h"

class UWorld;

/**
 * Imports $0 Poly Haven / Blender / Procedural Audio assets, builds wet-puddle PBR materials,
 * and constructs the photorealistic Exchange visual benchmark inside L_Glassline_Terminal.umap.
 */
UCLASS()
class GLASSLINE_API UGlasslineBenchmarkArtBuilder : public UObject
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	/** Imports Poly Haven 4K textures, night HDRI, 7 props, 4 bespoke Blender meshes, and 7 WAV audio cues. */
	static bool ImportAllBenchmarkAssets();

	/** Creates Glassline PBR master materials (wet asphalt puddles, concrete, steel, glass, emissives) and instances. */
	static bool BuildPBRMaterialsAndInstances();

	/** Builds the photorealistic Exchange benchmark (Street Market -> Threshold -> Exchange -> Relay Platform) and bakes NavMesh. */
	static bool BuildExchangeVisualBenchmarkWorld(UWorld* World);

	/** Exports Wraith 3P mesh and SKM_Weapon_Full ref FBX so Blender can extract and rig the cyberpunk rifle cleanly. */
	static bool ExportWeaponReferenceFBXs();

	/** Imports the bespoke cyberpunk rifle skeletal mesh bound to SK_Weapon_Full and assigns its 4K/emissive/glass materials. */
	static bool ImportCyberRifleSkeletalMesh();

	/** Logs exact component attachment / socket hierarchy of BP_DemoCharacter for verification. */
	static void LogDemoCharacterHierarchy();
#endif
};
