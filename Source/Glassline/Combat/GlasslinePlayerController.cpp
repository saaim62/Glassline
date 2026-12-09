#include "Combat/GlasslinePlayerController.h"

#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Core/GlasslineUserSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineTerminalBuilder.h"
#include "UI/GlasslineHUD.h"

AGlasslinePlayerController::AGlasslinePlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AGlasslinePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent)
	{
		return;
	}

	InputComponent->BindAxisKey(EKeys::W, this, &AGlasslinePlayerController::OnMoveForward);
	InputComponent->BindAxisKey(EKeys::S, this, &AGlasslinePlayerController::OnMoveForward);
	InputComponent->BindAxisKey(EKeys::D, this, &AGlasslinePlayerController::OnMoveRight);
	InputComponent->BindAxisKey(EKeys::A, this, &AGlasslinePlayerController::OnMoveRight);
	InputComponent->BindAxisKey(EKeys::MouseX, this, &AGlasslinePlayerController::OnLookYaw);
	InputComponent->BindAxisKey(EKeys::MouseY, this, &AGlasslinePlayerController::OnLookPitch);

	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AGlasslinePlayerController::OnFirePressed).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AGlasslinePlayerController::OnFireReleased).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AGlasslinePlayerController::OnADSPressed);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AGlasslinePlayerController::OnADSReleased);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AGlasslinePlayerController::OnReloadPressed);
	InputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &AGlasslinePlayerController::OnSprintPressed);
	InputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &AGlasslinePlayerController::OnSprintReleased);
	InputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &AGlasslinePlayerController::OnCrouchPressed);
	InputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &AGlasslinePlayerController::OnCrouchReleased);
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &AGlasslinePlayerController::OnCrouchPressed);
	InputComponent->BindKey(EKeys::C, IE_Released, this, &AGlasslinePlayerController::OnCrouchReleased);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AGlasslinePlayerController::OnJumpPressed);
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AGlasslinePlayerController::OnInteractPressed);
	InputComponent->BindKey(EKeys::E, IE_Released, this, &AGlasslinePlayerController::OnInteractReleased);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AGlasslinePlayerController::OnInteractPressed);
	InputComponent->BindKey(EKeys::F, IE_Released, this, &AGlasslinePlayerController::OnInteractReleased);
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AGlasslinePlayerController::OnSelectPrimary);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AGlasslinePlayerController::OnSelectSidearm);
	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AGlasslinePlayerController::OnQuickSwap);
	InputComponent->BindKey(EKeys::B, IE_Pressed, this, &AGlasslinePlayerController::OnToggleLoadout);
	InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &AGlasslinePlayerController::OnSelectVX79);
	InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &AGlasslinePlayerController::OnSelectKP9);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AGlasslinePlayerController::OnTogglePause).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AGlasslinePlayerController::OnTogglePause).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AGlasslinePlayerController::OnMenuConfirm).bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AGlasslinePlayerController::OnScoreboardPressed);
	InputComponent->BindKey(EKeys::Tab, IE_Released, this, &AGlasslinePlayerController::OnScoreboardReleased);
}

void AGlasslinePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (HitmarkerRemaining > 0.0f)
	{
		HitmarkerRemaining = FMath::Max(0.0f, HitmarkerRemaining - DeltaTime);
	}
	if (DamageFlashAlpha > 0.0f)
	{
		DamageFlashAlpha = FMath::Max(0.0f, DamageFlashAlpha - DeltaTime * 2.2f);
	}

	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	const bool bInMenuOrPause = (GM && GM->IsWaitingInMainMenu()) || bPauseMenuOpen;

	// Handle WASD directly when held cleanly
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		if (!bInMenuOrPause && Char->IsCombatAlive())
		{
			const float Fwd = (IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);
			const float Right = (IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
			if (!FMath::IsNearlyZero(Fwd))
			{
				Char->MoveForwardInput(Fwd);
			}
			if (!FMath::IsNearlyZero(Right))
			{
				Char->MoveRightInput(Right);
			}
			if (bFiringHeld)
			{
				Char->FireWeaponOnce();
			}
		}
		else if (!bInMenuOrPause)
		{
			UpdateSpectatorTarget();
		}
	}

	HUDStateChangedDelegate.Broadcast(GetHUDState());
}

