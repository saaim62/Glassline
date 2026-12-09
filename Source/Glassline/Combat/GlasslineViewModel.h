#pragma once

#include "CoreMinimal.h"
#include "Contracts/GlasslineTypes.h"

class UProceduralMeshComponent;

namespace GlasslineViewModel
{
	bool Build(UProceduralMeshComponent& Mesh, EGlasslineWeaponId Id);
}
