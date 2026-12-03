// FOWLibrary.h
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FOWLibrary.generated.h"

UCLASS()
class UFOWLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    // Distances: N 个归一化可见距离（0~1）
    UFUNCTION(BlueprintCallable, Category = "FogOfWar")
    static void WriteDistancesToTexture(UTexture2D* Texture, const TArray<float>& Distances);
};