void AGlasslinePlayerController::AssignRoundCharacter(AGlasslineCharacter* InCharacter)
{
	OwnedCombatCharacter = InCharacter;
	SpectatedTeammateName.Empty();
	bLoadoutPanelOpen = false;
	if (InCharacter)
	{
		if (GetPawn() != InCharacter)
		{
			Possess(InCharacter);
		}
		SetViewTarget(InCharacter);
	}
}

void AGlasslinePlayerController::NotifyDealtDamage(bool bWasHeadshot, bool bEliminated)
{
	(void)bEliminated;
	HitmarkerRemaining = 0.16f;
	bHitmarkerHeadshot = bWasHeadshot;
}

void AGlasslinePlayerController::NotifyTookDamage(const FVector& HitLocation, AActor* InstigatorActor)
{
	DamageFlashAlpha = 0.85f;
	if (const AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		const FVector SourceLoc = InstigatorActor ? InstigatorActor->GetActorLocation() : HitLocation;
		const FVector ToSource = (SourceLoc - Char->GetActorLocation()).GetSafeNormal2D();
		const FVector Fwd = GetControlRotation().Vector().GetSafeNormal2D();
		const FVector Right = FRotationMatrix(GetControlRotation()).GetScaledAxis(EAxis::Y).GetSafeNormal2D();
		DamageDirectionAngleDeg = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(ToSource, Right), FVector::DotProduct(ToSource, Fwd)));
	}
}

