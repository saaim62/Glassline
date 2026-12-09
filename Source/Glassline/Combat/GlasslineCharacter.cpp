#include "Combat/GlasslineCharacter.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Combat/GlasslinePlayerController.h"
#include "Combat/GlasslineWeaponComponent.h"
#include "Combat/GlasslineViewModel.h"
#include "ProceduralMeshComponent.h"
#include "Core/GlasslineUserSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "Match/GlasslineRelaySite.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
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
	MoveComp->bUseControllerDesiredRotation = false;
	bUseControllerRotationYaw = true;

	// Third-person character skeletal mesh (Paragon Wraith / Wraith_LunarOps)
	if (USkeletalMeshComponent* Mesh3P = GetMesh())
	{
		Mesh3P->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
		Mesh3P->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		Mesh3P->SetOwnerNoSee(true);
		Mesh3P->SetCastShadow(true);
		Mesh3P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh3P->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(Capsule);
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->FieldOfView = 90.0f;

	// Keep legacy proxy components hidden (HeadVisualMesh stays active as QueryOnly headshot collider)
	BodyVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyVisualMesh"));
	BodyVisualMesh->SetupAttachment(Capsule);
	BodyVisualMesh->SetCanEverAffectNavigation(false);
	BodyVisualMesh->SetVisibility(false);
	BodyVisualMesh->SetHiddenInGame(true);
	BodyVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyVisualMesh->SetOwnerNoSee(true);

	HeadVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadVisualMesh"));
	HeadVisualMesh->SetupAttachment(Capsule);
	HeadVisualMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 62.0f));
	HeadVisualMesh->SetRelativeScale3D(FVector(0.32f, 0.32f, 0.36f));
	HeadVisualMesh->SetOwnerNoSee(true);
	HeadVisualMesh->SetVisibility(false);
	HeadVisualMesh->SetHiddenInGame(true);
	HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadVisualMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadVisualMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	SculptedWeapon = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ArmoryViewModel"));
	SculptedWeapon->SetupAttachment(FirstPersonCamera);
	SculptedWeapon->SetRelativeLocation(FVector(31,12,-16));
	SculptedWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SculptedWeapon->SetCanEverAffectNavigation(false);
	SculptedWeapon->SetOnlyOwnerSee(true);
	SculptedWeapon->SetCastShadow(false);
	SculptedWeapon->SetVisibility(false);

	FirstPersonWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonWeaponMesh"));
	FirstPersonWeaponMesh->SetupAttachment(FirstPersonCamera);
	FirstPersonWeaponMesh->SetVisibility(false);
	FirstPersonWeaponMesh->SetHiddenInGame(true);
	FirstPersonWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		HeadVisualMesh->SetStaticMesh(SphereMesh.Object);
		BodyVisualMesh->SetStaticMesh(SphereMesh.Object);
		BodyVisualMesh->SetRelativeScale3D(FVector(.51,.67,.86));
		BodyVisualMesh->SetRelativeLocation(FVector(0,0,2));
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const bool bArm = Index < 2;
			const int Side = (Index%2 == 0) ? -1 : 1;
			UStaticMeshComponent* Limb = CreateDefaultSubobject<UStaticMeshComponent>(
				FName(*FString::Printf(TEXT("FallbackLimb%d"), Index)));
			Limb->SetupAttachment(BodyVisualMesh);
			Limb->SetAbsolute(false,false,true);
			Limb->SetRelativeLocation(bArm ? FVector(8,Side*46,4) : FVector(0,Side*18,-62));
			Limb->SetRelativeRotation(FRotator(bArm ? -32 : 0,0,0));
			Limb->SetRelativeScale3D(bArm ? FVector(.19,.20,.62) : FVector(.23,.26,.66));
			Limb->SetStaticMesh(SphereMesh.Object);
			Limb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Limb->SetCanEverAffectNavigation(false);
			Limb->SetOwnerNoSee(true);
		}
	}

	// Production First-Person Arms + Gloves + Rigged Rifle
	// Camera eye in Manny space sits around Z ~ 158 cm; positioning root at (0, 0, -158) puts arms in camera frame
	FirstPersonHandsMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonHandsMesh"));
	FirstPersonHandsMesh->SetupAttachment(FirstPersonCamera);
	FirstPersonHandsMesh->SetRelativeLocation(FVector(7.0f, 0.0f, -162.61f));
	FirstPersonHandsMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	FirstPersonHandsMesh->SetOnlyOwnerSee(true);
	FirstPersonHandsMesh->SetCastShadow(false);
	FirstPersonHandsMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonHandsMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	FirstPersonGlovesMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonGlovesMesh"));
	FirstPersonGlovesMesh->SetupAttachment(FirstPersonHandsMesh);
	FirstPersonGlovesMesh->SetOnlyOwnerSee(true);
	FirstPersonGlovesMesh->SetCastShadow(false);
	FirstPersonGlovesMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonGlovesMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	FirstPersonRifleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonRifleMesh"));
	FirstPersonRifleMesh->SetupAttachment(FirstPersonHandsMesh);
	FirstPersonRifleMesh->SetRelativeLocation(FVector(-8.66f, 2.84f, 0.83f));
	FirstPersonRifleMesh->SetRelativeRotation(FRotator(-10.45f, 167.60f, 11.11f));
	FirstPersonRifleMesh->SetOnlyOwnerSee(true);
	FirstPersonRifleMesh->SetCastShadow(false);
	FirstPersonRifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonRifleMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlashLight"));
	MuzzleFlashLight->SetupAttachment(FirstPersonCamera);
	MuzzleFlashLight->SetRelativeLocation(FVector(78.0f, 12.0f, -8.0f));
	MuzzleFlashLight->SetLightColor(FLinearColor(0.45f, 0.90f, 1.0f));
	MuzzleFlashLight->SetIntensity(0.0f);
	// Keep the flash on the muzzle instead of lighting the camera and nearby walls.
	MuzzleFlashLight->SetAttenuationRadius(45.0f);
	MuzzleFlashLight->SetIndirectLightingIntensity(0.f);
	MuzzleFlashLight->SetVolumetricScatteringIntensity(0.f);
	MuzzleFlashLight->SetCastShadows(false);


	WeaponComponent = CreateDefaultSubobject<UGlasslineWeaponComponent>(TEXT("WeaponComponent"));
	SidearmWeaponComponent = CreateDefaultSubobject<UGlasslineWeaponComponent>(TEXT("SidearmWeaponComponent"));
	if (SidearmWeaponComponent)
	{
		SidearmWeaponComponent->ConfigureWeapon(FGlasslineWeaponDefinition::MakeS4TalonSidearm());
	}
}

