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
#include "UObject/Class.h"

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
	InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &AGlasslinePlayerController::OnNextArena).bExecuteWhenPaused = true;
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
	const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr;
	const bool bMatchComplete = GS && GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::MatchComplete;
	const bool bResultsVisible = bMatchComplete && !bPauseMenuOpen;
	if (bResultsVisible && (bLoadoutPanelOpen || !bShowMouseCursor))
	{
		bLoadoutPanelOpen = false;
		bFiringHeld = false;
		bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}

	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		if (AllowsCombatInput())
		{
			const float Fwd = (IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);
			const float Right = (IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
			Char->MoveForwardInput(Fwd);
			Char->MoveRightInput(Right);
			if (bFiringHeld)
			{
				Char->FireWeaponOnce();
			}
		}
		else if (!Char->IsCombatAlive() && (!GM || !GM->IsWaitingInMainMenu()) && !bPauseMenuOpen)
		{
			if (bLoadoutPanelOpen)
			{
				SetLoadoutOpen(false);
			}
			UpdateSpectatorTarget();
		}
	}

	PublishHUDChanges();
}

void AGlasslinePlayerController::PublishHUDChanges()
{
	if (!HUDStateChangedDelegate.IsBound())
	{
		LastPublishedHUD.Reset();
		return;
	}

	FGlasslineHUDState State = GetHUDState();
	State.Match.PhaseTimeRemaining = FMath::CeilToFloat(State.Match.PhaseTimeRemaining);
	State.Match.Objective.RelayTimeRemaining = FMath::CeilToFloat(State.Match.Objective.RelayTimeRemaining);
	State.Match.Objective.InteractionProgress = FMath::RoundToFloat(State.Match.Objective.InteractionProgress * 100.0f) * 0.01f;
	State.ReloadProgress = FMath::RoundToFloat(State.ReloadProgress * 100.0f) * 0.01f;
	State.CurrentSpreadDegrees = FMath::RoundToFloat(State.CurrentSpreadDegrees * 10.0f) * 0.1f;
	State.DamageFlashAlpha = FMath::RoundToFloat(State.DamageFlashAlpha * 10.0f) * 0.1f;
	for (FGlasslineKillfeedEntry& Entry : State.Killfeed)
	{
		Entry.TimeRemaining = FMath::CeilToFloat(Entry.TimeRemaining);
	}
	if (!LastPublishedHUD.IsSet()
		|| !FGlasslineHUDState::StaticStruct()->CompareScriptStruct(&LastPublishedHUD.GetValue(), &State, 0))
	{
		LastPublishedHUD = State;
		HUDStateChangedDelegate.Broadcast(State);
	}
}

bool AGlasslinePlayerController::AllowsCombatInput() const
{
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	const AGlasslineCharacter* Char = OwnedCombatCharacter.Get();
	return !bLoadoutPanelOpen && !bPauseMenuOpen && (!GM || !GM->IsWaitingInMainMenu()) && Char && Char->IsCombatAlive();
}

void AGlasslinePlayerController::AssignRoundCharacter(AGlasslineCharacter* InCharacter)
{
	OwnedCombatCharacter = InCharacter;
	SpectatedTeammateName.Empty();
	bFiringHeld = false;
	SetLoadoutOpen(false);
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
	DamageFlashAlpha = 0.72f;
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
		State.ActiveArena = GS->GetArena();
		State.ScoreboardRows = GS->GetScoreboardRows();
		State.Killfeed = GS->GetKillfeed();

		const TArray<EGlasslineSiteId> Sites = GS->GetActiveObjectiveSites();
		for (EGlasslineSiteId SiteId : Sites)
		{
			FGlasslineSiteWaypoint WP;
			WP.SiteId = SiteId;
			WP.Label = FString::Printf(TEXT("[%s] %s"),
				SiteId == EGlasslineSiteId::Array ? TEXT("B") : TEXT("A"),
				AGlasslineTerminalBuilder::GetArenaSiteName(State.ActiveArena, SiteId));
			WP.WorldLocation = GS->GetObjectiveSiteWorldLocation(SiteId) + FVector(0.0f, 0.0f, 170.0f);
			WP.bIsActiveRelaySite = (State.Match.Phase == EGlasslineMatchPhase::RelayActive && State.Match.Objective.TargetSite == SiteId);
			State.SiteWaypoints.Add(WP);
		}
	}

	const FGlasslinePersistedSettings& Settings = UGlasslineUserSettingsLibrary::Get();
	State.bInMainMenu = (GM && GM->IsWaitingInMainMenu());
	State.bInPauseMenu = bPauseMenuOpen;
	State.bScoreboardOpen = bScoreboardHeld;
	State.bLoadoutPanelOpen = bLoadoutPanelOpen;
	State.SelectedArena = Settings.PreferredArena;
	State.SelectedSidearm = Settings.PreferredSidearm;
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
		State.LocalPlayerTeam = State.bInMainMenu ? Settings.PreferredTeam : Char->GetCombatTeam();
		State.Health = Char->GetHealth();
		State.MaxHealth = Char->GetMaxHealth();
		State.bIsSpectating = !Char->IsCombatAlive();
		State.bCarryingRelay = Char->IsCarryingRelay();
		State.SelectedPrimaryWeapon = State.bInMainMenu ? Settings.PreferredPrimaryWeapon : Char->GetSelectedPrimaryWeaponId();
		State.SpectatedTeammateName = SpectatedTeammateName;

		if (const UGlasslineWeaponComponent* Weapon = Char->GetWeaponComponent())
		{
			State.bSniperScope = Char->IsCombatAlive() && Char->IsADS() && Weapon->GetDefinition().WeaponClass == EGlasslineWeaponClass::Sniper;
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
	if ((GM && GM->IsWaitingInMainMenu()) || bPauseMenuOpen || bLoadoutPanelOpen)
	{
		return;
	}
	AddYawInput(Value * UGlasslineUserSettingsLibrary::Get().MouseSensitivity);
}

