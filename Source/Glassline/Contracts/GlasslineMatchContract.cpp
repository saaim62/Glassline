#include "Contracts/GlasslineMatchContract.h"

void FGlasslineRoundEvaluator::InitializeMatch(const FGlasslineMatchRulesConfig& InConfig)
{
	RulesConfig = InConfig;
	Snapshot = FGlasslineMatchSnapshot();
	Snapshot.Phase = EGlasslineMatchPhase::Preparation;
	Snapshot.RoundNumber = 1;
	Snapshot.PhaseTimeRemaining = RulesConfig.PreparationSeconds;
	Snapshot.Objective.RelayState = EGlasslineRelayState::Carried;
	Snapshot.Objective.TargetSite = EGlasslineSiteId::None;
	Snapshot.Objective.RelayTimeRemaining = 0.0f;
}

void FGlasslineRoundEvaluator::StartNextRound()
{
	if (Snapshot.Phase == EGlasslineMatchPhase::MatchComplete)
	{
		return;
	}

	if (Snapshot.Phase == EGlasslineMatchPhase::HalftimeSwap)
	{
		const int32 PreviousRunnerScore = Snapshot.RunnerScore;
		Snapshot.RunnerScore = Snapshot.WardenScore;
		Snapshot.WardenScore = PreviousRunnerScore;
		Snapshot.bSidesSwapped = true;
	}

	Snapshot.RoundNumber += 1;
	Snapshot.Phase = EGlasslineMatchPhase::Preparation;
	Snapshot.PhaseTimeRemaining = RulesConfig.PreparationSeconds;
	Snapshot.Objective = FGlasslineObjectiveSnapshot();
	Snapshot.Objective.RelayState = EGlasslineRelayState::Carried;
}