FGlasslineHUDState AGlasslinePlayerController::GetHUDState() const
{
	FGlasslineHUDState State;
	const UWorld* World = GetWorld();
	const AGlasslineGameState* GS = World ? World->GetGameState<AGlasslineGameState>() : nullptr;
	const AGlasslineGameMode* GM = World ? World->GetAuthGameMode<AGlasslineGameMode>() : nullptr;

	if (GS)
	{
		State.Match = GS->GetMatchSnapshot();
		State.ScoreboardRows = GS->GetScoreboardRows();
		State.Killfeed = GS->GetKillfeed();

		const TArray<EGlasslineSiteId> Sites = GS->GetActiveObjectiveSites();
		for (EGlasslineSiteId SiteId : Sites)
		{
			FGlasslineSiteWaypoint WP;
			WP.SiteId = SiteId;
			WP.Label = (SiteId == EGlasslineSiteId::Array) ? TEXT("[B] ARRAY") : TEXT("[A] EXCHANGE");
			WP.WorldLocation = GS->GetObjectiveSiteWorldLocation(SiteId) + FVector(0.0f, 0.0f, 170.0f);
			WP.bIsActiveRelaySite = (State.Match.Phase == EGlasslineMatchPhase::RelayActive && State.Match.Objective.TargetSite == SiteId);
			State.SiteWaypoints.Add(WP);
		}
	}

	const FGlasslinePersistedSettings& Settings = UGlasslineUserSettingsLibrary::Get();
	State.bInMainMenu = (GM && GM->IsWaitingInMainMenu());
	State.bInPauseMenu = bPauseMenuOpen;
	State.bScoreboardOpen = bScoreboardHeld;
	State.bLoadoutPanelOpen = bLoadoutPanelOpen || (State.Match.Phase == EGlasslineMatchPhase::Preparation && !State.bInMainMenu);
	State.ActiveDifficulty = Settings.PreferredDifficulty;
	State.ActiveVideoPreset = Settings.VideoPreset;
	State.ActiveFrameRateCap = Settings.FrameRateCap;
	State.MouseSensitivity = Settings.MouseSensitivity;
	State.FieldOfView = Settings.FieldOfView;
	State.MasterVolume = Settings.MasterVolume;
	State.SelectedPrimaryWeapon = Settings.PreferredPrimaryWeapon;
	State.LocalPlayerTeam = Settings.PreferredTeam;

	State.bShowHitmarker = (HitmarkerRemaining > 0.0f);
	State.bHitmarkerHeadshot = bHitmarkerHeadshot;
	State.DamageFlashAlpha = DamageFlashAlpha;
	State.DamageDirectionAngleDeg = DamageDirectionAngleDeg;

	if (const AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		State.LocalPlayerTeam = Char->GetCombatTeam();
		State.Health = Char->GetHealth();
		State.MaxHealth = Char->GetMaxHealth();
		State.bIsSpectating = !Char->IsCombatAlive();
		State.bCarryingRelay = Char->IsCarryingRelay();
		State.SelectedPrimaryWeapon = Char->GetSelectedPrimaryWeaponId();
		State.SpectatedTeammateName = SpectatedTeammateName;

		if (const UGlasslineWeaponComponent* Weapon = Char->GetWeaponComponent())
		{
			State.ActiveWeapon = Weapon->GetAmmoState();
			State.ActiveWeaponDisplayName = Weapon->GetDefinition().DisplayName;
			State.ReloadProgress = Weapon->GetReloadProgress();
			const float PlanarSpeed = Char->GetVelocity().Size2D();
			const bool bFalling = Char->GetCharacterMovement() ? Char->GetCharacterMovement()->IsFalling() : false;
			State.CurrentSpreadDegrees = Weapon->ComputeCurrentSpreadDegrees(Char->IsADS(), PlanarSpeed, bFalling, Char->IsSprinting());
		}

		const UGlasslineWeaponComponent* OtherWep = (Char->GetActiveWeaponSlot() == EGlasslineWeaponSlot::Primary)
			? Char->GetSidearmWeaponComponent()
			: Char->GetPrimaryWeaponComponent();
		if (OtherWep)
		{
			State.SecondaryWeapon = OtherWep->GetAmmoState();
			State.SecondaryWeaponDisplayName = OtherWep->GetDefinition().DisplayName;
		}
	}

	return State;
}

void AGlasslinePlayerController::OnMoveForward(float Value)
{
	(void)Value;
}

void AGlasslinePlayerController::OnMoveRight(float Value)
{
	(void)Value;
}

void AGlasslinePlayerController::OnLookYaw(float Value)
{
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if ((GM && GM->IsWaitingInMainMenu()) || bPauseMenuOpen)
	{
		return;
	}
	AddYawInput(Value * UGlasslineUserSettingsLibrary::Get().MouseSensitivity);
}

void AGlasslinePlayerController::OnLookPitch(float Value)
{
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if ((GM && GM->IsWaitingInMainMenu()) || bPauseMenuOpen)
	{
		return;
	}
	AddPitchInput(-Value * UGlasslineUserSettingsLibrary::Get().MouseSensitivity);
}

void AGlasslinePlayerController::OnFirePressed()
{
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr;
	const bool bOverlayActive = (GM && GM->IsWaitingInMainMenu()) || bPauseMenuOpen || bLoadoutPanelOpen
		|| (GS && GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::MatchComplete);
	if (bOverlayActive)
	{
		if (AGlasslineHUD* GHud = Cast<AGlasslineHUD>(GetHUD()))
		{
			float MX = 0.0f, MY = 0.0f;
			if (GetMousePosition(MX, MY))
			{
				const EGlasslineUIAction Act = GHud->HitTestButton(MX, MY);
				if (Act != EGlasslineUIAction::None)
				{
					ExecuteUIAction(static_cast<uint8>(Act));
					return;
				}
			}
		}
		if (GM && GM->IsWaitingInMainMenu())
		{
			return;
		}
		if (bPauseMenuOpen)
		{
			return;
		}
	}

	bFiringHeld = true;
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->FireWeaponOnce();
	}
}