void AGlasslineCharacter::BeginPlay()
{
	Super::BeginPlay();
	EnsureVisualAndAudioAssetsLoaded();
	UpdateTeamAppearance();
}

void AGlasslineCharacter::EnsureVisualAndAudioAssetsLoaded()
{
	if (bAssetsInitialized)
	{
		return;
	}
	bAssetsInitialized = true;

	RunnerBodyMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Meshes/Wraith.Wraith"));
	WardenBodyMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Skins/LunarOps/Meshes/Wraith_LunarOps.Wraith_LunarOps"));
	if (!WardenBodyMeshAsset)
	{
		WardenBodyMeshAsset = RunnerBodyMeshAsset;
	}

	FPHandsMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Hands/Male/SKM_FirstPersonHand_Male.SKM_FirstPersonHand_Male"));
	FPGlovesMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Hands/Male/SKM_GlovesFull_Male.SKM_GlovesFull_Male"));
	FPRifleMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_VX79_CyberRifle.SKM_VX79_CyberRifle"));
	if (!FPRifleMeshAsset)
	{
		FPRifleMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Meshes/Weapon/SKM_Weapon_Full.SKM_Weapon_Full"));
	}
	FPSMGMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_KP9_CyberSMG.SKM_KP9_CyberSMG"));
	FPSidearmMeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Glassline/Weapons/SKM_S4_CyberSidearm.SKM_S4_CyberSidearm"));

	Anim3P_IdleCombat = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Idle_Combat.Idle_Combat"));
	Anim3P_IdleAim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Idle_Ability_RMB.Idle_Ability_RMB"));
	Anim3P_JogFwd = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Jog_Fwd_Combat.Jog_Fwd_Combat"));
	Anim3P_JogBwd = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Jog_Bwd_Combat.Jog_Bwd_Combat"));
	Anim3P_JogLeft = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Jog_Left_Combat.Jog_Left_Combat"));
	Anim3P_JogRight = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Jog_Right_Combat.Jog_Right_Combat"));
	Anim3P_AimWalkFwd = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Ability_RMB_Walk_Fwd.Ability_RMB_Walk_Fwd"));
	Anim3P_AimWalkBwd = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Ability_RMB_Walk_Bwd.Ability_RMB_Walk_Bwd"));
	Anim3P_AimWalkLeft = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Ability_RMB_Walk_Left.Ability_RMB_Walk_Left"));
	Anim3P_AimWalkRight = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Ability_RMB_Walk_Right.Ability_RMB_Walk_Right"));

	Anim1P_Idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Idle.AS_Rifle_Idle"));
	Anim1P_Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Walk.AS_Rifle_Walk"));
	Anim1P_Sprint = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Sprint.AS_Rifle_Sprint"));
	Anim1P_ADSPose = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_ADS_Pose.AS_Rifle_ADS_Pose"));
	if (!Anim1P_ADSPose)
	{
		Anim1P_ADSPose = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_ADS_In.AS_Rifle_ADS_In"));
	}
	Anim1P_Draw = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Draw.AS_Rifle_Draw"));
	Anim1P_Fire = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Fire.AS_Rifle_Fire"));
	Anim1P_ADSFire = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_ADS_Fire.AS_Rifle_ADS_Fire"));
	Anim1P_Reload = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Reload.AS_Rifle_Reload"));
	Anim1P_ReloadEmpty = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/AS_Rifle_Reload_Empty.AS_Rifle_Reload_Empty"));

	AnimWep_Idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/Weapons/AS_Weapon_Rifle_Idle.AS_Weapon_Rifle_Idle"));
	AnimWep_Fire = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/Weapons/AS_Weapon_Rifle_Fire.AS_Weapon_Rifle_Fire"));
	AnimWep_Reload = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/Weapons/AS_Weapon_Rifle_Reload.AS_Weapon_Rifle_Reload"));
	AnimWep_ReloadEmpty = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FirstPersonRifleAnimations/Animations/Weapons/AS_Weapon_Rifle_Reload_Empty.AS_Weapon_Rifle_Reload_Empty"));

	Sound_Fire = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_VX79_Fire.SFX_VX79_Fire"));
	Sound_FireSMG = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_KP9_Fire.SFX_KP9_Fire"));
	if (!Sound_FireSMG) { Sound_FireSMG = Sound_Fire; }
	Sound_FireSidearm = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_S4_Fire.SFX_S4_Fire"));
	if (!Sound_FireSidearm) { Sound_FireSidearm = Sound_Fire; }
	Sound_Hitmarker = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_Hitmarker.SFX_Hitmarker"));
	Sound_Headshot = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_Headshot.SFX_Headshot"));
	Sound_DryFire = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_VX79_DryFire.SFX_VX79_DryFire"));
	Sound_Equip = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_VX79_Equip.SFX_VX79_Equip"));
	Sound_ReloadMagOut = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_VX79_Reload_MagOut.SFX_VX79_Reload_MagOut"));
	Sound_ReloadMagIn = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_VX79_Reload_MagIn.SFX_VX79_Reload_MagIn"));
	Sound_ReloadBolt = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_VX79_Reload_Bolt.SFX_VX79_Reload_Bolt"));
	Sound_Footstep = LoadObject<USoundBase>(nullptr, TEXT("/Game/Glassline/Audio/SFX_Footstep_WetAsphalt.SFX_Footstep_WetAsphalt"));

	if (FirstPersonHandsMesh && FPHandsMeshAsset)
	{
		FirstPersonHandsMesh->SetSkeletalMesh(FPHandsMeshAsset);
		if (UMaterialInterface* SleeveMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Tactical_Sleeve.MI_Tactical_Sleeve")))
		{
			FirstPersonHandsMesh->SetMaterial(0, SleeveMat);
		}
		FirstPersonHandsMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		if (Anim1P_Idle)
		{
			FirstPersonHandsMesh->PlayAnimation(Anim1P_Idle, true);
			Current1PLoopAnim = Anim1P_Idle;
			ActiveFirstPersonAnimName = Anim1P_Idle->GetName();
		}
	}

	if (FirstPersonGlovesMesh && FPGlovesMeshAsset && FirstPersonHandsMesh)
	{
		FirstPersonGlovesMesh->SetSkeletalMesh(FPGlovesMeshAsset);
		FirstPersonGlovesMesh->SetLeaderPoseComponent(FirstPersonHandsMesh);
	}

	if (FirstPersonRifleMesh && FPRifleMeshAsset && FirstPersonHandsMesh)
	{
		FirstPersonRifleMesh->SetSkeletalMesh(FPRifleMeshAsset);
		const FName AttachSocket = FirstPersonHandsMesh->DoesSocketExist(TEXT("hand_r"))
			? FName(TEXT("hand_r"))
			: FName(TEXT("weapon_r"));
		FirstPersonRifleMesh->AttachToComponent(FirstPersonHandsMesh, FAttachmentTransformRules::KeepRelativeTransform, AttachSocket);
		FirstPersonRifleMesh->SetRelativeLocation(FVector(-8.66f, 2.84f, 0.83f));
		FirstPersonRifleMesh->SetRelativeRotation(FRotator(-10.45f, 167.60f, 11.11f));
		FirstPersonRifleMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		if (AnimWep_Idle)
		{
			FirstPersonRifleMesh->PlayAnimation(AnimWep_Idle, true);
		}
	}
	RefreshActiveFirstPersonWeaponVisuals();
}

UGlasslineWeaponComponent* AGlasslineCharacter::GetWeaponComponent() const
{
	if (ActiveSlot == EGlasslineWeaponSlot::Sidearm && SidearmWeaponComponent)
	{
		return SidearmWeaponComponent.Get();
	}
	return WeaponComponent.Get();
}

void AGlasslineCharacter::RefreshActiveFirstPersonWeaponVisuals()
{
	if (!FirstPersonRifleMesh)
	{
		return;
	}

	const UGlasslineWeaponComponent* Active = GetWeaponComponent();
	if (!Active) { return; }
	const auto& Definition = Active->GetDefinition();
	USkeletalMesh* DesiredMesh = nullptr;
	switch (Definition.WeaponEnumId)
	{
	case EGlasslineWeaponId::VX79_Kestrel: DesiredMesh = FPRifleMeshAsset.Get(); break;
	case EGlasslineWeaponId::KP9_Viper: DesiredMesh = FPSMGMeshAsset.Get(); break;
	case EGlasslineWeaponId::S4_Talon: DesiredMesh = FPSidearmMeshAsset.Get(); break;
	default: break;
	}
	bUseSculptedWeapon = !DesiredMesh || !FPHandsMeshAsset ||
		(!FirstPersonHandsMesh->DoesSocketExist(TEXT("hand_r")) && !FirstPersonHandsMesh->DoesSocketExist(TEXT("weapon_r")));
	if (bUseSculptedWeapon && SculptedId != Definition.WeaponEnumId)
	{
		bUseSculptedWeapon = GlasslineViewModel::Build(*SculptedWeapon, Definition.WeaponEnumId);
		SculptedId = bUseSculptedWeapon ? Definition.WeaponEnumId : EGlasslineWeaponId::None;
	}
	SyncViewModelVisibility();
	const FLinearColor FlashColor = Definition.WeaponClass == EGlasslineWeaponClass::SMG
		? FLinearColor(1.0f,.65f,.25f) : FLinearColor(.35f,.88f,1.0f);

	if (!bUseSculptedWeapon && DesiredMesh && FirstPersonRifleMesh->GetSkeletalMeshAsset() != DesiredMesh)
	{
		FirstPersonRifleMesh->SetSkeletalMesh(DesiredMesh);
		if (AnimWep_Idle)
		{
			FirstPersonRifleMesh->PlayAnimation(AnimWep_Idle, true);
		}
	}
	if (MuzzleFlashLight)
	{
		MuzzleFlashLight->SetLightColor(FlashColor);
	}

	UpdateMovementSpeedLimits();
}

void AGlasslineCharacter::SyncViewModelVisibility()
{
	const auto* Weapon = GetWeaponComponent();
	const bool bScoped = bIsADS && Weapon && Weapon->GetDefinition().WeaponClass == EGlasslineWeaponClass::Sniper;
	const bool bVisible = bAlive && bCaptureAllowsViewModel && !bScoped;
	FirstPersonHandsMesh->SetVisibility(bVisible);
	FirstPersonGlovesMesh->SetVisibility(bVisible);
	FirstPersonRifleMesh->SetVisibility(bVisible && !bUseSculptedWeapon);
	SculptedWeapon->SetVisibility(bVisible && bUseSculptedWeapon);
}

void AGlasslineCharacter::UpdateMovementSpeedLimits()
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		const UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
		const float Mult = ActiveWep ? ActiveWep->GetDefinition().MoveSpeedMultiplier : 1.0f;
		const float BaseSpeed = bIsADS ? 380.0f : (bIsSprinting ? 720.0f : 540.0f);
		MoveComp->MaxWalkSpeed = BaseSpeed * Mult;
	}
}

