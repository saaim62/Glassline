#pragma once

#include "CoreMinimal.h"
#include "Contracts/GlasslineTypes.h"
#include "Core/GlasslineGraphicsPresets.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GlasslineUserSettings.generated.h"

/**
 * Persistent user preferences serialized to Saved/GlasslineSettings.json.
 */
USTRUCT(BlueprintType)
struct GLASSLINE_API FGlasslinePersistedSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	float MouseSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	float FieldOfView = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	float MasterVolume = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	EGlasslineGraphicsPreset VideoPreset = EGlasslineGraphicsPreset::Performance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	float FrameRateCap = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	EGlasslineTeam PreferredTeam = EGlasslineTeam::Runners;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	EGlasslineDifficultyPreset PreferredDifficulty = EGlasslineDifficultyPreset::Standard;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	EGlasslineWeaponId PreferredPrimaryWeapon = EGlasslineWeaponId::VX79_Kestrel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	EGlasslineWeaponId PreferredSidearm = EGlasslineWeaponId::S4_Talon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	EGlasslineArena PreferredArena = EGlasslineArena::Terminal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	FName ReloadKeyName = FName(TEXT("R"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	FName InteractKeyName = FName(TEXT("E"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glassline|Settings")
	FName QuickSwapKeyName = FName(TEXT("Q"));
};

UCLASS()
class GLASSLINE_API UGlasslineUserSettingsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Glassline|Settings")
	static FString GetSettingsFilePath();

	UFUNCTION(BlueprintCallable, Category = "Glassline|Settings")
	static bool LoadFromDisk(const FString& OptionalOverridePath = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Glassline|Settings")
	static bool SaveToDisk(const FString& OptionalOverridePath = TEXT(""));

	UFUNCTION(BlueprintPure, Category = "Glassline|Settings")
	static const FGlasslinePersistedSettings& Get();

	UFUNCTION(BlueprintCallable, Category = "Glassline|Settings")
	static void SetAndSave(
		const FGlasslinePersistedSettings& InSettings,
		bool bApplyGraphics = true,
		bool bSaveToDisk = true,
		const FString& OptionalOverridePath = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Glassline|Settings")
	static void ResetToDefaults();

	UFUNCTION(BlueprintCallable, Category = "Glassline|Settings")
	static void ApplyRuntimeSettings(bool bUncapFPSForBenchmark = false);

private:
	static FGlasslinePersistedSettings CachedSettings;
};
