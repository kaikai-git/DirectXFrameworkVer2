#include "AssetPreloadUtility.h"
#include "AssetRegistry.h"
#include "ResourceManager.h"

void AssetPreloadUtility::PreloadAnimation(const std::string& animationKey)
{
	if (animationKey.empty())
	{
		return;
	}
	ResourceManager::LoadAnimation(AssetRegistry::GetInstance().GetAnimationPath(animationKey));
}

void AssetPreloadUtility::PreloadAnimations(std::initializer_list<const std::string*> animationKeys)
{
	for (const std::string* animationKey : animationKeys)
	{
		if (!animationKey)
		{
			continue;
		}
		PreloadAnimation(*animationKey);
	}
}
