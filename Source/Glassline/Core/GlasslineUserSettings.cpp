#include "Core/GlasslineUserSettings.h"

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FGlasslinePersistedSettings UGlasslineUserSettingsLibrary::CachedSettings;

namespace GlasslineSettingsInternal
{
	FGlasslinePersistedSettings Sanitize(FGlasslinePersistedSettings In)
	{
		In.MouseSensitivity = FMath::Clamp(In.MouseSensitivity, 0.2f, 3.0f);
		In.FieldOfView = FMath::Clamp(In.FieldOfView, 75.0f, 110.0f);
		In.MasterVolume = FMath::Clamp(In.MasterVolume, 0.0f, 1.0f);
		if (In.FrameRateCap > 1.0f)
		{
			In.FrameRateCap = FMath::Clamp(In.FrameRateCap, 30.0f, 240.0f);
		}
		else
		{
			In.FrameRateCap = 0.0f;
		}
		if (In.PreferredTeam != EGlasslineTeam::Runners && In.PreferredTeam != EGlasslineTeam::Wardens)
		{
			In.PreferredTeam = EGlasslineTeam::Runners;
		}
		if (In.PreferredPrimaryWeapon != EGlasslineWeaponId::VX79_Kestrel
			&& In.PreferredPrimaryWeapon != EGlasslineWeaponId::KP9_Viper)
		{
			In.PreferredPrimaryWeapon = EGlasslineWeaponId::VX79_Kestrel;
		}
		if (In.ReloadKeyName.IsNone())
		{
			In.ReloadKeyName = FName(TEXT("R"));
		}
		if (In.InteractKeyName.IsNone())
		{
			In.InteractKeyName = FName(TEXT("E"));
		}
		if (In.QuickSwapKeyName.IsNone())
		{
			In.QuickSwapKeyName = FName(TEXT("Q"));
		}
		return In;
	}

	FString TeamToString(EGlasslineTeam Team)
	{
		return (Team == EGlasslineTeam::Wardens) ? TEXT("Wardens") : TEXT("Runners");
	}

	EGlasslineTeam StringToTeam(const FString& Str)
	{
		return Str.Equals(TEXT("Wardens"), ESearchCase::IgnoreCase)
			? EGlasslineTeam::Wardens
			: EGlasslineTeam::Runners;
	}

	FString DifficultyToString(EGlasslineDifficultyPreset Diff)
	{
		switch (Diff)
		{
		case EGlasslineDifficultyPreset::Recruit:
			return TEXT("Recruit");
		case EGlasslineDifficultyPreset::Veteran:
			return TEXT("Veteran");
		case EGlasslineDifficultyPreset::Standard:
		default:
			return TEXT("Standard");
		}
	}

	EGlasslineDifficultyPreset StringToDifficulty(const FString& Str)
	{
		if (Str.Equals(TEXT("Recruit"), ESearchCase::IgnoreCase))
		{
			return EGlasslineDifficultyPreset::Recruit;
		}
		if (Str.Equals(TEXT("Veteran"), ESearchCase::IgnoreCase))
		{
			return EGlasslineDifficultyPreset::Veteran;
		}
		return EGlasslineDifficultyPreset::Standard;
	}

	FString WeaponToString(EGlasslineWeaponId WeaponId)
	{
		return (WeaponId == EGlasslineWeaponId::KP9_Viper)
			? TEXT("KP9_Viper")
			: TEXT("VX79_Kestrel");
	}

	EGlasslineWeaponId StringToWeapon(const FString& Str)
	{
		return Str.Equals(TEXT("KP9_Viper"), ESearchCase::IgnoreCase)
			? EGlasslineWeaponId::KP9_Viper
			: EGlasslineWeaponId::VX79_Kestrel;
	}

	FString PresetToString(EGlasslineGraphicsPreset Preset)
	{
		switch (Preset)
		{
		case EGlasslineGraphicsPreset::Visual:
			return TEXT("Visual");
		case EGlasslineGraphicsPreset::VisualHardwareLumen:
			return TEXT("VisualHardwareLumen");
		case EGlasslineGraphicsPreset::CompetitiveLow:
			return TEXT("CompetitiveLow");
		case EGlasslineGraphicsPreset::Performance:
		default:
			return TEXT("Performance");
		}
	}

	EGlasslineGraphicsPreset StringToPreset(const FString& Str)
	{
		if (Str.Equals(TEXT("Visual"), ESearchCase::IgnoreCase))
		{
			return EGlasslineGraphicsPreset::Visual;
		}
		if (Str.Equals(TEXT("VisualHardwareLumen"), ESearchCase::IgnoreCase))
		{
			return EGlasslineGraphicsPreset::VisualHardwareLumen;
		}
		if (Str.Equals(TEXT("CompetitiveLow"), ESearchCase::IgnoreCase))
		{
			return EGlasslineGraphicsPreset::CompetitiveLow;
		}
		return EGlasslineGraphicsPreset::Performance;
	}
}

FString UGlasslineUserSettingsLibrary::GetSettingsFilePath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("GlasslineSettings.json"));
}

