#pragma once

#include "CoreMinimal.h"
#include "GlasslineTypes.generated.h"

UENUM(BlueprintType)
enum class EGlasslineTeam : uint8
{
	None = 0,
	Runners = 1,
	Wardens = 2,
	Spectator = 3
};

UENUM(BlueprintType)
enum class EGlasslineMatchPhase : uint8
{
	WaitingToStart = 0,
	Preparation = 1,
	Live = 2,
	RelayActive = 3,
	Intermission = 4,
	HalftimeSwap = 5,
	MatchComplete = 6
};

UENUM(BlueprintType)
enum class EGlasslineRoundWinReason : uint8
{
	None = 0,
	RelayCompleted = 1,
	RelayDisabled = 2,
	AllWardensEliminated = 3,
	AllRunnersEliminatedPreActivation = 4,
	LiveTimerExpired = 5
};

UENUM(BlueprintType)
enum class EGlasslineSiteId : uint8
{
	None = 0,
	Exchange = 1,
	Array = 2
};

UENUM(BlueprintType)
enum class EGlasslineWeaponSlot : uint8
{
	Primary = 0,
	Sidearm = 1,
	RelayDevice = 2
};

UENUM(BlueprintType)
enum class EGlasslineDifficultyPreset : uint8
{
	Recruit = 0,
	Standard = 1,
	Veteran = 2
};

UENUM(BlueprintType)
enum class EGlasslineWeaponId : uint8
{
	None = 0,
	VX79_Kestrel = 1,
	KP9_Viper = 2,
	S4_Talon = 3,
	P8_Wren,
	P14_Osprey,
	P45_Rook,
	P57_Kite,
	P2_Twin,
	S12_Bulwark,
	S18_Hail,
	K10_Whisper,
	K5_Metro,
	K45_Rivet,
	K90_Swarm,
	R16_Citadel,
	R22_Lynx,
	R44_Jackal,
	R61_Merlin,
	R70_Apex,
	M7_Ranger,
	M50_Titan,
	M12_Oracle,
	M40_Rail,
	L60_Forge
};

UENUM(BlueprintType)
enum class EGlasslineArena : uint8
{
	Terminal = 0,
	FreightYard,
	CoolingWorks,
	SunbreakDistrict
};

UENUM(BlueprintType)
enum class EGlasslineBotRole : uint8
{
	RelayCarrier = 0,
	EscortEntry = 1,
	SiteAnchorExchange = 2,
	SiteAnchorArray = 3,
	RotatorRetake = 4
};

struct GLASSLINE_API FGlasslineTeamHelpers
{
	static FORCEINLINE EGlasslineTeam GetOppositeTeam(EGlasslineTeam Team)
	{
		switch (Team)
		{
		case EGlasslineTeam::Runners:
			return EGlasslineTeam::Wardens;
		case EGlasslineTeam::Wardens:
			return EGlasslineTeam::Runners;
		default:
			return EGlasslineTeam::None;
		}
	}
};
