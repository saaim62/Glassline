#include "Misc/AutomationTest.h"
#include "Contracts/GlasslineMatchContract.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGlasslineDeterministicRoundTest,
	"Glassline.Rules.DeterministicRoundAndPrecedence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGlasslineDeterministicRoundTest::RunTest(const FString& Parameters)
{
	FGlasslineMatchRulesConfig Config;
	Config.PreparationSeconds = 10.0f;
	Config.LiveSeconds = 105.0f;
	Config.ActiveRelaySeconds = 35.0f;
	Config.IntermissionSeconds = 5.0f;
	Config.HalftimeSwapAfterRounds = 6;
	Config.RoundsToWin = 7;
	Config.TeamSize = 5;

	FGlasslineRoundEvaluator Eval;
	Eval.InitializeMatch(Config);

	// 1. Preparation -> Live transition
	TestEqual(TEXT("Initial round number"), Eval.GetSnapshot().RoundNumber, 1);
	TestEqual(TEXT("Initial phase"), Eval.GetSnapshot().Phase, EGlasslineMatchPhase::Preparation);

	FGlasslineTickEvents Events;
	Eval.AdvanceTick(10.0f, Events);
	TestEqual(TEXT("Preparation transitions to Live"), Eval.GetSnapshot().Phase, EGlasslineMatchPhase::Live);
	TestEqual(TEXT("Live timer initialized"), Eval.GetSnapshot().PhaseTimeRemaining, 105.0f);

	// 2. Same-tick Activation Commit beats Live Timer Expiry & Runner Elimination
	Events.AliveRunners = 0;
	Events.AliveWardens = 3;
	Events.bRelayActivationCommitted = true;
	Events.TargetSite = EGlasslineSiteId::Exchange;
	Eval.AdvanceTick(105.0f, Events);

	TestEqual(TEXT("Activation wins same-tick over timeout and Runner elimination"),
		Eval.GetSnapshot().Phase, EGlasslineMatchPhase::RelayActive);
	TestEqual(TEXT("Active relay timer set"), Eval.GetSnapshot().PhaseTimeRemaining, 35.0f);
	TestEqual(TEXT("Active site recorded"), Eval.GetSnapshot().Objective.TargetSite, EGlasslineSiteId::Exchange);

	// 3. Active relay stays live while all Runners remain eliminated, then completes -> Runners win
	Events.bRelayActivationCommitted = false;
	Eval.AdvanceTick(20.0f, Events);
	TestEqual(TEXT("Relay stays active with zero alive Runners"),
		Eval.GetSnapshot().Phase, EGlasslineMatchPhase::RelayActive);

	Eval.AdvanceTick(15.0f, Events);
	TestEqual(TEXT("Relay completion awards Runners"), Eval.GetSnapshot().LastRoundWinner, EGlasslineTeam::Runners);
	TestEqual(TEXT("Win reason is RelayCompleted"), Eval.GetSnapshot().LastRoundWinReason, EGlasslineRoundWinReason::RelayCompleted);
	TestEqual(TEXT("Runner score increments by 1"), Eval.GetSnapshot().RunnerScore, 1);
	TestEqual(TEXT("Phase enters Intermission"), Eval.GetSnapshot().Phase, EGlasslineMatchPhase::Intermission);

	// Advance intermission -> Round 2 Preparation -> Live
	Eval.AdvanceTick(5.0f, FGlasslineTickEvents());
	TestEqual(TEXT("Round 2 started"), Eval.GetSnapshot().RoundNumber, 2);
	Eval.AdvanceTick(10.0f, FGlasslineTickEvents());

	// 4. Same-tick Relay Completion vs Relay Disable -> Relay Completion wins (#1 > #2)
	FGlasslineTickEvents ActivateR2;
	ActivateR2.bRelayActivationCommitted = true;
	ActivateR2.TargetSite = EGlasslineSiteId::Array;
	Eval.AdvanceTick(10.0f, ActivateR2);
	TestEqual(TEXT("Round 2 RelayActive"), Eval.GetSnapshot().Phase, EGlasslineMatchPhase::RelayActive);

	FGlasslineTickEvents TieCompleteAndDisable;
	TieCompleteAndDisable.bRelayTimerCompleted = true;
	TieCompleteAndDisable.bRelayDisableCompleted = true;
	Eval.AdvanceTick(1.0f, TieCompleteAndDisable);
	TestEqual(TEXT("Same-tick completion beats disable"), Eval.GetSnapshot().LastRoundWinner, EGlasslineTeam::Runners);
	TestEqual(TEXT("Runner score is 2"), Eval.GetSnapshot().RunnerScore, 2);

	// 4b. Separate round: RelayDisabled with 10s remaining awards Wardens +1
	Eval.AdvanceTick(5.0f, FGlasslineTickEvents()); // Intermission -> Round 3 Prep
	Eval.AdvanceTick(10.0f, FGlasslineTickEvents()); // Prep -> Live
	FGlasslineTickEvents ActivateR3;
	ActivateR3.bRelayActivationCommitted = true;
	ActivateR3.TargetSite = EGlasslineSiteId::Exchange;
	Eval.AdvanceTick(5.0f, ActivateR3);
	Eval.AdvanceTick(25.0f, FGlasslineTickEvents()); // 10s remaining on active relay

	FGlasslineTickEvents DisableR3;
	DisableR3.bRelayDisableCompleted = true;
	Eval.AdvanceTick(0.0f, DisableR3);
	TestEqual(TEXT("Relay disable awards Wardens"), Eval.GetSnapshot().LastRoundWinner, EGlasslineTeam::Wardens);
	TestEqual(TEXT("Win reason is RelayDisabled"), Eval.GetSnapshot().LastRoundWinReason, EGlasslineRoundWinReason::RelayDisabled);
	TestEqual(TEXT("Warden score increments to 1"), Eval.GetSnapshot().WardenScore, 1);

	// 5. Full 13-round deterministic match: 3-3 halftime swap at Round 6, 6-6 tie -> Sudden-Death Round 13 (7-6)
	FGlasslineRoundEvaluator MatchEval;
	MatchEval.InitializeMatch(Config);

	for (int32 RoundIdx = 1; RoundIdx <= 13; ++RoundIdx)
	{
		TestEqual(TEXT("Expected round index"), MatchEval.GetSnapshot().RoundNumber, RoundIdx);
		MatchEval.AdvanceTick(10.0f, FGlasslineTickEvents()); // Prep -> Live

		FGlasslineTickEvents RoundEnd;
		// Alternate wins: odd rounds -> Runners (Wardens eliminated), even rounds -> Wardens (timeout)
		if ((RoundIdx % 2) == 1)
		{
			RoundEnd.AliveRunners = 2;
			RoundEnd.AliveWardens = 0;
			MatchEval.AdvanceTick(15.0f, RoundEnd);
		}
		else
		{
			RoundEnd.AliveRunners = 1;
			RoundEnd.AliveWardens = 2;
			MatchEval.AdvanceTick(105.0f, RoundEnd);
		}

		if (RoundIdx == 6)
		{
			TestEqual(TEXT("HalftimeSwap triggered after Round 6"),
				MatchEval.GetSnapshot().Phase, EGlasslineMatchPhase::HalftimeSwap);
			TestEqual(TEXT("Runner score 3 at halftime"), MatchEval.GetSnapshot().RunnerScore, 3);
			TestEqual(TEXT("Warden score 3 at halftime"), MatchEval.GetSnapshot().WardenScore, 3);
			TestFalse(TEXT("Not yet swapped during HalftimeSwap"), MatchEval.GetSnapshot().bSidesSwapped);
		}

		if (RoundIdx < 13)
		{
			MatchEval.AdvanceTick(5.0f, FGlasslineTickEvents()); // Intermission/Halftime -> Next Prep
			if (RoundIdx == 6)
			{
				TestTrue(TEXT("Sides swapped entering Round 7"), MatchEval.GetSnapshot().bSidesSwapped);
			}
		}
	}

	const FGlasslineMatchSnapshot& Final = MatchEval.GetSnapshot();
	TestEqual(TEXT("Match complete after Sudden-Death Round 13"), Final.Phase, EGlasslineMatchPhase::MatchComplete);
	TestEqual(TEXT("Runners win 7-6"), Final.RunnerScore, 7);
	TestEqual(TEXT("Wardens finish with 6"), Final.WardenScore, 6);
	TestEqual(TEXT("Completed rounds equals 13"), Final.CompletedRounds, 13);
	TestEqual(TEXT("Total points awarded equals 13"), Final.RunnerScore + Final.WardenScore, 13);
	TestEqual(TEXT("Match winner is Runners"), Final.MatchWinner, EGlasslineTeam::Runners);

	return true;
}