void AGlasslinePlayerController::OnFireReleased()
{
	bFiringHeld = false;
}

void AGlasslinePlayerController::OnADSPressed()
{
	if (bPauseMenuOpen)
	{
		return;
	}
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->BeginADS();
	}
}

void AGlasslinePlayerController::OnADSReleased()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->EndADS();
	}
}

void AGlasslinePlayerController::OnReloadPressed()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->StartWeaponReload();
	}
}

void AGlasslinePlayerController::OnSprintPressed()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->BeginSprint();
	}
}

void AGlasslinePlayerController::OnSprintReleased()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->EndSprint();
	}
}

void AGlasslinePlayerController::OnCrouchPressed()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->BeginCrouchInput();
	}
}

void AGlasslinePlayerController::OnCrouchReleased()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->EndCrouchInput();
	}
}

void AGlasslinePlayerController::OnJumpPressed()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->JumpInput();
	}
}

void AGlasslinePlayerController::OnInteractPressed()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->BeginObjectiveInteract();
	}
}

void AGlasslinePlayerController::OnInteractReleased()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->EndObjectiveInteract();
	}
}

void AGlasslinePlayerController::OnSelectPrimary()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
	}
}

void AGlasslinePlayerController::OnSelectSidearm()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);
	}
}

void AGlasslinePlayerController::OnQuickSwap()
{
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->TogglePrimarySidearmSlot();
	}
}

void AGlasslinePlayerController::OnToggleLoadout()
{
	bLoadoutPanelOpen = !bLoadoutPanelOpen;
	bShowMouseCursor = bLoadoutPanelOpen || bPauseMenuOpen;
}

void AGlasslinePlayerController::OnSelectVX79()
{
	ExecuteUIAction(static_cast<uint8>(EGlasslineUIAction::SelectVX79));
}

void AGlasslinePlayerController::OnSelectKP9()
{
	ExecuteUIAction(static_cast<uint8>(EGlasslineUIAction::SelectKP9));
}

void AGlasslinePlayerController::OnTogglePause()
{
	AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if (GM && GM->IsWaitingInMainMenu())
	{
		return;
	}
	if (bLoadoutPanelOpen)
	{
		bLoadoutPanelOpen = false;
		bShowMouseCursor = false;
		return;
	}
	bPauseMenuOpen = !bPauseMenuOpen;
	bFiringHeld = false;
	UGameplayStatics::SetGamePaused(GetWorld(), bPauseMenuOpen);
	bShowMouseCursor = bPauseMenuOpen;
	if (bPauseMenuOpen)
	{
		FInputModeGameAndUI Mode;
		SetInputMode(Mode);
	}
	else
	{
		FInputModeGameOnly Mode;
		SetInputMode(Mode);
	}
}

void AGlasslinePlayerController::OnMenuConfirm()
{
	AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if (GM && GM->IsWaitingInMainMenu())
	{
		ExecuteUIAction(static_cast<uint8>(EGlasslineUIAction::MenuDeployMatch));
		return;
	}
	if (const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr)
	{
		if (GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::MatchComplete)
		{
			ExecuteUIAction(static_cast<uint8>(EGlasslineUIAction::ResultsRematch));
		}
	}
}

void AGlasslinePlayerController::OnScoreboardPressed()
{
	bScoreboardHeld = true;
}

void AGlasslinePlayerController::OnScoreboardReleased()
{
	bScoreboardHeld = false;
}

