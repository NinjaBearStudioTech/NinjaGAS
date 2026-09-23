// Ninja Bear Studio Inc. 2024, all rights reserved.
#include "Data/NinjaGASDataAsset.h"

FPrimaryAssetType UNinjaGASDataAsset::AssetType = TEXT("AbilityBundleData");

FPrimaryAssetId UNinjaGASDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(AssetType, GetFName());
}
