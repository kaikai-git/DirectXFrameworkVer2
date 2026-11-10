#include "ResourceManager.h"
#include <cassert>

// static メンバの定義
std::map<std::string, std::shared_ptr<Texture>> ResourceManager::sTextureCache;
std::map<std::string, std::shared_ptr<StaticMesh>> ResourceManager::sStaticMeshCache;
std::map<std::string, std::shared_ptr<SkeletalMesh>> ResourceManager::sSkeletalMeshCache;
std::map<std::string, std::shared_ptr<const SkeletalMesh::AnimationClip>> ResourceManager::sAnimationCache;

/** @brief Deviceを破棄する前に、キャッシュが保持するGPUリソースを解放する */
void ResourceManager::Clear()
{
	sTextureCache.clear();
	sStaticMeshCache.clear();
	sSkeletalMeshCache.clear();
	sAnimationCache.clear();
}

/**
 * @brief テクスチャをパス単位で再利用し、同じ画像の重複ロードを防ぐ
 * @param path テクスチャファイルのパス
 * @return 読み込んだ共有テクスチャ
 */
std::shared_ptr<Texture> ResourceManager::LoadTexture(const std::string& path)
{
	auto it = sTextureCache.find(path);
	if (it != sTextureCache.end()) return it->second;
	// キャッシュされていなかったらロード
	auto texture = std::make_shared<Texture>();

	// テクスチャロード
	bool sts = texture->Load(path);
	assert(sts == true);
	sTextureCache[path] = texture;
	return texture;
}

/**
 * @brief 静的メッシュをパス単位で再利用し、形状データの重複ロードを防ぐ
 * @param path モデルファイルのパス
 * @param textureDirectory 外部テクスチャを検索するディレクトリ
 * @return キャッシュに保持する共有メッシュ
 */
std::shared_ptr<StaticMesh> ResourceManager::LoadStaticMesh(const std::string& path, const std::string& textureDirectory)
{
	auto it = sStaticMeshCache.find(path);

	// 見つかれば返す
	if (it != sStaticMeshCache.end()) return it->second;

	auto mesh = std::make_shared<StaticMesh>();
	mesh->Load(path, textureDirectory);

	sStaticMeshCache[path] = mesh;
	return mesh;
}

/**
 * @brief スケルタルメッシュを読み込み、パス単位で再利用する
 * @param path モデルファイルのパス
 * @param textureDirectory 外部テクスチャを検索するディレクトリ
 * @return 読み込んだ共有メッシュ。読込失敗時はnullptr
 */
std::shared_ptr<SkeletalMesh> ResourceManager::LoadSkeletalMesh(const std::string& path, const std::string& textureDirectory)
{
	auto it = sSkeletalMeshCache.find(path);
	if (it != sSkeletalMeshCache.end()) return it->second;

	auto mesh = std::make_shared<SkeletalMesh>();
	if (!mesh->Load(path, textureDirectory)) return nullptr;

	sSkeletalMeshCache[path] = mesh;
	return mesh;
}

/**
 * @brief FBXから読み込んだ不変のキーデータをパス単位で再利用する
 * @param path アニメーションFBXのパス
 * @return 共有クリップ。失敗したアセットはキャッシュせずnullptrを返す
 */
std::shared_ptr<const SkeletalMesh::AnimationClip> ResourceManager::LoadAnimation(const std::string& path)
{
	if (path.empty()) return nullptr;
	const auto found = sAnimationCache.find(path);
	if (found != sAnimationCache.end()) return found->second;

	auto clip = std::make_shared<SkeletalMesh::AnimationClip>(SkeletalMesh::LoadAnimation(path));
	if (!clip->IsValid()) return nullptr;
	sAnimationCache.emplace(path, clip);
	return clip;
}