void AGlasslinePlayerController::OnLookPitch(float Value)
{
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if ((GM && GM->IsWaitingInMainMenu()) || bPauseMenuOpen || bLoadoutPanelOpen)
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
				const FGlasslineUIButtonRect Button = GHud->HitTestButton(MX, MY);
				if (Button.Action != EGlasslineUIAction::None)
				{
					ExecuteUIAction(static_cast<uint8>(Button.Action), Button.WeaponId);
				}
			}
		}
		return;
	}
	if (AllowsCombatInput())
	{
		if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
		{
			const UGlasslineWeaponComponent* Weapon = Char->GetWeaponComponent();
			bFiringHeld = Weapon && Weapon->GetDefinition().bAutomatic;
			Char->FireWeaponOnce();
		}
	}
}

void AGlasslinePlayerController::OnFireReleased()
{
	bFiringHeld = false;
}

void AGlasslinePlayerController::OnADSPressed()
{
	if (!AllowsCombatInput())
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
	if (!AllowsCombatInput())
	{
		return;
	}
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->StartWeaponReload();
	}
}

void AGlasslinePlayerController::OnSprintPressed()
{
	if (!AllowsCombatInput())
	{
		return;
	}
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
	if (!AllowsCombatInput())
	{
		return;
	}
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
	if (!AllowsCombatInput())
	{
		return;
	}
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->JumpInput();
	}
}

void AGlasslinePlayerController::OnInteractPressed()
{
	if (!AllowsCombatInput())
	{
		return;
	}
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
	if (!AllowsCombatInput())
	{
		return;
	}
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Primary);
	}
}

void AGlasslinePlayerController::OnSelectSidearm()
{
	if (!AllowsCombatInput())
	{
		return;
	}
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->RequestWeaponSwapSlot(EGlasslineWeaponSlot::Sidearm);
	}
}

void AGlasslinePlayerController::OnQuickSwap()
{
	if (!AllowsCombatInput())
	{
		return;
	}
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		Char->TogglePrimarySidearmSlot();
	}
}

void AGlasslinePlayerController::SetLoadoutOpen(bool bOpen)
{
	bLoadoutPanelOpen = bOpen;
	bFiringHeld = false;
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr;
	const bool bResultsOpen = GS && GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::MatchComplete;
	bShowMouseCursor = bOpen || bPauseMenuOpen || bResultsOpen || (GM && GM->IsWaitingInMainMenu());
	if (bShowMouseCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		FInputModeGameOnly Mode;
		SetInputMode(Mode);
	}
}

void AGlasslinePlayerController::OnToggleLoadout()
{
	const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr;
	if (bLoadoutPanelOpen || (AllowsCombatInput() && GS
		&& GS->GetMatchSnapshot().Phase != EGlasslineMatchPhase::MatchComplete))
	{
		const bool bOpening = !bLoadoutPanelOpen;
		if (bOpening)
		{
			if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
			{
				Char->EndADS();
				Char->EndSprint();
				Char->EndObjectiveInteract();
			}
		}
		SetLoadoutOpen(bOpening);
	}
}

