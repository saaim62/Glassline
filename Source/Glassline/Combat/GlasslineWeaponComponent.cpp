#include "Combat/GlasslineWeaponComponent.h"

#include "Combat/GlasslineCharacter.h"
#include "Contracts/GlasslineCombatContract.h"
#include "Engine/World.h"
#include "Match/GlasslineGameState.h"

UGlasslineWeaponComponent::UGlasslineWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	WeaponDef = FGlasslineWeaponDefinition::MakeVX79KestrelRifle();
	MagazineAmmo = WeaponDef.MagazineCapacity;
	ReserveAmmo = WeaponDef.InitialReserveAmmo;
}

void UGlasslineWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (CooldownRemaining > 0.0f)
	{
		CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - DeltaTime);
	}

	if (bIsReloading)
	{
		ReloadElapsed += DeltaTime;
		if (ReloadElapsed >= WeaponDef.ReloadDurationSeconds)
		{
			CommitReload();
		}
	}

	// Smoothly recover recoil kick when not firing
	CurrentRecoilOffset.X = FMath::FInterpTo(CurrentRecoilOffset.X, 0.0f, DeltaTime, WeaponDef.RecoilRecoveryRate);
	CurrentRecoilOffset.Y = FMath::FInterpTo(CurrentRecoilOffset.Y, 0.0f, DeltaTime, WeaponDef.RecoilRecoveryRate);
	if (CooldownRemaining <= 0.0f && CurrentRecoilOffset.SizeSquared() < 0.0025f)
	{
		ConsecutiveShots = 0;
	}
}

void UGlasslineWeaponComponent::ConfigureWeapon(const FGlasslineWeaponDefinition& InDef)
{
	CancelReload();
	WeaponDef = InDef;
	ResetForRound();
}

void UGlasslineWeaponComponent::ResetForRound()
{
	bIsReloading = false;
	ReloadElapsed = 0.0f;
	CooldownRemaining = 0.0f;
	ConsecutiveShots = 0;
	CurrentRecoilOffset = FVector2D::ZeroVector;
	bLastTriggerDryFired = false;
	MagazineAmmo = WeaponDef.MagazineCapacity;
	ReserveAmmo = WeaponDef.InitialReserveAmmo;
}

float UGlasslineWeaponComponent::ComputeCurrentSpreadDegrees(bool bIsADS, float PlanarSpeed, bool bIsFalling, bool bIsSprinting) const
{
	float SpreadDeg = bIsADS ? WeaponDef.ADSSpreadDegrees : WeaponDef.HipSpreadDegrees;
	if (bIsFalling || bIsSprinting)
	{
		SpreadDeg += WeaponDef.SprintOrAirSpreadDegrees;
	}
	else if (PlanarSpeed > 180.0f)
	{
		SpreadDeg += WeaponDef.StrafeSpreadBonusDegrees * (bIsADS ? 0.45f : 1.0f);
	}
	SpreadDeg += FMath::Min(1.8f, static_cast<float>(FMath::Max(0, ConsecutiveShots)) * 0.14f);
	return SpreadDeg;
}

