#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GlasslineGraphicsPresets.generated.h"

/**
 * Rendering quality presets for Glassline on Apple Silicon (M4 Pro).
 */
UENUM(BlueprintType)
enum class EGlasslineGraphicsPreset : uint8
{
	Performance = 0 UMETA(DisplayName = "Performance (120 FPS Target)"),
	Visual = 1 UMETA(DisplayName = "Visual (Software Lumen)"),
	VisualHardwareLumen = 2 UMETA(DisplayName = "Visual (Hardware Lumen Test)"),
	CompetitiveLow = 3 UMETA(DisplayName = "Competitive Low (Max FPS)"),
	VisualUltra = 4 UMETA(DisplayName = "Ultra (Native Resolution Lumen)")
};

/**
 * Runtime-verified rendering path diagnostics queried directly from engine CVars and RHI state.
 */
USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslineRenderingDiagnostics
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	FString PresetName = TEXT("Performance");

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	float ScreenPercentage = 70.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	int32 DynamicGlobalIlluminationMethod = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	int32 ReflectionMethod = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	int32 LumenHardwareRayTracingCVar = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	int32 RayTracingCVar = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	bool bRHISupportsRayTracing = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	bool bIsRayTracingEnabledRuntime = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	bool bVirtualShadowMaps = false;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	bool bNaniteEnabled = true;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	FString RHIAdapterName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	FString RHIName;

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	FIntPoint OutputResolution = FIntPoint(1920, 1080);

	UPROPERTY(BlueprintReadOnly, Category = "Glassline|Rendering")
	float MaxFPS = 120.0f;

	FString ToDiagnosticSummary() const;
};

UCLASS()
class GLASSLINE_API UGlasslineGraphicsPresetLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Glassline|Rendering")
	static void ApplyPreset(EGlasslineGraphicsPreset Preset, bool bUncapFPSForBenchmark = false);

	UFUNCTION(BlueprintCallable, Category = "Glassline|Rendering")
	static void ApplyFrameRateCap(float MaxFPS);

	UFUNCTION(BlueprintCallable, Category = "Glassline|Rendering")
	static FGlasslineRenderingDiagnostics CollectRenderingDiagnostics();

	UFUNCTION(BlueprintPure, Category = "Glassline|Rendering")
	static EGlasslineGraphicsPreset GetActivePreset() { return ActivePreset; }

	static void RegisterConsoleCommands();

private:
	static EGlasslineGraphicsPreset ActivePreset;
};
