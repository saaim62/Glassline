#include "Match/GlasslineGameState.h"

#include "Engine/World.h"
#include "Match/GlasslineRelaySite.h"

void AGlasslineGameState::SetMatchStateData(const FGlasslineMatchSnapshot& InSnapshot, const FGlasslineMatchRulesConfig& InConfig)
{
	MatchSnapshot = InSnapshot;
	RulesConfig = InConfig;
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
