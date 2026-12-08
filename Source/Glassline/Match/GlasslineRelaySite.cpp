#include "Match/GlasslineRelaySite.h"

#include "Combat/GlasslineCharacter.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Match/GlasslineGameMode.h"
#include "Match/GlasslineGameState.h"
#include "UObject/ConstructorHelpers.h"

AGlasslineDroppedRelay::AGlasslineDroppedRelay()
{
	PrimaryActorTick.bCanEverTick = true;

	CaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CaseMesh"));
	SetRootComponent(CaseMesh);
	CaseMesh->SetRelativeScale3D(FVector(0.45f, 0.35f, 0.25f));
	CaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		CaseMesh->SetStaticMesh(CubeFinder.Object);
	}

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(CaseMesh);
	BeaconLight->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));
	BeaconLight->SetLightColor(FLinearColor(0.95f, 0.12f, 0.68f));
	BeaconLight->SetIntensity(2200.0f);
	BeaconLight->SetAttenuationRadius(550.0f);
	BeaconLight->SetCastShadows(false);
}

void AGlasslineDroppedRelay::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* BaseMat = CaseMesh ? CaseMesh->GetMaterial(0) : nullptr)
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.12f, 0.68f, 1.0f));
			CaseMesh->SetMaterial(0, MID);
		}
	}
}

void AGlasslineDroppedRelay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float RadiusSq = FMath::Square(PickupRadius);
	for (TActorIterator<AGlasslineCharacter> It(World); It; ++It)
	{
		AGlasslineCharacter* Char = *It;
		if (!Char || !Char->IsCombatAlive() || Char->GetCombatTeam() != EGlasslineTeam::Runners)
		{
			continue;
		}
		if (FVector::DistSquared(GetActorLocation(), Char->GetActorLocation()) <= RadiusSq)
		{
			Char->SetCarryingRelay(true);
			if (AGlasslineGameMode* GM = World->GetAuthGameMode<AGlasslineGameMode>())
			{
				GM->NotifyRelayRecovered(this, Char);
			}
			Destroy();
			return;
		}
	}
}

AGlasslineRelaySite::AGlasslineRelaySite()
{
	PrimaryActorTick.bCanEverTick = true;

	PedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PedestalMesh"));
	SetRootComponent(PedestalMesh);
	PedestalMesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.55f));
	PedestalMesh->SetCanEverAffectNavigation(false);

	CoreBeaconMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreBeaconMesh"));
	CoreBeaconMesh->SetupAttachment(PedestalMesh);
	CoreBeaconMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
	CoreBeaconMesh->SetRelativeScale3D(FVector(0.35f, 0.35f, 1.2f));
	CoreBeaconMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreBeaconMesh->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		PedestalMesh->SetStaticMesh(CylinderFinder.Object);
		CoreBeaconMesh->SetStaticMesh(CylinderFinder.Object);
	}

	// Magenta strictly reserved for Relay objective lighting
	MagentaSiteLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MagentaSiteLight"));
	MagentaSiteLight->SetupAttachment(PedestalMesh);
	MagentaSiteLight->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f));
	MagentaSiteLight->SetLightColor(FLinearColor(0.95f, 0.12f, 0.68f));
	MagentaSiteLight->SetIntensity(4500.0f);
	MagentaSiteLight->SetAttenuationRadius(900.0f);
	MagentaSiteLight->SetCastShadows(false);
}

