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

void UGlasslineWeaponComponent::SelectWeaponForRound(const FGlasslineWeaponDefinition& InDef)
{
	if (WeaponDef.WeaponEnumId == InDef.WeaponEnumId)
	{
		return;
	}

	CancelReload();
	StowedAmmo.Add(WeaponDef.WeaponEnumId, FStoredAmmo{ MagazineAmmo, ReserveAmmo });
	WeaponDef = InDef;
	const FStoredAmmo* SavedAmmo = StowedAmmo.Find(InDef.WeaponEnumId);
	MagazineAmmo = SavedAmmo ? SavedAmmo->Magazine : InDef.MagazineCapacity;
	ReserveAmmo = SavedAmmo ? SavedAmmo->Reserve : InDef.InitialReserveAmmo;
	ConsecutiveShots = 0;
	CurrentRecoilOffset = FVector2D::ZeroVector;
	bLastTriggerDryFired = false;
}

void UGlasslineWeaponComponent::ResetForRound()
{
	StowedAmmo.Reset();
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
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GlasslineWeaponTrace), true, OwnerActor);
	if (OutHit)
	{
		*OutHit = FHitResult();
	}

	struct FPendingHit
	{
		AActor* Target = nullptr;
		FGlasslineDamageSpec Damage;
	};
	TArray<FPendingHit, TInlineAllocator<8>> PendingHits;
	const IGlasslineDamageable* Instigator = Cast<IGlasslineDamageable>(OwnerActor);
	const EGlasslineTeam InstigatorTeam = Instigator ? Instigator->GetCombatTeam() : EGlasslineTeam::None;
	const int32 Pellets = FMath::Max(1, WeaponDef.PelletsPerShot);
	for (int32 Pellet = 0; Pellet < Pellets; ++Pellet)
	{
		const FVector ShotDir = OptionalRng
			? OptionalRng->VRandCone(AimDir, ConeRad)
			: FMath::VRandCone(AimDir, ConeRad);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, MuzzleLocation, MuzzleLocation + ShotDir * WeaponDef.MaxRangeCm, ECC_Visibility, Params))
		{
			continue;
		}
		if (OutHit && !OutHit->bBlockingHit)
		{
			*OutHit = Hit;
		}

		AActor* Target = Hit.GetActor();
		if (!Cast<IGlasslineDamageable>(Target))
		{
			continue;
		}
		FPendingHit* Pending = PendingHits.FindByPredicate([Target](const FPendingHit& Entry)
		{
			return Entry.Target == Target;
		});
		if (!Pending)
		{
			Pending = &PendingHits.AddDefaulted_GetRef();
			Pending->Target = Target;
			Pending->Damage.InstigatorTeam = InstigatorTeam;
			Pending->Damage.HitLocation = Hit.ImpactPoint;
			Pending->Damage.ShotDirection = ShotDir;
			Pending->Damage.InstigatorActor = OwnerActor;
			Pending->Damage.WeaponId = WeaponDef.WeaponId;
		}
		Pending->Damage.BaseDamage += WeaponDef.GetTraceDamage(Hit.Distance);
		if (const AGlasslineCharacter* Victim = Cast<AGlasslineCharacter>(Target))
		{
			Pending->Damage.bHeadshot |= Hit.GetComponent() == Victim->GetHeadVisualMesh();
		}
	}
	for (const FPendingHit& Pending : PendingHits)
	{
		if (IGlasslineDamageable* Damageable = Cast<IGlasslineDamageable>(Pending.Target))
		{
			Damageable->ApplyGlasslineDamage(Pending.Damage);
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
