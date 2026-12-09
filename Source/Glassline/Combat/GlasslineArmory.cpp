#include "Combat/GlasslineWeaponComponent.h"

namespace
{
	FGlasslineWeaponDefinition MakeWeapon(EGlasslineWeaponId Id, const TCHAR* Name,
		EGlasslineWeaponClass Class, int32 Magazine, float Interval, float Reload, float Accuracy,
		bool bAutomatic)
	{
		FGlasslineWeaponDefinition Weapon;
		Weapon.WeaponId = FName(*StaticEnum<EGlasslineWeaponId>()->GetNameStringByValue(static_cast<int64>(Id)));
		Weapon.WeaponEnumId = Id;
		Weapon.DisplayName = Name;
		Weapon.WeaponClass = Class;
		Weapon.MagazineCapacity = Magazine;
		Weapon.InitialReserveAmmo = Magazine * 3;
		Weapon.FireIntervalSeconds = Interval;
		Weapon.ReloadDurationSeconds = Reload;
		Weapon.ADSSpreadDegrees = Accuracy;
		Weapon.bAutomatic = bAutomatic;

		switch (Class)
		{
		case EGlasslineWeaponClass::Pistol:
			Weapon.Slot = EGlasslineWeaponSlot::Sidearm;
			Weapon.BaseDamage = 25.0f;
			Weapon.InitialReserveAmmo = Magazine * 4;
			Weapon.ADSFOV = 78.0f;
			Weapon.MoveSpeedMultiplier = 1.08f;
			Weapon.HipSpreadDegrees = 0.68f;
			Weapon.MaxRangeCm = 9500.0f;
			break;
		case EGlasslineWeaponClass::Shotgun:
			Weapon.BaseDamage = bAutomatic ? 64.0f : 80.0f;
			Weapon.PelletsPerShot = 8;
			Weapon.ADSFOV = 72.0f;
			Weapon.MaxRangeCm = 2400.0f;
			Weapon.HipSpreadDegrees = 3.6f;
			Weapon.VerticalRecoilKick = 1.35f;
			break;
		case EGlasslineWeaponClass::SMG:
			Weapon.BaseDamage = 24.0f;
			Weapon.ADSFOV = 76.0f;
			Weapon.MoveSpeedMultiplier = 1.05f;
			Weapon.HipSpreadDegrees = 0.72f;
			Weapon.MaxRangeCm = 9000.0f;
			Weapon.VerticalRecoilKick = 0.38f;
			break;
		case EGlasslineWeaponClass::Sniper:
			Weapon.BaseDamage = 110.0f;
			Weapon.ADSFOV = bAutomatic ? 44.0f : 34.0f;
			Weapon.MoveSpeedMultiplier = 0.86f;
			Weapon.HipSpreadDegrees = 3.2f;
			Weapon.MaxRangeCm = 20000.0f;
			Weapon.VerticalRecoilKick = 1.8f;
			break;
		case EGlasslineWeaponClass::LMG:
			Weapon.BaseDamage = 40.0f;
			Weapon.MoveSpeedMultiplier = 0.82f;
			Weapon.HipSpreadDegrees = 1.6f;
			Weapon.VerticalRecoilKick = 0.9f;
			break;
		case EGlasslineWeaponClass::Rifle:
			break;
		}
		return Weapon;
	}
}

