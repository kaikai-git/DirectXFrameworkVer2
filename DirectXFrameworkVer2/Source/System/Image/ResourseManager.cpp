#include "ResourseManager.h"
#include "SpriteRenderer.h"
// static メンバの定義
std::map<std::string, std::shared_ptr<Texture>> ResourseManager::mTextureCashe;
std::map<std::string, std::shared_ptr<StaticMesh>> ResourseManager::mStaticMeshCashe;
std::map<std::string, std::shared_ptr<SkeletalMesh>> ResourseManager::mSkeletalMeshCashe;

void ResourseManager::Clear()
{
	mTextureCashe.clear();
	mStaticMeshCashe.clear();
	mSkeletalMeshCashe.clear();
}