void AGlasslinePlayerController::AdjustSettingAndSave(
	float DeltaSens,
	float DeltaFov,
	float DeltaVol,
	bool bCyclePreset,
	bool bCycleFPS,
	bool bCycleDiff,
	bool bToggleTeam,
	bool bToggleWeapon)
{
	FGlasslinePersistedSettings S = UGlasslineUserSettingsLibrary::Get();
	S.MouseSensitivity += DeltaSens;
	S.FieldOfView += DeltaFov;
	S.MasterVolume += DeltaVol;

	if (bCyclePreset)
	{
		if (S.VideoPreset == EGlasslineGraphicsPreset::CompetitiveLow)
		{
			S.VideoPreset = EGlasslineGraphicsPreset::Performance;
		}
		else if (S.VideoPreset == EGlasslineGraphicsPreset::Performance)
		{
			S.VideoPreset = EGlasslineGraphicsPreset::Visual;
		}
		else
		{
			S.VideoPreset = EGlasslineGraphicsPreset::CompetitiveLow;
		}
	}
	if (bCycleFPS)
	{
		if (FMath::IsNearlyEqual(S.FrameRateCap, 60.0f, 1.0f))
		{
			S.FrameRateCap = 120.0f;
		}
		else if (FMath::IsNearlyEqual(S.FrameRateCap, 120.0f, 1.0f))
		{
			S.FrameRateCap = 0.0f;
		}
		else
		{
			S.FrameRateCap = 60.0f;
		}
	}
	if (bCycleDiff)
	{
		if (S.PreferredDifficulty == EGlasslineDifficultyPreset::Recruit)
		{
			S.PreferredDifficulty = EGlasslineDifficultyPreset::Standard;
		}
		else if (S.PreferredDifficulty == EGlasslineDifficultyPreset::Standard)
		{
			S.PreferredDifficulty = EGlasslineDifficultyPreset::Veteran;
		}
		else
		{
			S.PreferredDifficulty = EGlasslineDifficultyPreset::Recruit;
		}
		if (AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr)
		{
			GM->SetMatchDifficulty(S.PreferredDifficulty);
		}
	}
	if (bToggleTeam)
	{
		S.PreferredTeam = (S.PreferredTeam == EGlasslineTeam::Runners) ? EGlasslineTeam::Wardens : EGlasslineTeam::Runners;
	}
	if (bToggleWeapon)
	{
		S.PreferredPrimaryWeapon = (S.PreferredPrimaryWeapon == EGlasslineWeaponId::VX79_Kestrel)
			? EGlasslineWeaponId::KP9_Viper
			: EGlasslineWeaponId::VX79_Kestrel;
	}

	UGlasslineUserSettingsLibrary::SetAndSave(S, true, true);
}

