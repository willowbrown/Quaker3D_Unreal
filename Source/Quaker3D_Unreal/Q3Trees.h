#pragma once
#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UMaterialInterface;

// Real photographs of spruce trees (cut out, with a transparent background) shown on crossed upright pictures: the forest round the Open Field.
namespace Q3TreeData { int32 Count(); FString Get(int32 I); }
namespace Q3BushData { int32 Count(); FString Get(int32 I); }

namespace Q3Trees
{
	inline UMaterialInterface* PassMat = nullptr;                      // the engine's unlit "masked" texture material; found in the level actor's constructor so that it is cooked into the game
	// Spawns Count photo trees in a ring outside the field (FW x FH). Returns false if the pictures could not be built (the caller then draws the old cone trees).
	bool Build(AActor* Owner, USceneComponent* Root, int32 Count, float FW, float FH);
	// Photo bushes (leafy sprigs from photographs) at the given ground spots. Returns false if they could not be built (the caller then draws its old round bushes).
	bool AddBushes(AActor* Owner, USceneComponent* Root, const TArray<FVector>& Spots);
}
