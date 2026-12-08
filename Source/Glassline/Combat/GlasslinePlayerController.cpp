#include "Combat/GlasslinePlayerController.h"

#include "Combat/GlasslineCharacter.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "EngineUtils.h"
#include "Match/GlasslineGameState.h"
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

	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AGlasslinePlayerController::OnFirePressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AGlasslinePlayerController::OnFireReleased);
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
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AGlasslinePlayerController::OnScoreboardPressed);
	InputComponent->BindKey(EKeys::Tab, IE_Released, this, &AGlasslinePlayerController::OnScoreboardReleased);
}

void AGlasslinePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// Handle WASD directly when held via axis keys aren't mapped in DefaultInput.ini
	if (AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		if (Char->IsCombatAlive())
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
		else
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
	if (InCharacter)
	{
		if (GetPawn() != InCharacter)
		{
			Possess(InCharacter);
		}
		SetViewTarget(InCharacter);
	}
}

FGlasslineHUDState AGlasslinePlayerController::GetHUDState() const
{
	FGlasslineHUDState State;
	if (const AGlasslineGameState* GS = GetWorld() ? GetWorld()->GetGameState<AGlasslineGameState>() : nullptr)
	{
		State.Match = GS->GetMatchSnapshot();
	}

	if (const AGlasslineCharacter* Char = OwnedCombatCharacter.Get())
	{
		State.LocalPlayerTeam = Char->GetCombatTeam();
		State.Health = Char->GetHealth();
		State.MaxHealth = Char->GetMaxHealth();
		State.bIsSpectating = !Char->IsCombatAlive();
		State.SpectatedTeammateName = SpectatedTeammateName;
		if (const UGlasslineWeaponComponent* Weapon = Char->GetWeaponComponent())
		{
			State.ActiveWeapon = Weapon->GetAmmoState();
		}
	}

	return State;
}

void AGlasslinePlayerController::OnMoveForward(float Value)
{
	// Handled cleanly in PlayerTick via IsInputKeyDown to prevent W+S double-scaling
	(void)Value;
}

void AGlasslinePlayerController::OnMoveRight(float Value)
{
	(void)Value;
}

void AGlasslinePlayerController::OnLookYaw(float Value)
{
	AddYawInput(Value);
}

void AGlasslinePlayerController::OnLookPitch(float Value)
{
	AddPitchInput(-Value);
}

void AGlasslinePlayerController::OnFirePressed()
{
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

void AGlasslinePlayerController::OnScoreboardPressed()
{
	bScoreboardHeld = true;
}

void AGlasslinePlayerController::OnScoreboardReleased()
{
	bScoreboardHeld = false;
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