void AGlasslineRelaySite::BeginPlay()
{
	Super::BeginPlay();

	// Upgrade to bespoke hero Relay station mesh once imported (fallback safely to cylinder if not yet built)
	if (PedestalMesh)
	{
		if (UStaticMesh* HeroStationMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Glassline/Environment/Architecture/SM_RelayStation_Hero.SM_RelayStation_Hero")))
		{
			PedestalMesh->SetMobility(EComponentMobility::Movable);
			PedestalMesh->SetStaticMesh(HeroStationMesh);
			PedestalMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
			if (UMaterialInterface* DarkSteel = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Dark_Steel.MI_Dark_Steel")))
			{
				PedestalMesh->SetMaterial(0, DarkSteel);
			}
			if (UMaterialInterface* BrushedMetal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Brushed_Metal.MI_Brushed_Metal")))
			{
				PedestalMesh->SetMaterial(1, BrushedMetal);
			}
			if (UMaterialInterface* MagentaMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Glassline/Environment/Materials/MI_Emissive_Magenta.MI_Emissive_Magenta")))
			{
				PedestalMesh->SetMaterial(2, MagentaMat);
			}
			if (CoreBeaconMesh)
			{
				CoreBeaconMesh->SetVisibility(false);
				CoreBeaconMesh->SetHiddenInGame(true);
			}
			return;
		}
	}

	if (UMaterialInterface* BaseMat = CoreBeaconMesh ? CoreBeaconMesh->GetMaterial(0) : nullptr)
	{
		if (UMaterialInstanceDynamic* MagentaMID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			MagentaMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.12f, 0.68f, 1.0f));
			CoreBeaconMesh->SetMaterial(0, MagentaMID);
		}
		if (UMaterialInstanceDynamic* SlateMID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			SlateMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.14f, 0.16f, 0.22f, 1.0f));
			PedestalMesh->SetMaterial(0, SlateMID);
		}
	}
}

void AGlasslineRelaySite::ConfigureSite(EGlasslineSiteId InSiteId, float InActivationSeconds, float InDisableSeconds)
{
	SiteId = InSiteId;
	ActivationChannelSeconds = FMath::Max(0.1f, InActivationSeconds);
	DisableChannelSeconds = FMath::Max(0.1f, InDisableSeconds);
}

void AGlasslineRelaySite::ResetSiteForRound()
{
	LocalRelayState = EGlasslineRelayState::Carried;
	ActiveInteractor.Reset();
	InteractingTeam = EGlasslineTeam::None;
	ChannelElapsed = 0.0f;
	NoiseEmitAccumulator = 0.0f;
	if (MagentaSiteLight)
	{
		MagentaSiteLight->SetIntensity(4500.0f);
	}
}

EGlasslineObjectiveAction AGlasslineRelaySite::GetAvailableObjectiveAction(EGlasslineTeam RequestingTeam) const
{
	const UWorld* World = GetWorld();
	const AGlasslineGameState* GS = World ? World->GetGameState<AGlasslineGameState>() : nullptr;
	const EGlasslineMatchPhase Phase = GS ? GS->GetMatchSnapshot().Phase : EGlasslineMatchPhase::Live;

	if (Phase == EGlasslineMatchPhase::Live && RequestingTeam == EGlasslineTeam::Runners && LocalRelayState == EGlasslineRelayState::Carried)
	{
		return EGlasslineObjectiveAction::ActivateRelay;
	}
	if (Phase == EGlasslineMatchPhase::RelayActive && RequestingTeam == EGlasslineTeam::Wardens && LocalRelayState == EGlasslineRelayState::Active)
	{
		return EGlasslineObjectiveAction::DisableRelay;
	}
	return EGlasslineObjectiveAction::None;
}

bool AGlasslineRelaySite::BeginObjectiveInteraction(AActor* Interactor, EGlasslineTeam RequestingTeam)
{
	AGlasslineCharacter* Char = Cast<AGlasslineCharacter>(Interactor);
	if (!Char || !Char->IsCombatAlive())
	{
		return false;
	}

	if (ActiveInteractor.IsValid())
	{
		return (ActiveInteractor.Get() == Char);
	}

	if (FVector::DistSquared(GetActorLocation(), Char->GetActorLocation()) > FMath::Square(InteractionRadius))
	{
		return false;
	}

	const EGlasslineObjectiveAction Action = GetAvailableObjectiveAction(RequestingTeam);
	if (Action == EGlasslineObjectiveAction::ActivateRelay)
	{
		if (!Char->IsCarryingRelay())
		{
			return false;
		}
		LocalRelayState = EGlasslineRelayState::Activating;
		ActiveInteractor = Char;
		InteractingTeam = EGlasslineTeam::Runners;
		ChannelElapsed = 0.0f;
		NoiseEmitAccumulator = 0.0f;
		return true;
	}
	if (Action == EGlasslineObjectiveAction::DisableRelay)
	{
		ActiveInteractor = Char;
		InteractingTeam = EGlasslineTeam::Wardens;
		ChannelElapsed = 0.0f;
		NoiseEmitAccumulator = 0.0f;
		return true;
	}

	return false;
}