void AGlasslinePlayerController::ExecuteUIAction(uint8 RawAction)
{
	const EGlasslineUIAction Action = static_cast<EGlasslineUIAction>(RawAction);
	AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	const FGlasslinePersistedSettings& S = UGlasslineUserSettingsLibrary::Get();

	switch (Action)
	{
	case EGlasslineUIAction::MenuDeployMatch:
		if (GM)
		{
			bPauseMenuOpen = false;
			bLoadoutPanelOpen = false;
			UGameplayStatics::SetGamePaused(GetWorld(), false);
			GM->DeployMatchFromMenu(S.PreferredTeam, S.PreferredDifficulty, S.PreferredPrimaryWeapon);
		}
		break;
	case EGlasslineUIAction::MenuToggleTeam:
		AdjustSettingAndSave(0.0f, 0.0f, 0.0f, false, false, false, true, false);
		break;
	case EGlasslineUIAction::MenuCycleDifficulty:
		AdjustSettingAndSave(0.0f, 0.0f, 0.0f, false, false, true, false, false);
		break;
	case EGlasslineUIAction::MenuCyclePreset:
		AdjustSettingAndSave(0.0f, 0.0f, 0.0f, true, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuCycleFPSCap:
		AdjustSettingAndSave(0.0f, 0.0f, 0.0f, false, true, false, false, false);
		break;
	case EGlasslineUIAction::MenuTogglePrimaryWeapon:
		AdjustSettingAndSave(0.0f, 0.0f, 0.0f, false, false, false, false, true);
		break;
	case EGlasslineUIAction::MenuSensDown:
		AdjustSettingAndSave(-0.10f, 0.0f, 0.0f, false, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuSensUp:
		AdjustSettingAndSave(+0.10f, 0.0f, 0.0f, false, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuFovDown:
		AdjustSettingAndSave(0.0f, -5.0f, 0.0f, false, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuFovUp:
		AdjustSettingAndSave(0.0f, +5.0f, 0.0f, false, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuVolDown:
		AdjustSettingAndSave(0.0f, 0.0f, -0.10f, false, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuVolUp:
		AdjustSettingAndSave(0.0f, 0.0f, +0.10f, false, false, false, false, false);
		break;
	case EGlasslineUIAction::MenuQuitGame:
		FPlatformMisc::RequestExit(false);
		break;
	case EGlasslineUIAction::PauseResume:
		bPauseMenuOpen = false;
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		bShowMouseCursor = false;
		{
			FInputModeGameOnly Mode;
			SetInputMode(Mode);
		}
		break;
	case EGlasslineUIAction::PauseRestartMatch:
		bPauseMenuOpen = false;
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		bShowMouseCursor = false;
		{
			FInputModeGameOnly Mode;
			SetInputMode(Mode);
		}
		if (GM)
		{
			GM->RestartFullMatch();
		}
		break;
	case EGlasslineUIAction::PauseMainMenu:
		bPauseMenuOpen = false;
		if (GM)
		{
			GM->ReturnToMainMenu();
		}
		break;
	case EGlasslineUIAction::SelectVX79:
		{
			FGlasslinePersistedSettings Updated = UGlasslineUserSettingsLibrary::Get();
			Updated.PreferredPrimaryWeapon = EGlasslineWeaponId::VX79_Kestrel;
			UGlasslineUserSettingsLibrary::SetAndSave(Updated, false, true);
			if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
			{
				Char->SetSelectedPrimaryWeapon(EGlasslineWeaponId::VX79_Kestrel);
				Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
			}
			bLoadoutPanelOpen = false;
		}
		break;
	case EGlasslineUIAction::SelectKP9:
		{
			FGlasslinePersistedSettings Updated = UGlasslineUserSettingsLibrary::Get();
			Updated.PreferredPrimaryWeapon = EGlasslineWeaponId::KP9_Viper;
			UGlasslineUserSettingsLibrary::SetAndSave(Updated, false, true);
			if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
			{
				Char->SetSelectedPrimaryWeapon(EGlasslineWeaponId::KP9_Viper);
				Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
			}
			bLoadoutPanelOpen = false;
		}
		break;
	case EGlasslineUIAction::ResultsRematch:
		bPauseMenuOpen = false;
		bShowMouseCursor = false;
		if (GM)
		{
			GM->RestartFullMatch();
		}
		break;
	default:
		break;
	}
}

void AGlasslinePlayerController::UpdateSpectatorTarget()
{
	AGlasslineCharacter* OwnedChar = OwnedCombatCharacter.Get();
	UWorld* World = GetWorld();
	if (!OwnedChar || !World)
	{
		return;
	}

	AActor* CurrentTarget = GetViewTarget();
	if (const AGlasslineCharacter* TargetChar = Cast<AGlasslineCharacter>(CurrentTarget))
	{
		if (TargetChar != OwnedChar && TargetChar->IsCombatAlive() && TargetChar->GetCombatTeam() == OwnedChar->GetCombatTeam())
		{
			return;
		}
	}

	for (TActorIterator<AGlasslineCharacter> It(World); It; ++It)
	{
		AGlasslineCharacter* Candidate = *It;
		if (Candidate && Candidate != OwnedChar && Candidate->IsCombatAlive() && Candidate->GetCombatTeam() == OwnedChar->GetCombatTeam())
		{
			SetViewTarget(Candidate);
			SpectatedTeammateName = Candidate->GetCombatDisplayName();
			return;
		}
	}
}