void AGlasslineCharacter::SetSelectedPrimaryWeapon(EGlasslineWeaponId NewPrimaryId)
{
	const FGlasslineWeaponDefinition* Definition = FGlasslineWeaponDefinition::Find(NewPrimaryId);
	if (!Definition || Definition->Slot != EGlasslineWeaponSlot::Primary)
	{
		Definition = FGlasslineWeaponDefinition::Find(EGlasslineWeaponId::VX79_Kestrel);
	}
	if (WeaponComponent && Definition)
	{
		SelectedPrimaryWeaponId = Definition->WeaponEnumId;
		WeaponComponent->SelectWeaponForRound(*Definition);
		RefreshActiveFirstPersonWeaponVisuals();
	}
}

void AGlasslineCharacter::SetSelectedSidearm(EGlasslineWeaponId NewSidearmId)
{
	const FGlasslineWeaponDefinition* Definition = FGlasslineWeaponDefinition::Find(NewSidearmId);
	if (!Definition || Definition->Slot != EGlasslineWeaponSlot::Sidearm)
	{
		Definition = FGlasslineWeaponDefinition::Find(EGlasslineWeaponId::S4_Talon);
	}
	if (SidearmWeaponComponent && Definition)
	{
		SidearmWeaponComponent->SelectWeaponForRound(*Definition);
		RefreshActiveFirstPersonWeaponVisuals();
	}
}