void AGlasslineRelaySite::CancelObjectiveInteraction(AActor* Interactor)
{
	if (ActiveInteractor.Get() != Interactor && Interactor != nullptr)
	{
		return;
	}

	ActiveInteractor.Reset();
	InteractingTeam = EGlasslineTeam::None;
	ChannelElapsed = 0.0f;
	if (LocalRelayState == EGlasslineRelayState::Activating)
	{
		LocalRelayState = EGlasslineRelayState::Carried;
	}
}

FGlasslineObjectiveSnapshot AGlasslineRelaySite::GetObjectiveSnapshot() const
{
	FGlasslineObjectiveSnapshot Snap;
	Snap.RelayState = LocalRelayState;
	Snap.TargetSite = SiteId;
	Snap.RelayLocation = GetActorLocation();

	const float RequiredSeconds = (InteractingTeam == EGlasslineTeam::Wardens) ? DisableChannelSeconds : ActivationChannelSeconds;
	Snap.InteractionProgress = (ActiveInteractor.IsValid() && RequiredSeconds > KINDA_SMALL_NUMBER)
		? FMath::Clamp(ChannelElapsed / RequiredSeconds, 0.0f, 1.0f)
		: 0.0f;
	return Snap;
}

void AGlasslineRelaySite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AGlasslineCharacter* Char = Cast<AGlasslineCharacter>(ActiveInteractor.Get());
	if (!Char)
	{
		if (LocalRelayState == EGlasslineRelayState::Activating)
		{
			CancelObjectiveInteraction(nullptr);
		}
		return;
	}

	if (!Char->IsCombatAlive() || FVector::DistSquared(GetActorLocation(), Char->GetActorLocation()) > FMath::Square(InteractionRadius * 1.15f))
	{
		CancelObjectiveInteraction(Char);
		return;
	}

	UWorld* World = GetWorld();
	AGlasslineGameState* GS = World ? World->GetGameState<AGlasslineGameState>() : nullptr;
	if (GS)
	{
		const EGlasslineMatchPhase Phase = GS->GetMatchSnapshot().Phase;
		if (InteractingTeam == EGlasslineTeam::Runners && Phase != EGlasslineMatchPhase::Live)
		{
			CancelObjectiveInteraction(Char);
			return;
		}
		if (InteractingTeam == EGlasslineTeam::Wardens && Phase != EGlasslineMatchPhase::RelayActive)
		{
			CancelObjectiveInteraction(Char);
			return;
		}
	}

	ChannelElapsed += DeltaSeconds;
	NoiseEmitAccumulator += DeltaSeconds;
	if (GS && NoiseEmitAccumulator >= 0.5f)
	{
		NoiseEmitAccumulator = 0.0f;
		GS->ReportNoiseEvent(GetActorLocation(), 2600.0f, InteractingTeam, FName(TEXT("RelayChannel")));
	}

	if (InteractingTeam == EGlasslineTeam::Runners && ChannelElapsed >= ActivationChannelSeconds)
	{
		LocalRelayState = EGlasslineRelayState::Active;
		ActiveInteractor.Reset();
		InteractingTeam = EGlasslineTeam::None;
		ChannelElapsed = 0.0f;
		Char->SetCarryingRelay(false);
		if (MagentaSiteLight)
		{
			MagentaSiteLight->SetIntensity(8500.0f);
		}
		if (AGlasslineGameMode* GM = World ? World->GetAuthGameMode<AGlasslineGameMode>() : nullptr)
		{
			GM->NotifyRelayActivated(this, Char);
		}
	}
	else if (InteractingTeam == EGlasslineTeam::Wardens && ChannelElapsed >= DisableChannelSeconds)
	{
		LocalRelayState = EGlasslineRelayState::Disabled;
		ActiveInteractor.Reset();
		InteractingTeam = EGlasslineTeam::None;
		ChannelElapsed = 0.0f;
		if (MagentaSiteLight)
		{
			MagentaSiteLight->SetIntensity(1200.0f);
		}
		if (AGlasslineGameMode* GM = World ? World->GetAuthGameMode<AGlasslineGameMode>() : nullptr)
		{
			GM->NotifyRelayDisabled(this, Char);
		}
	}
}