FGlasslineMatchSnapshot FGlasslineRoundEvaluator::AdvanceTick(float DeltaSeconds, const FGlasslineTickEvents& Events)
{
	const float ClampedDelta = FMath::Max(0.0f, DeltaSeconds);

	switch (Snapshot.Phase)
	{
	case EGlasslineMatchPhase::WaitingToStart:
	case EGlasslineMatchPhase::MatchComplete:
		return Snapshot;

	case EGlasslineMatchPhase::Preparation:
		Snapshot.PhaseTimeRemaining = FMath::Max(0.0f, Snapshot.PhaseTimeRemaining - ClampedDelta);
		if (Snapshot.PhaseTimeRemaining <= 0.0f)
		{
			Snapshot.Phase = EGlasslineMatchPhase::Live;
			Snapshot.PhaseTimeRemaining = RulesConfig.LiveSeconds;
		}
		return Snapshot;

	case EGlasslineMatchPhase::Live:
	case EGlasslineMatchPhase::RelayActive:
	{
		Snapshot.PhaseTimeRemaining = FMath::Max(0.0f, Snapshot.PhaseTimeRemaining - ClampedDelta);

		// 1. Relay Timer Completion (highest precedence)
		if (Snapshot.Phase == EGlasslineMatchPhase::RelayActive
			&& (Events.bRelayTimerCompleted || Snapshot.PhaseTimeRemaining <= 0.0f))
		{
			Snapshot.Objective.RelayState = EGlasslineRelayState::Completed;
			Snapshot.Objective.RelayTimeRemaining = 0.0f;
			AwardRoundWin(EGlasslineTeam::Runners, EGlasslineRoundWinReason::RelayCompleted);
			return Snapshot;
		}

		// 2. Relay Disable Completion
		if (Snapshot.Phase == EGlasslineMatchPhase::RelayActive && Events.bRelayDisableCompleted)
		{
			Snapshot.Objective.RelayState = EGlasslineRelayState::Disabled;
			Snapshot.Objective.RelayTimeRemaining = 0.0f;
			AwardRoundWin(EGlasslineTeam::Wardens, EGlasslineRoundWinReason::RelayDisabled);
			return Snapshot;
		}

		// 3. Relay Activation Commit (blocks pre-activation timeout & Runner-elimination loss on same tick)
		if (Snapshot.Phase == EGlasslineMatchPhase::Live && Events.bRelayActivationCommitted)
		{
			Snapshot.Phase = EGlasslineMatchPhase::RelayActive;
			Snapshot.PhaseTimeRemaining = RulesConfig.ActiveRelaySeconds;
			Snapshot.Objective.RelayState = EGlasslineRelayState::Active;
			Snapshot.Objective.TargetSite = (Events.TargetSite != EGlasslineSiteId::None)
				? Events.TargetSite
				: EGlasslineSiteId::Exchange;
			Snapshot.Objective.RelayTimeRemaining = RulesConfig.ActiveRelaySeconds;
			return Snapshot;
		}

		// 4. Team Elimination (active relay remains live if all Runners are eliminated)
		if (Events.AliveWardens <= 0)
		{
			AwardRoundWin(EGlasslineTeam::Runners, EGlasslineRoundWinReason::AllWardensEliminated);
			return Snapshot;
		}

		if (Snapshot.Phase == EGlasslineMatchPhase::Live && Events.AliveRunners <= 0)
		{
			AwardRoundWin(EGlasslineTeam::Wardens, EGlasslineRoundWinReason::AllRunnersEliminatedPreActivation);
			return Snapshot;
		}

		if (Snapshot.Phase == EGlasslineMatchPhase::RelayActive)
		{
			Snapshot.Objective.RelayTimeRemaining = Snapshot.PhaseTimeRemaining;
		}

		// 5. Pre-Activation Live Timer Expiry
		if (Snapshot.Phase == EGlasslineMatchPhase::Live && Snapshot.PhaseTimeRemaining <= 0.0f)
		{
			AwardRoundWin(EGlasslineTeam::Wardens, EGlasslineRoundWinReason::LiveTimerExpired);
			return Snapshot;
		}

		return Snapshot;
	}

	case EGlasslineMatchPhase::Intermission:
	case EGlasslineMatchPhase::HalftimeSwap:
		Snapshot.PhaseTimeRemaining = FMath::Max(0.0f, Snapshot.PhaseTimeRemaining - ClampedDelta);
		if (Snapshot.PhaseTimeRemaining <= 0.0f)
		{
			StartNextRound();
		}
		return Snapshot;

	default:
		return Snapshot;
	}
}

void FGlasslineRoundEvaluator::AwardRoundWin(EGlasslineTeam Winner, EGlasslineRoundWinReason Reason)
{
	if (Winner == EGlasslineTeam::Runners)
	{
		Snapshot.RunnerScore += 1;
	}
	else if (Winner == EGlasslineTeam::Wardens)
	{
		Snapshot.WardenScore += 1;
	}

	Snapshot.CompletedRounds += 1;
	Snapshot.LastRoundWinner = Winner;
	Snapshot.LastRoundWinReason = Reason;

	if (Snapshot.RunnerScore >= RulesConfig.RoundsToWin || Snapshot.WardenScore >= RulesConfig.RoundsToWin)
	{
		Snapshot.Phase = EGlasslineMatchPhase::MatchComplete;
		Snapshot.MatchWinner = Winner;
		Snapshot.PhaseTimeRemaining = 0.0f;
		return;
	}

	if (!Snapshot.bSidesSwapped && Snapshot.CompletedRounds >= RulesConfig.HalftimeSwapAfterRounds)
	{
		Snapshot.Phase = EGlasslineMatchPhase::HalftimeSwap;
		Snapshot.PhaseTimeRemaining = RulesConfig.IntermissionSeconds;
		return;
	}

	Snapshot.Phase = EGlasslineMatchPhase::Intermission;
	Snapshot.PhaseTimeRemaining = RulesConfig.IntermissionSeconds;
}
