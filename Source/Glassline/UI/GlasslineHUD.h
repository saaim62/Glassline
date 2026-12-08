#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GlasslineHUD.generated.h"

/**
 * Read-only HUD canvas for the Phase 2a playable slice.
 * Consumes IGlasslineHUDReadModel from the owning PlayerController without mutating match or combat state.
 */
UCLASS()
class GLASSLINE_API AGlasslineHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