void AGlasslineCharacter::TogglePrimarySidearmSlot()
{
	RequestWeaponSwapSlot(ActiveSlot == EGlasslineWeaponSlot::Primary ? EGlasslineWeaponSlot::Sidearm : EGlasslineWeaponSlot::Primary);
}

void AGlasslineCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	EnsureVisualAndAudioAssetsLoaded();

	if (MuzzleFlashRemaining > 0.0f)
	{
		MuzzleFlashRemaining = FMath::Max(0.0f, MuzzleFlashRemaining - DeltaSeconds);
		if (MuzzleFlashLight && MuzzleFlashRemaining <= 0.0f)
		{
			MuzzleFlashLight->SetIntensity(0.0f);
		}
	}


	if (HitFlinchRemaining > 0.0f)
	{
		HitFlinchRemaining = FMath::Max(0.0f, HitFlinchRemaining - DeltaSeconds);
	}

	if (OneShot1PRemaining > 0.0f)
	{
		OneShot1PRemaining = FMath::Max(0.0f, OneShot1PRemaining - DeltaSeconds);
	}

	SyncViewModelVisibility();
	UpdateFirstPersonWeaponTransform(DeltaSeconds);
	UpdateFirstPersonAnimation(DeltaSeconds);
	UpdateThirdPersonAnimation(DeltaSeconds);
	UpdateReloadAudioAndFootsteps(DeltaSeconds);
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

	const float Damage = bBenchmarkInvulnerable ? 0.0f : FMath::Max(0.0f, Spec.BaseDamage);
	Health = FMath::Max(0.0f, Health - Damage);
	Result.AppliedDamage = Damage;
	Result.RemainingHealth = Health;
	if (Damage <= 0.0f)
	{
		return Result;
	}
	HitFlinchRemaining = 0.16f;

	if (const APawn* InstPawn = Cast<APawn>(Spec.InstigatorActor))
	{
		if (AGlasslinePlayerController* AttackerPC = Cast<AGlasslinePlayerController>(InstPawn->GetController()))
		{
			AttackerPC->NotifyDealtDamage(Spec.bHeadshot, Health <= 0.0f);
			USoundBase* HitSfx = Spec.bHeadshot ? Sound_Headshot.Get() : Sound_Hitmarker.Get();
			PlaySoundCueSafe(HitSfx, InstPawn->GetActorLocation(), 0.75f);
		}
	}

	if (AGlasslinePlayerController* VictimPC = Cast<AGlasslinePlayerController>(GetController()))
	{
		VictimPC->NotifyTookDamage(Spec.HitLocation, Spec.InstigatorActor);
	}

	if (Health <= 0.0f)
	{
		bAlive = false;
		Result.bEliminated = true;
		bIsADS = false;
		bIsSprinting = false;
		EndObjectiveInteract();
		CancelWeaponReload();

		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BodyVisualMesh->SetVisibility(false,true);
		HeadVisualMesh->SetVisibility(false);
		if (USkeletalMeshComponent* Mesh3P = GetMesh())
		{
			Mesh3P->SetVisibility(false, true);
		}
		if (FirstPersonHandsMesh)
		{
			FirstPersonHandsMesh->SetVisibility(false, true);
		}
		if (MuzzleFlashLight)
		{
			MuzzleFlashLight->SetIntensity(0.0f);
		}

		if (UWorld* World = GetWorld())
		{
			if (AGlasslineGameMode* GM = World->GetAuthGameMode<AGlasslineGameMode>())
			{
				GM->NotifyCharacterEliminated(this, Spec.InstigatorActor, Spec.WeaponId, Spec.bHeadshot);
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
	EnsureVisualAndAudioAssetsLoaded();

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
	OneShot1PRemaining = 0.0f;
	HitFlinchRemaining = 0.0f;
	ReloadAudioStage = 0;
	Current3PLoopAnim.Reset();
	Current1PLoopAnim.Reset();

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->SetMovementMode(MOVE_Walking);
		MoveComp->MaxWalkSpeed = 540.0f;
	}
	UnCrouch();

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	if (USkeletalMeshComponent* Mesh3P = GetMesh())
	{
		Mesh3P->SetVisibility(true, true);
	}
	if (FirstPersonHandsMesh)
	{
		FirstPersonHandsMesh->SetVisibility(true, true);
	}

	SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Ctrl = GetController())
	{
		Ctrl->SetControlRotation(SpawnTransform.GetRotation().Rotator());
	}

	if (WeaponComponent)
	{
		WeaponComponent->ResetForRound();
	}
	if (SidearmWeaponComponent)
	{
		SidearmWeaponComponent->ResetForRound();
	}
	RefreshActiveFirstPersonWeaponVisuals();

	UpdateTeamAppearance();

	// Play equip draw animation + cue on round reset
	if (FirstPersonHandsMesh && Anim1P_Draw)
	{
		FirstPersonHandsMesh->PlayAnimation(Anim1P_Draw, false);
		OneShot1PRemaining = Anim1P_Draw->GetPlayLength() * 0.85f;
		ActiveFirstPersonAnimName = Anim1P_Draw->GetName();
	}
	if (FirstPersonRifleMesh && AnimWep_Idle)
	{
		FirstPersonRifleMesh->PlayAnimation(AnimWep_Idle, true);
	}
	if (IsPlayerControlled())
	{
		PlaySoundCueSafe(Sound_Equip, GetActorLocation(), 0.7f);
	}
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
		OutLocation = GetActorLocation() + FVector(0.0f, 0.0f, bIsCrouched ? 38.0f : 64.0f);
	}

	OutRotation = GetController() ? GetController()->GetControlRotation() : GetActorRotation();
}

