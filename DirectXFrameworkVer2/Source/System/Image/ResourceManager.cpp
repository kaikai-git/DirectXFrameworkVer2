#include "ResourceManager.h"
#include "SpriteRenderer.h"
// static メンバの定義
std::map<std::string, std::shared_ptr<Texture>> ResourceManager::sTextureCache;
std::map<std::string, std::shared_ptr<StaticMesh>> ResourceManager::sStaticMeshCache;
std::map<std::string, std::shared_ptr<SkeletalMesh>> ResourceManager::sSkeletalMeshCache;

void ResourceManager::Clear()
{
	sTextureCache.clear();
	sStaticMeshCache.clear();
	sSkeletalMeshCache.clear();
}
