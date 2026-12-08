#include "Combat/GlasslineCharacter.h"

#include "Camera/CameraComponent.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "UObject/ConstructorHelpers.h"

AGlasslineCharacter::AGlasslineCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(34.0f, 88.0f);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->MaxWalkSpeed = 540.0f;
	MoveComp->MaxWalkSpeedCrouched = 300.0f;
	MoveComp->MaxAcceleration = 3200.0f;
	MoveComp->BrakingDecelerationWalking = 2800.0f;
	MoveComp->GroundFriction = 10.0f;
	MoveComp->JumpZVelocity = 420.0f;
	MoveComp->AirControl = 0.45f;
	MoveComp->NavAgentProps.bCanCrouch = true;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(Capsule);
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->FieldOfView = 90.0f;

	BodyVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyVisualMesh"));
	BodyVisualMesh->SetupAttachment(Capsule);
	BodyVisualMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -18.0f));
	BodyVisualMesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 1.15f));
	BodyVisualMesh->SetOwnerNoSee(true);
	BodyVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadVisualMesh"));
	HeadVisualMesh->SetupAttachment(Capsule);
	HeadVisualMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 62.0f));
	HeadVisualMesh->SetRelativeScale3D(FVector(0.34f, 0.34f, 0.38f));
	HeadVisualMesh->SetOwnerNoSee(true);
	HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadVisualMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadVisualMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	FirstPersonWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonWeaponMesh"));
	FirstPersonWeaponMesh->SetupAttachment(FirstPersonCamera);
	FirstPersonWeaponMesh->SetRelativeLocation(FVector(42.0f, 16.0f, -14.0f));
	FirstPersonWeaponMesh->SetRelativeScale3D(FVector(0.58f, 0.06f, 0.09f));
	FirstPersonWeaponMesh->SetOnlyOwnerSee(true);
	FirstPersonWeaponMesh->SetCastShadow(false);
	FirstPersonWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		BodyVisualMesh->SetStaticMesh(CylinderMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		HeadVisualMesh->SetStaticMesh(SphereMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		FirstPersonWeaponMesh->SetStaticMesh(CubeMesh.Object);
	}

	WeaponComponent = CreateDefaultSubobject<UGlasslineWeaponComponent>(TEXT("WeaponComponent"));
}

void AGlasslineCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateFirstPersonWeaponTransform(DeltaSeconds);
}

FGlasslineDamageResult AGlasslineCharacter::ApplyGlasslineDamage(const FGlasslineDamageSpec& Spec)
{
	FGlasslineDamageResult Result;
	if (!bAlive)
	{
		return Result;
	}

	if (Spec.InstigatorTeam != EGlasslineTeam::None && Spec.InstigatorTeam == Team)
	{
		Result.bRejectedFriendlyFire = true;
		Result.RemainingHealth = Health;
		return Result;
	}

	const float Damage = FMath::Max(0.0f, Spec.BaseDamage);
	Health = FMath::Max(0.0f, Health - Damage);
	Result.AppliedDamage = Damage;
	Result.RemainingHealth = Health;

	if (Health <= 0.0f)
	{
		bAlive = false;
		Result.bEliminated = true;
		bIsADS = false;
		bIsSprinting = false;
		EndObjectiveInteract();
		if (WeaponComponent)
		{
			WeaponComponent->CancelReload();
		}

		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BodyVisualMesh->SetVisibility(false, true);
		HeadVisualMesh->SetVisibility(false, true);
		FirstPersonWeaponMesh->SetVisibility(false, true);

		if (UWorld* World = GetWorld())
		{
			if (AGlasslineGameMode* GM = World->GetAuthGameMode<AGlasslineGameMode>())
			{
				GM->NotifyCharacterEliminated(this);
			}
		}
	}

	return Result;
}