bool AGlasslineCharacter::FireWeaponOnce(FRandomStream* OptionalRng, FHitResult* OutHit)
{
	UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
	if (!ActiveWep || !CanActInCurrentPhase())
	{
		return false;
	}

	FVector AimLoc;
	FRotator AimRot;
	GetAimViewPoint(AimLoc, AimRot);

	const float PlanarSpeed = GetVelocity().Size2D();
	const bool bFalling = GetCharacterMovement() ? GetCharacterMovement()->IsFalling() : false;

	FHitResult LocalHit;
	const bool bFired = ActiveWep->FireShot(
		AimLoc,
		AimRot,
		bIsADS,
		PlanarSpeed,
		bFalling,
		bIsSprinting,
		OptionalRng,
		&LocalHit);

	if (OutHit)
	{
		*OutHit = LocalHit;
	}

	if (bFired)
	{
		USoundBase* FireCue = Sound_Fire.Get();
		if (ActiveSlot == EGlasslineWeaponSlot::Sidearm)
		{
			FireCue = Sound_FireSidearm ? Sound_FireSidearm.Get() : Sound_Fire.Get();
		}
		else if (WeaponComponent && WeaponComponent->GetDefinition().WeaponClass == EGlasslineWeaponClass::SMG)
		{
			FireCue = Sound_FireSMG ? Sound_FireSMG.Get() : Sound_Fire.Get();
		}
		float Pitch = 1.0f;
		switch (ActiveWep->GetDefinition().WeaponClass)
		{
		case EGlasslineWeaponClass::Sniper: Pitch = .64f; break;
		case EGlasslineWeaponClass::Shotgun: Pitch = .75f; break;
		case EGlasslineWeaponClass::LMG: Pitch = .86f; break;
		default: break;
		}
		PlaySoundCueSafe(FireCue, AimLoc, IsPlayerControlled() ? 0.85f : 0.62f, Pitch);

		if (MuzzleFlashLight && IsPlayerControlled())
		{
			MuzzleFlashLight->SetIntensity(65.f);
			MuzzleFlashRemaining = 0.025f;
		}

		UAnimSequence* FireSeq = bIsADS ? (Anim1P_ADSFire ? Anim1P_ADSFire.Get() : Anim1P_Fire.Get()) : Anim1P_Fire.Get();
		if (FirstPersonHandsMesh && FireSeq)
		{
			FirstPersonHandsMesh->PlayAnimation(FireSeq, false);
			FirstPersonHandsMesh->SetPlayRate(1.0f);
			OneShot1PRemaining = FMath::Min(0.16f, FireSeq->GetPlayLength());
			ActiveFirstPersonAnimName = FireSeq->GetName();
			Current1PLoopAnim.Reset();
		}
		if (FirstPersonRifleMesh && AnimWep_Fire)
		{
			FirstPersonRifleMesh->SetPlayRate(1.0f);
			FirstPersonRifleMesh->PlayAnimation(AnimWep_Fire, false);
		}
	}
	else if (ActiveWep->DidLastTriggerDryFire() && IsPlayerControlled())
	{
		PlaySoundCueSafe(Sound_DryFire, AimLoc, 0.7f);
	}

	return bFired;
}

bool AGlasslineCharacter::StartWeaponReload()
{
	UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
	if (!bAlive || !ActiveWep)
	{
		return false;
	}
	bIsSprinting = false;
	UpdateMovementSpeedLimits();

	const bool bEmptyReload = (ActiveWep->GetAmmoState().MagazineAmmo == 0);
	const bool bStarted = ActiveWep->StartReload();
	if (bStarted)
	{
		ReloadAudioStage = 1;
		const float TargetDuration = FMath::Max(0.2f, ActiveWep->GetDefinition().ReloadDurationSeconds);

		UAnimSequence* ArmReloadSeq = bEmptyReload ? Anim1P_ReloadEmpty.Get() : Anim1P_Reload.Get();
		if (!ArmReloadSeq)
		{
			ArmReloadSeq = Anim1P_Reload.Get();
		}
		if (FirstPersonHandsMesh && ArmReloadSeq)
		{
			const float RawLen = FMath::Max(0.1f, ArmReloadSeq->GetPlayLength());
			const float Rate = RawLen / TargetDuration;
			FirstPersonHandsMesh->PlayAnimation(ArmReloadSeq, false);
			FirstPersonHandsMesh->SetPlayRate(Rate);
			OneShot1PRemaining = TargetDuration;
			ActiveFirstPersonAnimName = ArmReloadSeq->GetName();
			Current1PLoopAnim.Reset();
		}

		UAnimSequence* WepReloadSeq = bEmptyReload ? AnimWep_ReloadEmpty.Get() : AnimWep_Reload.Get();
		if (!WepReloadSeq)
		{
			WepReloadSeq = AnimWep_Reload.Get();
		}
		if (FirstPersonRifleMesh && WepReloadSeq)
		{
			const float WepLen = FMath::Max(0.1f, WepReloadSeq->GetPlayLength());
			FirstPersonRifleMesh->PlayAnimation(WepReloadSeq, false);
			FirstPersonRifleMesh->SetPlayRate(WepLen / TargetDuration);
		}
	}

	return bStarted;
}