bool UGlasslineUserSettingsLibrary::LoadFromDisk(const FString& OptionalOverridePath)
{
	const FString FilePath = OptionalOverridePath.IsEmpty() ? GetSettingsFilePath() : OptionalOverridePath;
	FString JsonStr;
	if (!FFileHelper::LoadFileToString(JsonStr, *FilePath))
	{
		CachedSettings = GlasslineSettingsInternal::Sanitize(FGlasslinePersistedSettings());
		return false;
	}

	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		CachedSettings = GlasslineSettingsInternal::Sanitize(FGlasslinePersistedSettings());
		return false;
	}

	FGlasslinePersistedSettings Loaded = FGlasslinePersistedSettings();
	double NumVal = 0.0;
	if (RootObj->TryGetNumberField(TEXT("mouseSensitivity"), NumVal))
	{
		Loaded.MouseSensitivity = static_cast<float>(NumVal);
	}
	if (RootObj->TryGetNumberField(TEXT("fieldOfView"), NumVal))
	{
		Loaded.FieldOfView = static_cast<float>(NumVal);
	}
	if (RootObj->TryGetNumberField(TEXT("masterVolume"), NumVal))
	{
		Loaded.MasterVolume = static_cast<float>(NumVal);
	}
	if (RootObj->TryGetNumberField(TEXT("frameRateCap"), NumVal))
	{
		Loaded.FrameRateCap = static_cast<float>(NumVal);
	}

	FString StrVal;
	if (RootObj->TryGetStringField(TEXT("videoPreset"), StrVal))
	{
		Loaded.VideoPreset = GlasslineSettingsInternal::StringToPreset(StrVal);
	}
	if (RootObj->TryGetStringField(TEXT("preferredTeam"), StrVal))
	{
		Loaded.PreferredTeam = GlasslineSettingsInternal::StringToTeam(StrVal);
	}
	if (RootObj->TryGetStringField(TEXT("preferredDifficulty"), StrVal))
	{
		Loaded.PreferredDifficulty = GlasslineSettingsInternal::StringToDifficulty(StrVal);
	}
	if (RootObj->TryGetStringField(TEXT("preferredPrimaryWeapon"), StrVal))
	{
		Loaded.PreferredPrimaryWeapon = GlasslineSettingsInternal::StringToWeapon(StrVal);
	}
	if (RootObj->TryGetStringField(TEXT("reloadKey"), StrVal))
	{
		Loaded.ReloadKeyName = FName(*StrVal);
	}
	if (RootObj->TryGetStringField(TEXT("interactKey"), StrVal))
	{
		Loaded.InteractKeyName = FName(*StrVal);
	}
	if (RootObj->TryGetStringField(TEXT("quickSwapKey"), StrVal))
	{
		Loaded.QuickSwapKeyName = FName(*StrVal);
	}

	CachedSettings = GlasslineSettingsInternal::Sanitize(Loaded);
	return true;
}

bool UGlasslineUserSettingsLibrary::SaveToDisk(const FString& OptionalOverridePath)
{
	CachedSettings = GlasslineSettingsInternal::Sanitize(CachedSettings);
	const FString FilePath = OptionalOverridePath.IsEmpty() ? GetSettingsFilePath() : OptionalOverridePath;
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);

	TSharedRef<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetNumberField(TEXT("version"), 1);
	RootObj->SetNumberField(TEXT("mouseSensitivity"), CachedSettings.MouseSensitivity);
	RootObj->SetNumberField(TEXT("fieldOfView"), CachedSettings.FieldOfView);
	RootObj->SetNumberField(TEXT("masterVolume"), CachedSettings.MasterVolume);
	RootObj->SetStringField(TEXT("videoPreset"), GlasslineSettingsInternal::PresetToString(CachedSettings.VideoPreset));
	RootObj->SetNumberField(TEXT("frameRateCap"), CachedSettings.FrameRateCap);
	RootObj->SetStringField(TEXT("preferredTeam"), GlasslineSettingsInternal::TeamToString(CachedSettings.PreferredTeam));
	RootObj->SetStringField(TEXT("preferredDifficulty"), GlasslineSettingsInternal::DifficultyToString(CachedSettings.PreferredDifficulty));
	RootObj->SetStringField(TEXT("preferredPrimaryWeapon"), GlasslineSettingsInternal::WeaponToString(CachedSettings.PreferredPrimaryWeapon));
	RootObj->SetStringField(TEXT("reloadKey"), CachedSettings.ReloadKeyName.ToString());
	RootObj->SetStringField(TEXT("interactKey"), CachedSettings.InteractKeyName.ToString());
	RootObj->SetStringField(TEXT("quickSwapKey"), CachedSettings.QuickSwapKeyName.ToString());

	FString OutputJson;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputJson);
	if (!FJsonSerializer::Serialize(RootObj, Writer))
	{
		return false;
	}

	return FFileHelper::SaveStringToFile(OutputJson, *FilePath);
}

const FGlasslinePersistedSettings& UGlasslineUserSettingsLibrary::Get()
{
	return CachedSettings;
}

void UGlasslineUserSettingsLibrary::SetAndSave(
	const FGlasslinePersistedSettings& InSettings,
	bool bApplyGraphics,
	bool bSaveToDisk,
	const FString& OptionalOverridePath)
{
	CachedSettings = GlasslineSettingsInternal::Sanitize(InSettings);
	if (bApplyGraphics)
	{
		ApplyRuntimeSettings(false);
	}
	if (bSaveToDisk)
	{
		SaveToDisk(OptionalOverridePath);
	}
}

void UGlasslineUserSettingsLibrary::ResetToDefaults()
{
	CachedSettings = GlasslineSettingsInternal::Sanitize(FGlasslinePersistedSettings());
}

void UGlasslineUserSettingsLibrary::ApplyRuntimeSettings(bool bUncapFPSForBenchmark)
{
	UGlasslineGraphicsPresetLibrary::ApplyPreset(CachedSettings.VideoPreset, bUncapFPSForBenchmark);
	if (!bUncapFPSForBenchmark)
	{
		UGlasslineGraphicsPresetLibrary::ApplyFrameRateCap(CachedSettings.FrameRateCap);
	}
}