void AGlasslinePlayerController::SelectLoadoutWeapon(EGlasslineWeaponId WeaponId)
{
	const FGlasslineWeaponDefinition* Definition = FGlasslineWeaponDefinition::Find(WeaponId);
	AGlasslineCharacter* Character = OwnedCombatCharacter.Get();
	const AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr;
	if (!Definition || !Character || !Character->IsCombatAlive() || !GS || bPauseMenuOpen
		|| (GM && GM->IsWaitingInMainMenu()) || GS->GetMatchSnapshot().Phase == EGlasslineMatchPhase::MatchComplete)
	{
		return;
	}

	const UGlasslineWeaponComponent* ActiveWeapon = Character->GetWeaponComponent();
	if (ActiveWeapon && ActiveWeapon->GetDefinition().WeaponEnumId != WeaponId)
	{
		Character->CancelWeaponReload();
	}
	FGlasslinePersistedSettings Settings = UGlasslineUserSettingsLibrary::Get();
	if (Definition->Slot == EGlasslineWeaponSlot::Sidearm)
	{
		Settings.PreferredSidearm = WeaponId;
		Character->SetSelectedSidearm(WeaponId);
	}
	else
	{
		Settings.PreferredPrimaryWeapon = WeaponId;
		Character->SetSelectedPrimaryWeapon(WeaponId);
	}
	Character->RequestWeaponSwapSlot(Definition->Slot);
	UGlasslineUserSettingsLibrary::SetAndSave(Settings, false, true);
	SetLoadoutOpen(false);
}

void AGlasslinePlayerController::OnSelectVX79()
{
	SelectLoadoutWeapon(EGlasslineWeaponId::VX79_Kestrel);
}

void AGlasslinePlayerController::OnSelectKP9()
{
	SelectLoadoutWeapon(EGlasslineWeaponId::KP9_Viper);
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
		SetLoadoutOpen(false);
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

void AGlasslinePlayerController::OnNextArena()
{
	const auto* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if (!GM || (!GM->IsWaitingInMainMenu() && !bPauseMenuOpen)) { return; }
	auto Settings = UGlasslineUserSettingsLibrary::Get();
	Settings.PreferredArena = AGlasslineTerminalBuilder::GetNextArena(Settings.PreferredArena);
	UGlasslineUserSettingsLibrary::SetAndSave(Settings,false,true);
}

void AGlasslinePlayerController::OnMenuConfirm()
{
	AGlasslineGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGlasslineGameMode>() : nullptr;
	if (GM && (GM->IsWaitingInMainMenu() || bPauseMenuOpen))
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
		else if (S.VideoPreset == EGlasslineGraphicsPreset::Visual)
		{
			S.VideoPreset = EGlasslineGraphicsPreset::VisualUltra;
		}
		else
		{
			S.VideoPreset = EGlasslineGraphicsPreset::CompetitiveLow;
		}
		S.FrameRateCap = (S.VideoPreset == EGlasslineGraphicsPreset::Visual
			|| S.VideoPreset == EGlasslineGraphicsPreset::VisualUltra) ? 60.0f : 120.0f;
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
		const auto& Armory = FGlasslineWeaponDefinition::GetArmory();
		const int32 Current = Armory.IndexOfByPredicate([&S](const FGlasslineWeaponDefinition& Weapon)
		{
			return Weapon.WeaponEnumId == S.PreferredPrimaryWeapon;
		});
		for (int32 Offset = 1; Offset <= Armory.Num(); ++Offset)
		{
			const auto& Next = Armory[(Current + Offset) % Armory.Num()];
			if (Next.Slot == EGlasslineWeaponSlot::Primary)
			{
				S.PreferredPrimaryWeapon = Next.WeaponEnumId;
				break;
			}
		}
	}

	UGlasslineUserSettingsLibrary::SetAndSave(S, bCyclePreset || bCycleFPS, true);
}

void AGlasslinePlayerController::ExecuteUIAction(uint8 RawAction, EGlasslineWeaponId WeaponId)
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
	case EGlasslineUIAction::SelectWeapon:
		SelectLoadoutWeapon(WeaponId);
		break;
	case EGlasslineUIAction::SelectTerminal:
	case EGlasslineUIAction::SelectFreightYard:
	case EGlasslineUIAction::SelectCoolingWorks:
	case EGlasslineUIAction::SelectSunbreakDistrict:
		if (GM && (GM->IsWaitingInMainMenu() || bPauseMenuOpen))
		{
			FGlasslinePersistedSettings Updated = S;
			switch (Action)
			{
			case EGlasslineUIAction::SelectFreightYard: Updated.PreferredArena = EGlasslineArena::FreightYard; break;
			case EGlasslineUIAction::SelectCoolingWorks: Updated.PreferredArena = EGlasslineArena::CoolingWorks; break;
			case EGlasslineUIAction::SelectSunbreakDistrict: Updated.PreferredArena = EGlasslineArena::SunbreakDistrict; break;
			default: Updated.PreferredArena = EGlasslineArena::Terminal; break;
			}
			UGlasslineUserSettingsLibrary::SetAndSave(Updated, false, true);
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