void AGlasslineCharacter::CancelWeaponReload()
{
	bool bWasReloading = false;
	if (WeaponComponent && WeaponComponent->GetAmmoState().bReloading)
	{
		bWasReloading = true;
		WeaponComponent->CancelReload();
	}
	if (SidearmWeaponComponent && SidearmWeaponComponent->GetAmmoState().bReloading)
	{
		bWasReloading = true;
		SidearmWeaponComponent->CancelReload();
	}
	ReloadAudioStage = 0;

	if (bWasReloading)
	{
		OneShot1PRemaining = 0.0f;
		Current1PLoopAnim.Reset();
		if (FirstPersonHandsMesh)
		{
			FirstPersonHandsMesh->SetPlayRate(1.0f);
		}
		if (FirstPersonRifleMesh && AnimWep_Idle)
		{
			FirstPersonRifleMesh->SetPlayRate(1.0f);
			FirstPersonRifleMesh->PlayAnimation(AnimWep_Idle, true);
		}
	}
}

void AGlasslineCharacter::BeginADS()
{
	UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
	if (bAlive)
	{
		bIsADS = true;
		bIsSprinting = false;
		if (!ActiveWep || !ActiveWep->GetAmmoState().bReloading)
		{
			OneShot1PRemaining = 0.0f;
			Current1PLoopAnim.Reset();
		}
		UpdateMovementSpeedLimits();
	}
}

void AGlasslineCharacter::EndADS()
{
	bIsADS = false;
	UpdateMovementSpeedLimits();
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
	UpdateMovementSpeedLimits();
}

void AGlasslineCharacter::EndSprint()
{
	bIsSprinting = false;
	UpdateMovementSpeedLimits();
}

void AGlasslineCharacter::RequestWeaponSwapSlot(EGlasslineWeaponSlot NewSlot)
{
	if (NewSlot == ActiveSlot || (NewSlot != EGlasslineWeaponSlot::Primary && NewSlot != EGlasslineWeaponSlot::Sidearm))
	{
		return;
	}
	CancelWeaponReload();
	ActiveSlot = NewSlot;
	RefreshActiveFirstPersonWeaponVisuals();
	if (FirstPersonHandsMesh && Anim1P_Draw)
	{
		FirstPersonHandsMesh->PlayAnimation(Anim1P_Draw, false);
		FirstPersonHandsMesh->SetPlayRate(1.0f);
		OneShot1PRemaining = Anim1P_Draw->GetPlayLength() * 0.85f;
		ActiveFirstPersonAnimName = Anim1P_Draw->GetName();
		Current1PLoopAnim.Reset();
	}
	if (IsPlayerControlled())
	{
		PlaySoundCueSafe(Sound_Equip, GetActorLocation(), 0.7f);
	}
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
	USkeletalMeshComponent* Mesh3P = GetMesh();
	if (!Mesh3P)
	{
		return;
	}

	USkeletalMesh* DesiredMesh = (Team == EGlasslineTeam::Runners) ? RunnerBodyMeshAsset.Get() : WardenBodyMeshAsset.Get();
	if (DesiredMesh && Mesh3P->GetSkeletalMeshAsset() != DesiredMesh)
	{
		Mesh3P->SetSkeletalMesh(DesiredMesh);
	}
	// Marketplace characters are optional in a clean checkout.
	const bool bProxy = !Mesh3P->GetSkeletalMeshAsset();
	BodyVisualMesh->SetHiddenInGame(!bProxy, true);
	BodyVisualMesh->SetVisibility(bProxy && bAlive, true);
	HeadVisualMesh->SetHiddenInGame(!bProxy);
	HeadVisualMesh->SetVisibility(bProxy && bAlive);
	if (bProxy)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (Base)
		{
			UMaterialInstanceDynamic* Tint = Cast<UMaterialInstanceDynamic>(BodyVisualMesh->GetMaterial(0));
			if (!Tint) { Tint = BodyVisualMesh->CreateDynamicMaterialInstance(0,Base); }
			if (Tint)
			{
				Tint->SetVectorParameterValue(TEXT("Color"), Team == EGlasslineTeam::Runners
					? FLinearColor(.12f,.65f,.78f) : FLinearColor(.95f,.43f,.14f));
				HeadVisualMesh->SetMaterial(0,Tint);
				for (USceneComponent* Child : BodyVisualMesh->GetAttachChildren())
				{
					if (auto* Limb = Cast<UStaticMeshComponent>(Child)) { Limb->SetMaterial(0,Tint); }
				}
			}
		}
	}
	Mesh3P->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	if (HeadVisualMesh)
	{
		if (Mesh3P->DoesSocketExist(TEXT("head")))
		{
			HeadVisualMesh->AttachToComponent(Mesh3P, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
			HeadVisualMesh->SetRelativeLocation(FVector::ZeroVector);
		}
	}

	if (Anim3P_IdleCombat)
	{
		Mesh3P->PlayAnimation(Anim3P_IdleCombat, true);
		Current3PLoopAnim = Anim3P_IdleCombat;
		ActiveThirdPersonAnimName = Anim3P_IdleCombat->GetName();
	}
}

