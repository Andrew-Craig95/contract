#pragma once
#include "CoreMinimal.h"
#include "Engine/HitResult.h"

/** Shared by footsteps and bullet impacts. Set it with an actor tag, as in MAP_DESIGN.md. */
enum class EOperatorSurface : uint8 { Stone, Metal, Wood, Cobble, Flesh };
EOperatorSurface OperatorSurfaceOf(const FHitResult& Hit);
