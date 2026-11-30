#include "AssetPreloadUtility.h"
#include "AssetRegistry.h"
#include "ResourceManager.h"

void AssetPreloadUtility::PreloadAnimations(std::initializer_list<const std::string*> animationKeys)
{
	const AssetRegistry& assets = AssetRegistry::GetInstance();
	for (const std::string* animationKey : animationKeys)
	{
		if (!animationKey || animationKey->empty())
		{
			continue;
		}
		ResourceManager::LoadAnimation(assets.GetModelPath(*animationKey));
	}
}