void AGlasslineCharacter::UpdateThirdPersonAnimation(float DeltaSeconds)
{
	USkeletalMeshComponent* Mesh3P = GetMesh();
	if (!Mesh3P || !bAlive)
	{
		return;
	}

	// Keep feet grounded cleanly when crouching + apply brief 3P hit flinch pitch jolt
	const float TargetMeshZ = bIsCrouched ? -64.0f : -88.0f;
	MeshZOffsetCurrent = FMath::FInterpTo(MeshZOffsetCurrent, TargetMeshZ, DeltaSeconds, 14.0f);
	Mesh3P->SetRelativeLocation(FVector(0.0f, 0.0f, MeshZOffsetCurrent));
	const float FlinchRoll = (HitFlinchRemaining > 0.0f) ? (HitFlinchRemaining / 0.16f) * 9.0f : 0.0f;
	Mesh3P->SetRelativeRotation(FRotator(0.0f, -90.0f, FlinchRoll));

	const FVector Vel = GetVelocity();
	const FVector PlanarVel(Vel.X, Vel.Y, 0.0f);
	const float PlanarSpeed = PlanarVel.Size();

	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = GetActorRightVector().GetSafeNormal2D();
	const float FwdSpeed = FVector::DotProduct(PlanarVel, Forward);
	const float RightSpeed = FVector::DotProduct(PlanarVel, Right);

	UAnimSequence* DesiredAnim = Anim3P_IdleCombat.Get();
	float PlayRate = 1.0f;

	if (bIsCrouched || bIsADS)
	{
		if (PlanarSpeed >= 15.0f)
		{
			if (FMath::Abs(FwdSpeed) >= FMath::Abs(RightSpeed))
			{
				DesiredAnim = (FwdSpeed >= 0.0f) ? Anim3P_AimWalkFwd.Get() : Anim3P_AimWalkBwd.Get();
			}
			else
			{
				DesiredAnim = (RightSpeed >= 0.0f) ? Anim3P_AimWalkRight.Get() : Anim3P_AimWalkLeft.Get();
			}
			PlayRate = FMath::Clamp(PlanarSpeed / 240.0f, 0.5f, 1.4f);
		}
		else
		{
			DesiredAnim = Anim3P_IdleAim ? Anim3P_IdleAim.Get() : Anim3P_IdleCombat.Get();
			PlayRate = 1.0f;
		}
	}
	else if (PlanarSpeed >= 18.0f)
	{
		if (FMath::Abs(FwdSpeed) >= FMath::Abs(RightSpeed))
		{
			DesiredAnim = (FwdSpeed >= 0.0f) ? Anim3P_JogFwd.Get() : Anim3P_JogBwd.Get();
		}
		else
		{
			DesiredAnim = (RightSpeed >= 0.0f) ? Anim3P_JogRight.Get() : Anim3P_JogLeft.Get();
		}
		PlayRate = FMath::Clamp(PlanarSpeed / 460.0f, 0.45f, 1.45f);
	}

	if (DesiredAnim)
	{
		if (Current3PLoopAnim.Get() != DesiredAnim)
		{
			Mesh3P->PlayAnimation(DesiredAnim, true);
			Current3PLoopAnim = DesiredAnim;
			ActiveThirdPersonAnimName = DesiredAnim->GetName();
		}
		Mesh3P->SetPlayRate(PlayRate);
	}
}

void AGlasslineCharacter::UpdateFirstPersonWeaponTransform(float DeltaSeconds)
{
	if (!FirstPersonCamera || !FirstPersonHandsMesh)
	{
		return;
	}

	const UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
	const float UserBaseFOV = UGlasslineUserSettingsLibrary::Get().FieldOfView;
	const float WeaponDefaultHip = ActiveWep ? ActiveWep->GetDefinition().HipFOV : 90.0f;
	const float WeaponDefaultADS = ActiveWep ? ActiveWep->GetDefinition().ADSFOV : 68.0f;
	const float ADSScale = (WeaponDefaultHip > KINDA_SMALL_NUMBER) ? (WeaponDefaultADS / WeaponDefaultHip) : 0.75f;
	const float TargetFOV = bIsADS ? (UserBaseFOV * ADSScale) : UserBaseFOV;
	FirstPersonCamera->SetFieldOfView(FMath::FInterpTo(FirstPersonCamera->FieldOfView, TargetFOV, DeltaSeconds, 14.0f));

	const FVector2D Recoil = ActiveWep ? ActiveWep->GetRecoilOffset() : FVector2D::ZeroVector;
	// Subtle camera recoil kick anchored to verified BP_DemoCharacter FP hands offset (7, 0, -162.61)
	const FVector TargetLoc = bIsADS
		? FVector(9.0f, 0.0f, -162.1f)
		: FVector(7.0f, 0.0f, -162.61f);
	const FVector RecoilShift(-Recoil.Y * 0.45f, Recoil.X * 0.25f, Recoil.Y * 0.12f);
	const FVector CurrentLoc = FirstPersonHandsMesh->GetRelativeLocation();
	FirstPersonHandsMesh->SetRelativeLocation(FMath::VInterpTo(CurrentLoc, TargetLoc + RecoilShift, DeltaSeconds, 18.0f));
	if (bUseSculptedWeapon && bAlive)
	{
		FVector Grip(31,12,-16);
		if (FirstPersonHandsMesh->DoesSocketExist(TEXT("hand_r")))
		{
			Grip = FirstPersonCamera->GetComponentTransform().InverseTransformPosition(
				FirstPersonHandsMesh->GetSocketLocation(TEXT("hand_r")));
		}
		const float ReloadTilt = ActiveWep && ActiveWep->GetAmmoState().bReloading
			? FMath::Sin(PI * ActiveWep->GetReloadProgress()) : 0.0f;
		SculptedWeapon->SetRelativeLocation(Grip + FVector(0,0,3));
		SculptedWeapon->SetRelativeRotation(FRotator(Recoil.Y * 1.8f - ReloadTilt * 16, -4, ReloadTilt * -28));
	}
}