bool UGlasslineWeaponComponent::FireShot(
	const FVector& MuzzleLocation,
	const FRotator& AimRotation,
	bool bIsADS,
	float PlanarSpeed,
	bool bIsFalling,
	bool bIsSprinting,
	FRandomStream* OptionalRng,
	FHitResult* OutHit)
{
	bLastTriggerDryFired = false;

	if (bIsReloading || CooldownRemaining > 0.0f)
	{
		return false;
	}

	if (MagazineAmmo <= 0)
	{
		bLastTriggerDryFired = true;
		return false;
	}

	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return false;
	}

	MagazineAmmo -= 1;
	CooldownRemaining = WeaponDef.FireIntervalSeconds;
	ConsecutiveShots += 1;

	// Compute spread cone for Modern Hybrid Tactical FPS feel
	float SpreadDeg = bIsADS ? WeaponDef.ADSSpreadDegrees : WeaponDef.HipSpreadDegrees;
	if (bIsFalling || bIsSprinting)
	{
		SpreadDeg += WeaponDef.SprintOrAirSpreadDegrees;
	}
	else if (PlanarSpeed > 180.0f)
	{
		SpreadDeg += WeaponDef.StrafeSpreadBonusDegrees * (bIsADS ? 0.45f : 1.0f);
	}
	SpreadDeg += FMath::Min(1.8f, static_cast<float>(ConsecutiveShots - 1) * 0.14f);

	const FRotator RecoiledAim(
		AimRotation.Pitch + CurrentRecoilOffset.Y,
		AimRotation.Yaw + CurrentRecoilOffset.X,
		AimRotation.Roll);

	const FVector AimDir = RecoiledAim.Vector();
	const float ConeRad = FMath::DegreesToRadians(SpreadDeg);
	const FVector ShotDir = OptionalRng
		? OptionalRng->VRandCone(AimDir, ConeRad)
		: FMath::VRandCone(AimDir, ConeRad);

	const FVector TraceEnd = MuzzleLocation + ShotDir * WeaponDef.MaxRangeCm;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(GlasslineWeaponTrace), true, OwnerActor);
	Params.AddIgnoredActor(OwnerActor);
	Params.bReturnPhysicalMaterial = false;

	FHitResult HitResult;
	const bool bHit = World->LineTraceSingleByChannel(HitResult, MuzzleLocation, TraceEnd, ECC_Visibility, Params);
	if (OutHit)
	{
		*OutHit = HitResult;
	}

	if (bHit && HitResult.GetActor())
	{
		if (IGlasslineDamageable* Damageable = Cast<IGlasslineDamageable>(HitResult.GetActor()))
		{
			EGlasslineTeam InstigatorTeam = EGlasslineTeam::None;
			if (const IGlasslineDamageable* InstigatorDamageable = Cast<IGlasslineDamageable>(OwnerActor))
			{
				InstigatorTeam = InstigatorDamageable->GetCombatTeam();
			}

			bool bIsHeadshot = false;
			if (const AGlasslineCharacter* VictimChar = Cast<AGlasslineCharacter>(HitResult.GetActor()))
			{
				bIsHeadshot = (HitResult.GetComponent() == VictimChar->GetHeadVisualMesh())
					|| (HitResult.ImpactPoint.Z >= VictimChar->GetActorLocation().Z + 52.0f);
			}

			FGlasslineDamageSpec Spec;
			Spec.BaseDamage = WeaponDef.BaseDamage * (bIsHeadshot ? WeaponDef.HeadshotMultiplier : 1.0f);
			Spec.bHeadshot = bIsHeadshot;
			Spec.InstigatorTeam = InstigatorTeam;
			Spec.HitLocation = HitResult.ImpactPoint;
			Spec.ShotDirection = ShotDir;
			Spec.InstigatorActor = OwnerActor;
			Spec.WeaponId = WeaponDef.WeaponId;

			Damageable->ApplyGlasslineDamage(Spec);
		}
	}

	// Deterministic rifle recoil kick (vertical climb + mild alternating horizontal sway)
	const float HorizontalSign = ((ConsecutiveShots % 4) < 2) ? 1.0f : -1.0f;
	CurrentRecoilOffset.Y = FMath::Clamp(CurrentRecoilOffset.Y + WeaponDef.VerticalRecoilKick, 0.0f, 6.5f);
	CurrentRecoilOffset.X = FMath::Clamp(
		CurrentRecoilOffset.X + HorizontalSign * WeaponDef.HorizontalRecoilKick,
		-2.5f,
		2.5f);

	// Emit gunshot sound signal for occluded AI hearing
	if (AGlasslineGameState* GS = World->GetGameState<AGlasslineGameState>())
	{
		EGlasslineTeam SourceTeam = EGlasslineTeam::None;
		if (const IGlasslineDamageable* SelfDamageable = Cast<IGlasslineDamageable>(OwnerActor))
		{
			SourceTeam = SelfDamageable->GetCombatTeam();
		}
		GS->ReportNoiseEvent(MuzzleLocation, 4200.0f, SourceTeam, FName(TEXT("Gunshot")));
	}

	return true;
}

bool UGlasslineWeaponComponent::StartReload()
{
	if (bIsReloading || MagazineAmmo >= WeaponDef.MagazineCapacity || ReserveAmmo <= 0)
	{
		return false;
	}

	bIsReloading = true;
	ReloadElapsed = 0.0f;
	return true;
}

void UGlasslineWeaponComponent::CancelReload()
{
	bIsReloading = false;
	ReloadElapsed = 0.0f;
}

void UGlasslineWeaponComponent::CommitReload()
{
	const int32 Needed = FMath::Max(0, WeaponDef.MagazineCapacity - MagazineAmmo);
	const int32 ToLoad = FMath::Min(Needed, ReserveAmmo);
	MagazineAmmo += ToLoad;
	ReserveAmmo -= ToLoad;
	bIsReloading = false;
	ReloadElapsed = 0.0f;
}

FGlasslineWeaponAmmoState UGlasslineWeaponComponent::GetAmmoState() const
{
	FGlasslineWeaponAmmoState State;
	State.WeaponId = WeaponDef.WeaponId;
	State.Slot = WeaponDef.Slot;
	State.MagazineAmmo = MagazineAmmo;
	State.MagazineCapacity = WeaponDef.MagazineCapacity;
	State.ReserveAmmo = ReserveAmmo;
	State.bReloading = bIsReloading;
	return State;
}

float UGlasslineWeaponComponent::GetReloadProgress() const
{
	if (!bIsReloading || WeaponDef.ReloadDurationSeconds <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	return FMath::Clamp(ReloadElapsed / WeaponDef.ReloadDurationSeconds, 0.0f, 1.0f);
}
