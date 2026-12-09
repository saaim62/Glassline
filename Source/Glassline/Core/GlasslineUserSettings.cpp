#include "Core/GlasslineUserSettings.h"

#include "Combat/GlasslineWeaponComponent.h"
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
		const FGlasslineWeaponDefinition* Primary = FGlasslineWeaponDefinition::Find(In.PreferredPrimaryWeapon);
		if (!Primary || Primary->Slot != EGlasslineWeaponSlot::Primary)
		{
			In.PreferredPrimaryWeapon = EGlasslineWeaponId::VX79_Kestrel;
		}
		const FGlasslineWeaponDefinition* Sidearm = FGlasslineWeaponDefinition::Find(In.PreferredSidearm);
		if (!Sidearm || Sidearm->Slot != EGlasslineWeaponSlot::Sidearm)
		{
			In.PreferredSidearm = EGlasslineWeaponId::S4_Talon;
		}
		if (In.PreferredArena > EGlasslineArena::SunbreakDistrict)
		{
			In.PreferredArena = EGlasslineArena::Terminal;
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
		const FGlasslineWeaponDefinition* Definition = FGlasslineWeaponDefinition::Find(WeaponId);
		return Definition ? Definition->WeaponId.ToString() : FString();
	}

	EGlasslineWeaponId StringToWeapon(const FString& Str)
	{
		const FName Name(*Str);
		for (const FGlasslineWeaponDefinition& Definition : FGlasslineWeaponDefinition::GetArmory())
		{
			if (Definition.WeaponId == Name)
			{
				return Definition.WeaponEnumId;
			}
		}
		return EGlasslineWeaponId::None;
	}

	FString PresetToString(EGlasslineGraphicsPreset Preset)
	{
		switch (Preset)
		{
		case EGlasslineGraphicsPreset::Visual:
			return TEXT("Visual");
		case EGlasslineGraphicsPreset::VisualUltra:
			return TEXT("VisualUltra");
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
		if (Str.Equals(TEXT("VisualUltra"), ESearchCase::IgnoreCase))
		{
			return EGlasslineGraphicsPreset::VisualUltra;
		}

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
	if (RootObj->TryGetStringField(TEXT("preferredSidearm"), StrVal))
	{
		Loaded.PreferredSidearm = GlasslineSettingsInternal::StringToWeapon(StrVal);
	}
	if (RootObj->TryGetNumberField(TEXT("preferredArena"), NumVal) && NumVal >= 0.0 && NumVal <= static_cast<double>(EGlasslineArena::SunbreakDistrict))
	{
		Loaded.PreferredArena = static_cast<EGlasslineArena>(static_cast<uint8>(NumVal));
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

	// Migrate the old Performance/120 default pair. Preserve other saved combinations.
	double Version = 1.0;
	RootObj->TryGetNumberField(TEXT("version"), Version);
	if (Version < 2.0 && Loaded.VideoPreset == EGlasslineGraphicsPreset::Performance
		&& FMath::IsNearlyEqual(Loaded.FrameRateCap, 120.0f))
	{
		Loaded.VideoPreset = EGlasslineGraphicsPreset::Visual;
		Loaded.FrameRateCap = 60.0f;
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
	RootObj->SetNumberField(TEXT("version"), 2);
	RootObj->SetNumberField(TEXT("mouseSensitivity"), CachedSettings.MouseSensitivity);
	RootObj->SetNumberField(TEXT("fieldOfView"), CachedSettings.FieldOfView);
	RootObj->SetNumberField(TEXT("masterVolume"), CachedSettings.MasterVolume);
	RootObj->SetStringField(TEXT("videoPreset"), GlasslineSettingsInternal::PresetToString(CachedSettings.VideoPreset));
	RootObj->SetNumberField(TEXT("frameRateCap"), CachedSettings.FrameRateCap);
	RootObj->SetStringField(TEXT("preferredTeam"), GlasslineSettingsInternal::TeamToString(CachedSettings.PreferredTeam));
	RootObj->SetStringField(TEXT("preferredDifficulty"), GlasslineSettingsInternal::DifficultyToString(CachedSettings.PreferredDifficulty));
	RootObj->SetStringField(TEXT("preferredPrimaryWeapon"), GlasslineSettingsInternal::WeaponToString(CachedSettings.PreferredPrimaryWeapon));
	RootObj->SetStringField(TEXT("preferredSidearm"), GlasslineSettingsInternal::WeaponToString(CachedSettings.PreferredSidearm));
	RootObj->SetNumberField(TEXT("preferredArena"), static_cast<uint8>(CachedSettings.PreferredArena));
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