void AGlasslineCharacter::UpdateFirstPersonAnimation(float DeltaSeconds)
{
	(void)DeltaSeconds;
	if (!FirstPersonHandsMesh || !bAlive)
	{
		return;
	}

	// Don't interrupt active reload/fire/draw one-shots
	const UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
	const bool bReloading = ActiveWep && ActiveWep->GetAmmoState().bReloading;
	if (bReloading || OneShot1PRemaining > 0.0f)
	{
		return;
	}

	const float PlanarSpeed = GetVelocity().Size2D();
	UAnimSequence* DesiredLoop = Anim1P_Idle.Get();
	float Rate = 1.0f;

	if (bIsADS)
	{
		DesiredLoop = Anim1P_ADSPose ? Anim1P_ADSPose.Get() : Anim1P_Idle.Get();
	}
	else if (bIsSprinting && PlanarSpeed > 260.0f)
	{
		DesiredLoop = Anim1P_Sprint ? Anim1P_Sprint.Get() : Anim1P_Walk.Get();
		Rate = FMath::Clamp(PlanarSpeed / 650.0f, 0.8f, 1.25f);
	}
	else if (PlanarSpeed > 25.0f)
	{
		DesiredLoop = Anim1P_Walk ? Anim1P_Walk.Get() : Anim1P_Idle.Get();
		Rate = FMath::Clamp(PlanarSpeed / 420.0f, 0.65f, 1.3f);
	}

	if (DesiredLoop)
	{
		if (Current1PLoopAnim.Get() != DesiredLoop)
		{
			FirstPersonHandsMesh->PlayAnimation(DesiredLoop, true);
			Current1PLoopAnim = DesiredLoop;
			ActiveFirstPersonAnimName = DesiredLoop->GetName();
		}
		FirstPersonHandsMesh->SetPlayRate(Rate);
	}

	if (FirstPersonRifleMesh && AnimWep_Idle && FirstPersonRifleMesh->GetSingleNodeInstance())
	{
		if (!FirstPersonRifleMesh->GetSingleNodeInstance()->IsPlaying())
		{
			FirstPersonRifleMesh->SetPlayRate(1.0f);
			FirstPersonRifleMesh->PlayAnimation(AnimWep_Idle, true);
		}
	}
}

void AGlasslineCharacter::UpdateReloadAudioAndFootsteps(float DeltaSeconds)
{
	if (!bAlive)
	{
		return;
	}

	// Stage-synced reload audio across active weapon reload duration
	const UGlasslineWeaponComponent* ActiveWep = GetWeaponComponent();
	if (ActiveWep && ActiveWep->GetAmmoState().bReloading)
	{
		const float Progress = ActiveWep->GetReloadProgress();
		if (ReloadAudioStage == 1 && Progress >= 0.10f)
		{
			ReloadAudioStage = 2;
			if (IsPlayerControlled())
			{
				PlaySoundCueSafe(Sound_ReloadMagOut, GetActorLocation(), 0.75f);
			}
		}
		else if (ReloadAudioStage == 2 && Progress >= 0.56f)
		{
			ReloadAudioStage = 3;
			if (IsPlayerControlled())
			{
				PlaySoundCueSafe(Sound_ReloadMagIn, GetActorLocation(), 0.82f);
			}
		}
		else if (ReloadAudioStage == 3 && Progress >= 0.80f)
		{
			ReloadAudioStage = 4;
			if (IsPlayerControlled())
			{
				PlaySoundCueSafe(Sound_ReloadBolt, GetActorLocation(), 0.82f);
			}
		}
	}
	else if (ReloadAudioStage != 0)
	{
		ReloadAudioStage = 0;
	}

	// Grounded wet asphalt footstep timing + AI noise event
	const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	const float PlanarSpeed = GetVelocity().Size2D();
	if (MoveComp && MoveComp->IsMovingOnGround() && PlanarSpeed > 140.0f && !bIsCrouched)
	{
		const float StrideInterval = bIsSprinting ? 0.30f : 0.43f;
		FootstepTimer += DeltaSeconds;
		if (FootstepTimer >= StrideInterval)
		{
			FootstepTimer = 0.0f;
			PlaySoundCueSafe(Sound_Footstep, GetActorLocation(), IsPlayerControlled() ? 0.52f : 0.36f);
		}
	}
	else
	{
		FootstepTimer = 0.22f;
	}
}

void AGlasslineCharacter::PlaySoundCueSafe(USoundBase* Sound, const FVector& Location, float VolumeMultiplier, float Pitch)
{
	if (!Sound)
	{
		return;
	}
	const float ScaledVol = VolumeMultiplier * UGlasslineUserSettingsLibrary::Get().MasterVolume;
	if (ScaledVol <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	if (const UWorld* World = GetWorld())
	{
		if (World->IsGameWorld() && GEngine && !IsRunningCommandlet())
		{
			UGameplayStatics::PlaySoundAtLocation(World, Sound, Location, ScaledVol, Pitch);
		}
	}
}

bool AGlasslineCharacter::IsThirdPersonRigAnimated() const
{
	const USkeletalMeshComponent* Mesh3P = GetMesh();
	return Mesh3P && Mesh3P->GetSkeletalMeshAsset() != nullptr && !ActiveThirdPersonAnimName.IsEmpty();
}

bool AGlasslineCharacter::IsFirstPersonRigAnimated() const
{
	return FirstPersonHandsMesh && FirstPersonHandsMesh->GetSkeletalMeshAsset() != nullptr
		&& (bUseSculptedWeapon || (FirstPersonRifleMesh && FirstPersonRifleMesh->GetSkeletalMeshAsset() != nullptr))
		&& !ActiveFirstPersonAnimName.IsEmpty();
}

void AGlasslineCharacter::SetFirstPersonPresentationVisibleForCapture(bool bVisible)
{
	EnsureVisualAndAudioAssetsLoaded();
	if (FirstPersonHandsMesh)
	{
		bCaptureAllowsViewModel = bVisible;
		SculptedWeapon->SetOnlyOwnerSee(!bVisible);
		FirstPersonHandsMesh->SetOnlyOwnerSee(!bVisible);
		FirstPersonHandsMesh->SetOwnerNoSee(false);
		FirstPersonHandsMesh->SetVisibility(bVisible, true);
	}
	if (FirstPersonGlovesMesh)
	{
		FirstPersonGlovesMesh->SetOnlyOwnerSee(!bVisible);
		FirstPersonGlovesMesh->SetOwnerNoSee(false);
		FirstPersonGlovesMesh->SetVisibility(bVisible, true);
	}
	if (FirstPersonRifleMesh)
	{
		FirstPersonRifleMesh->SetOnlyOwnerSee(!bVisible);
		FirstPersonRifleMesh->SetOwnerNoSee(false);
		FirstPersonRifleMesh->SetVisibility(bVisible, true);
	}
	if (USkeletalMeshComponent* Mesh3P = GetMesh())
	{
		SyncViewModelVisibility();
		Mesh3P->SetOwnerNoSee(bVisible);
		Mesh3P->SetVisibility(!bVisible, true);
	}
}
