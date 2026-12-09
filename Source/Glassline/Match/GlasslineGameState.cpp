#include "Match/GlasslineGameState.h"

#include "Engine/World.h"
#include "Match/GlasslineRelaySite.h"
#include "Match/GlasslineTerminalBuilder.h"

TArray<EGlasslineSiteId> AGlasslineGameState::GetActiveObjectiveSites() const
{
	return { EGlasslineSiteId::Exchange, EGlasslineSiteId::Array };
}

FVector AGlasslineGameState::GetObjectiveSiteWorldLocation(EGlasslineSiteId SiteId) const
{
	return AGlasslineTerminalBuilder::GetArenaSiteLocation(Arena, SiteId);
}

TArray<FVector> AGlasslineGameState::GetTacticalApproachWaypoints(EGlasslineSiteId SiteId, EGlasslineTeam Team, int32 EntranceIndex) const
{
	if (Arena != EGlasslineArena::Terminal)
	{
		return AGlasslineTerminalBuilder::GetArenaApproach(Arena, SiteId, Team, EntranceIndex);
	}
	TArray<FVector> Waypoints;
	const int32 Lane = FMath::Abs(EntranceIndex) % 2;
	if (Team == EGlasslineTeam::Runners)
	{
		if (SiteId == EGlasslineSiteId::Array)
		{
			if (Lane == 0)
			{
				Waypoints.Add(FVector(-2800.0f, 1200.0f, 90.0f));
				Waypoints.Add(FVector(-2800.0f, 2550.0f, 90.0f));
				Waypoints.Add(AGlasslineTerminalBuilder::GetMaintenanceTunnelWaypoint());
				Waypoints.Add(FVector(-620.0f, 2450.0f, 90.0f));
				Waypoints.Add(FVector(240.0f, 2450.0f, 225.0f));
			}
			else
			{
				Waypoints.Add(FVector(-2550.0f, 900.0f, 90.0f));
				Waypoints.Add(FVector(-1200.0f, 1050.0f, 90.0f));
				Waypoints.Add(FVector(-450.0f, 880.0f, 90.0f));
				Waypoints.Add(FVector(-90.0f, 1280.0f, 90.0f));
				Waypoints.Add(FVector(560.0f, 1280.0f, 225.0f));
				Waypoints.Add(AGlasslineTerminalBuilder::GetSkybridgeWaypoint());
				Waypoints.Add(FVector(650.0f, 2080.0f, 225.0f));
			}
		}
		else
		{
			if (Lane == 0)
			{
				Waypoints.Add(FVector(-2550.0f, -900.0f, 90.0f));
				Waypoints.Add(AGlasslineTerminalBuilder::GetStreetMarketWaypoint());
				Waypoints.Add(FVector(-100.0f, -800.0f, 90.0f));
			}
			else
			{
				Waypoints.Add(FVector(-2550.0f, 900.0f, 90.0f));
				Waypoints.Add(AGlasslineTerminalBuilder::GetServiceStairsWaypoint());
				Waypoints.Add(FVector(-100.0f, 800.0f, 90.0f));
			}
		}
	}
	else
	{
		if (SiteId == EGlasslineSiteId::Array)
		{
			Waypoints.Add(FVector(2450.0f, 1450.0f, 90.0f));
			Waypoints.Add(AGlasslineTerminalBuilder::GetArrayEastRampWaypoint());
			Waypoints.Add(FVector(1220.0f, 2450.0f, 225.0f));
		}
		else
		{
			const float SideY = (Lane == 0) ? -780.0f : 780.0f;
			Waypoints.Add(FVector(2450.0f, (SideY < 0.0f) ? -950.0f : 950.0f, 90.0f));
			Waypoints.Add(FVector(1320.0f, SideY, 90.0f));
		}
	}
	return Waypoints;
}

void AGlasslineGameState::SetMatchStateData(const FGlasslineMatchSnapshot& InSnapshot, const FGlasslineMatchRulesConfig& InConfig)
{
	MatchSnapshot = InSnapshot;
	RulesConfig = InConfig;
}

void AGlasslineGameState::PushKillfeedEntry(const FGlasslineKillfeedEntry& Entry)
{
	KillfeedEntries.Insert(Entry, 0);
	if (KillfeedEntries.Num() > 5)
	{
		KillfeedEntries.SetNum(5);
	}
}

void AGlasslineGameState::TickKillfeed(float DeltaSeconds)
{
	for (int32 idx = KillfeedEntries.Num() - 1; idx >= 0; --idx)
	{
		KillfeedEntries[idx].TimeRemaining -= DeltaSeconds;
		if (KillfeedEntries[idx].TimeRemaining <= 0.0f)
		{
			KillfeedEntries.RemoveAt(idx);
		}
	}
}

void AGlasslineGameState::SetScoreboardRows(const TArray<FGlasslineScoreboardRow>& InRows)
{
	ScoreboardRows = InRows;
}

void AGlasslineGameState::ReportNoiseEvent(const FVector& Location, float LoudnessRadius, EGlasslineTeam SourceTeam, FName Tag)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	FGlasslineNoiseEvent Event;
	Event.Location = Location;
	Event.LoudnessRadius = LoudnessRadius;
	Event.SourceTeam = SourceTeam;
	Event.Tag = Tag;
	Event.TimestampSeconds = Now;
	NoiseEvents.Add(Event);

	// Keep buffer bounded
	if (NoiseEvents.Num() > 48)
	{
		NoiseEvents.RemoveAt(0, NoiseEvents.Num() - 48);
	}
}

TArray<FGlasslineNoiseEvent> AGlasslineGameState::QueryRecentNoises(double MaxAgeSeconds) const
{
	TArray<FGlasslineNoiseEvent> Out;
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	for (const FGlasslineNoiseEvent& Ev : NoiseEvents)
	{
		if ((Now - Ev.TimestampSeconds) <= MaxAgeSeconds)
		{
			Out.Add(Ev);
		}
	}
	return Out;
}

void AGlasslineGameState::ClearNoiseEvents()
{
	NoiseEvents.Reset();
}

void AGlasslineGameState::SetActiveDroppedRelay(AGlasslineDroppedRelay* InDroppedRelay)
{
	ActiveDroppedRelay = InDroppedRelay;
}

AGlasslineDroppedRelay* AGlasslineGameState::GetActiveDroppedRelay() const
{
	return ActiveDroppedRelay.Get();
}
