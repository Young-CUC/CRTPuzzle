// FOWLibrary.cpp
#include "FOWLibrary.h"
#include "Engine/Texture2D.h"

void UFOWLibrary::WriteDistancesToTexture(UTexture2D* Texture, const TArray<float>& Distances)
{
    if (!Texture || Distances.Num() == 0) return;
    const int32 Num = Distances.Num();
    if (Texture->GetSizeX() != Num || Texture->GetSizeY() != 1) return;

    FUpdateTextureRegion2D Region(0, 0, 0, 0, Num, 1);
    Texture->UpdateTextureRegions(0, 1, &Region, Num * sizeof(float), sizeof(float), (uint8*)Distances.GetData());
}