void AGlasslineCharacter::ResetCharacterForRound(
	EGlasslineTeam InTeam,
	const FTransform& SpawnTransform,
	bool bInCarryingRelay,
	const FString& InDisplayName)
{
	Team = InTeam;
	Health = MaxHealth;
	bAlive = true;
	bCarryingRelay = bInCarryingRelay;
	bIsADS = false;
	bIsSprinting = false;
	bWantsInteract = false;
	ActiveSlot = EGlasslineWeaponSlot::Primary;
	DisplayName = InDisplayName;
	ActiveInteractSite.Reset();

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->SetMovementMode(MOVE_Walking);
		MoveComp->MaxWalkSpeed = 540.0f;
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BodyVisualMesh->SetVisibility(true, true);
	HeadVisualMesh->SetVisibility(true, true);
	FirstPersonWeaponMesh->SetVisibility(true, true);

	SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Ctrl = GetController())
	{
		Ctrl->SetControlRotation(SpawnTransform.GetRotation().Rotator());
	}

	if (WeaponComponent)
	{
		WeaponComponent->ResetForRound();
	}

	UpdateTeamAppearance();
}

bool AGlasslineCharacter::CanActInCurrentPhase() const
{
	if (!bAlive)
	{
		return false;
	}
	if (const UWorld* World = GetWorld())
	{
		if (const AGlasslineGameState* GS = World->GetGameState<AGlasslineGameState>())
		{
			const EGlasslineMatchPhase Phase = GS->GetMatchSnapshot().Phase;
			return Phase == EGlasslineMatchPhase::Live || Phase == EGlasslineMatchPhase::RelayActive;
		}
	}
	return true;
}

void AGlasslineCharacter::GetAimViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	if (IsPlayerControlled() && FirstPersonCamera)
	{
		OutLocation = FirstPersonCamera->GetComponentLocation();
	}
	else
	{
		OutLocation = GetActorLocation() + FVector(0.0f, 0.0f, 64.0f);
	}

	OutRotation = GetController() ? GetController()->GetControlRotation() : GetActorRotation();
}

bool AGlasslineCharacter::FireWeaponOnce(FRandomStream* OptionalRng, FHitResult* OutHit)
{
	if (!WeaponComponent || !CanActInCurrentPhase())
	{
		return false;
	}

	FVector AimLoc;
	FRotator AimRot;
	GetAimViewPoint(AimLoc, AimRot);

	const float PlanarSpeed = GetVelocity().Size2D();
	const bool bFalling = GetCharacterMovement() ? GetCharacterMovement()->IsFalling() : false;

	return WeaponComponent->FireShot(
		AimLoc,
		AimRot,
		bIsADS,
		PlanarSpeed,
		bFalling,
		bIsSprinting,
		OptionalRng,
		OutHit);
}

bool AGlasslineCharacter::StartWeaponReload()
{
	if (!bAlive || !WeaponComponent)
	{
		return false;
	}
	bIsSprinting = false;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 540.0f;
	}
	return WeaponComponent->StartReload();
}

void AGlasslineCharacter::CancelWeaponReload()
{
	if (WeaponComponent)
	{
		WeaponComponent->CancelReload();
	}
}

void AGlasslineCharacter::BeginADS()
{
	if (bAlive)
	{
		bIsADS = true;
		bIsSprinting = false;
		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->MaxWalkSpeed = 380.0f;
		}
	}
}

void AGlasslineCharacter::EndADS()
{
	bIsADS = false;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = bIsSprinting ? 720.0f : 540.0f;
	}
}

void AGlasslineCharacter::BeginSprint()
{
	if (!bAlive)
	{
		return;
	}
	bIsSprinting = true;
	bIsADS = false;
	CancelWeaponReload();
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 720.0f;
	}
}

void AGlasslineCharacter::EndSprint()
{
	bIsSprinting = false;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = bIsADS ? 380.0f : 540.0f;
	}
}

void AGlasslineCharacter::RequestWeaponSwapSlot(EGlasslineWeaponSlot NewSlot)
{
	if (NewSlot == ActiveSlot)
	{
		return;
	}
	CancelWeaponReload();
	ActiveSlot = NewSlot;
}

void AGlasslineCharacter::BeginObjectiveInteract()
{
	if (!CanActInCurrentPhase())
	{
		return;
	}

	bWantsInteract = true;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	AGlasslineRelaySite* BestSite = nullptr;
	float BestDistSq = FMath::Square(320.0f);
	for (TActorIterator<AGlasslineRelaySite> It(World); It; ++It)
	{
		AGlasslineRelaySite* Site = *It;
		if (!Site)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(GetActorLocation(), Site->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			BestSite = Site;
		}
	}

	if (BestSite && BestSite->BeginObjectiveInteraction(this, Team))
	{
		ActiveInteractSite = BestSite;
	}
}