const TArray<FGlasslineWeaponDefinition>& FGlasslineWeaponDefinition::GetArmory()
{
	using Id = EGlasslineWeaponId;
	using Class = EGlasslineWeaponClass;
	static const TArray<FGlasslineWeaponDefinition> Armory = {
		MakeWeapon(Id::S4_Talon, TEXT("S-4 Talon"), Class::Pistol, 15, 0.16f, 1.35f, 0.22f, false),
		MakeWeapon(Id::P8_Wren, TEXT("P-8 Wren"), Class::Pistol, 12, 0.20f, 1.55f, 0.15f, false),
		MakeWeapon(Id::P14_Osprey, TEXT("P-14 Osprey"), Class::Pistol, 13, 0.18f, 1.48f, 0.19f, false),
		MakeWeapon(Id::P45_Rook, TEXT("P-45 Rook"), Class::Pistol, 7, 0.30f, 1.65f, 0.09f, false),
		MakeWeapon(Id::P57_Kite, TEXT("P-57 Kite"), Class::Pistol, 20, 0.19f, 1.72f, 0.26f, false),
		MakeWeapon(Id::P2_Twin, TEXT("P-2 Twin"), Class::Pistol, 30, 0.12f, 2.35f, 0.42f, false),
		MakeWeapon(Id::S12_Bulwark, TEXT("S-12 Bulwark"), Class::Shotgun, 8, 0.83f, 3.0f, 2.2f, false),
		MakeWeapon(Id::S18_Hail, TEXT("S-18 Hail"), Class::Shotgun, 7, 0.33f, 3.1f, 2.8f, true),
		MakeWeapon(Id::KP9_Viper, TEXT("KP-9 Viper"), Class::SMG, 36, 0.068f, 1.65f, 0.30f, true),
		MakeWeapon(Id::K10_Whisper, TEXT("K-10 Whisper"), Class::SMG, 30, 0.059f, 1.90f, 0.51f, true),
		MakeWeapon(Id::K5_Metro, TEXT("K-5 Metro"), Class::SMG, 30, 0.083f, 1.68f, 0.24f, true),
		MakeWeapon(Id::K45_Rivet, TEXT("K-45 Rivet"), Class::SMG, 25, 0.100f, 1.78f, 0.18f, true),
		MakeWeapon(Id::K90_Swarm, TEXT("K-90 Swarm"), Class::SMG, 50, 0.065f, 2.28f, 0.39f, true),
		MakeWeapon(Id::VX79_Kestrel, TEXT("VX-79 Kestrel"), Class::Rifle, 30, 0.10f, 2.1f, 0.18f, true),
		MakeWeapon(Id::R16_Citadel, TEXT("R-16 Citadel"), Class::Rifle, 30, 0.095f, 2.25f, 0.13f, true),
		MakeWeapon(Id::R22_Lynx, TEXT("R-22 Lynx"), Class::Rifle, 25, 0.092f, 2.02f, 0.21f, true),
		MakeWeapon(Id::R44_Jackal, TEXT("R-44 Jackal"), Class::Rifle, 35, 0.088f, 2.48f, 0.32f, true),
		MakeWeapon(Id::R61_Merlin, TEXT("R-61 Merlin"), Class::Rifle, 30, 0.11f, 2.38f, 0.09f, true),
		MakeWeapon(Id::R70_Apex, TEXT("R-70 Apex"), Class::Rifle, 30, 0.12f, 2.26f, 0.07f, true),
		MakeWeapon(Id::M7_Ranger, TEXT("M-7 Ranger"), Class::Sniper, 10, 0.88f, 2.20f, 0.05f, false),
		MakeWeapon(Id::M50_Titan, TEXT("M-50 Titan"), Class::Sniper, 10, 1.36f, 3.0f, 0.02f, false),
		MakeWeapon(Id::M12_Oracle, TEXT("M-12 Oracle"), Class::Sniper, 20, 0.36f, 2.9f, 0.15f, true),
		MakeWeapon(Id::M40_Rail, TEXT("M-40 Rail"), Class::Sniper, 30, 0.48f, 3.1f, 0.10f, true),
		MakeWeapon(Id::L60_Forge, TEXT("L-60 Forge"), Class::LMG, 100, 0.092f, 4.2f, 0.34f, true)
	};
	return Armory;
}

const FGlasslineWeaponDefinition* FGlasslineWeaponDefinition::Find(EGlasslineWeaponId Id)
{
	return GetArmory().FindByPredicate([Id](const FGlasslineWeaponDefinition& Weapon)
	{
		return Weapon.WeaponEnumId == Id;
	});
}

FGlasslineWeaponDefinition FGlasslineWeaponDefinition::MakeForWeaponId(EGlasslineWeaponId Id)
{
	const FGlasslineWeaponDefinition* Weapon = Find(Id);
	return Weapon ? *Weapon : FGlasslineWeaponDefinition();
}

float FGlasslineWeaponDefinition::GetTraceDamage(float DistanceCm) const
{
	const float Falloff = WeaponClass == EGlasslineWeaponClass::Shotgun
		? FMath::Lerp(1.0f, 0.25f, FMath::Clamp((DistanceCm - 400.0f) / FMath::Max(1.0f, MaxRangeCm - 400.0f), 0.0f, 1.0f))
		: 1.0f;
	return BaseDamage * Falloff / static_cast<float>(FMath::Max(1, PelletsPerShot));
}