void AGlasslineCharacter::EndObjectiveInteract()
{
	bWantsInteract = false;
	if (AGlasslineRelaySite* Site = ActiveInteractSite.Get())
	{
		Site->CancelObjectiveInteraction(this);
	}
	ActiveInteractSite.Reset();
}

void AGlasslineCharacter::MoveForwardInput(float Value)
{
	if (!CanActInCurrentPhase() || FMath::IsNearlyZero(Value))
	{
		return;
	}
	const FRotator YawRot(0.0f, GetControlRotation().Yaw, 0.0f);
	AddMovementInput(YawRot.Vector(), Value);
}

void AGlasslineCharacter::MoveRightInput(float Value)
{
	if (!CanActInCurrentPhase() || FMath::IsNearlyZero(Value))
	{
		return;
	}
	const FRotator YawRot(0.0f, GetControlRotation().Yaw, 0.0f);
	AddMovementInput(FRotationMatrix(YawRot).GetScaledAxis(EAxis::Y), Value);
}

void AGlasslineCharacter::BeginCrouchInput()
{
	if (CanActInCurrentPhase())
	{
		EndSprint();
		Crouch();
	}
}

void AGlasslineCharacter::EndCrouchInput()
{
	UnCrouch();
}

void AGlasslineCharacter::JumpInput()
{
	if (CanActInCurrentPhase())
	{
		Jump();
	}
}

void AGlasslineCharacter::UpdateTeamAppearance()
{
	// Runners: cool cyan-slate silhouette; Wardens: warm amber-steel silhouette
	const FLinearColor TeamColor = (Team == EGlasslineTeam::Runners)
		? FLinearColor(0.08f, 0.68f, 0.88f, 1.0f)
		: FLinearColor(0.90f, 0.48f, 0.12f, 1.0f);

	if (!BodyMID && BodyVisualMesh)
	{
		if (UMaterialInterface* BaseMat = BodyVisualMesh->GetMaterial(0))
		{
			BodyMID = UMaterialInstanceDynamic::Create(BaseMat, this);
			BodyVisualMesh->SetMaterial(0, BodyMID);
		}
	}
	if (BodyMID)
	{
		BodyMID->SetVectorParameterValue(TEXT("Color"), TeamColor);
	}

	if (!HeadMID && HeadVisualMesh)
	{
		if (UMaterialInterface* HeadBaseMat = HeadVisualMesh->GetMaterial(0))
		{
			HeadMID = UMaterialInstanceDynamic::Create(HeadBaseMat, this);
			HeadVisualMesh->SetMaterial(0, HeadMID);
		}
	}
	if (HeadMID)
	{
		HeadMID->SetVectorParameterValue(TEXT("Color"), TeamColor * 1.15f);
	}
}

void AGlasslineCharacter::UpdateFirstPersonWeaponTransform(float DeltaSeconds)
{
	if (!FirstPersonCamera || !FirstPersonWeaponMesh)
	{
		return;
	}

	const float TargetFOV = (WeaponComponent && bIsADS)
		? WeaponComponent->GetDefinition().ADSFOV
		: (WeaponComponent ? WeaponComponent->GetDefinition().HipFOV : 90.0f);
	FirstPersonCamera->SetFieldOfView(FMath::FInterpTo(FirstPersonCamera->FieldOfView, TargetFOV, DeltaSeconds, 14.0f));

	const FVector2D Recoil = WeaponComponent ? WeaponComponent->GetRecoilOffset() : FVector2D::ZeroVector;
	const FVector TargetLoc = bIsADS
		? FVector(38.0f, 0.0f, -10.0f)
		: FVector(42.0f, 16.0f, -14.0f);
	const FVector RecoilShift(-Recoil.Y * 0.65f, 0.0f, Recoil.Y * 0.25f);
	const FVector CurrentLoc = FirstPersonWeaponMesh->GetRelativeLocation();
	FirstPersonWeaponMesh->SetRelativeLocation(FMath::VInterpTo(CurrentLoc, TargetLoc + RecoilShift, DeltaSeconds, 18.0f));
}
