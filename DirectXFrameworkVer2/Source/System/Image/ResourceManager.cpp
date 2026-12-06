#include "ResourceManager.h"
#include "AnimationEvent.h"
#include <cassert>
#include <utility>

// static メンバの定義
std::map<std::string, std::shared_ptr<Texture>> ResourceManager::sTextureCache;
std::map<std::string, std::shared_ptr<StaticMesh>> ResourceManager::sStaticMeshCache;
std::map<std::string, std::shared_ptr<SkeletalMesh>> ResourceManager::sSkeletalMeshCache;
std::map<std::string, std::shared_ptr<const AnimationClip>> ResourceManager::sAnimationCache;
std::mutex ResourceManager::sCacheMutex;

namespace
{
	/**
	 * @brief キャッシュから共有リソースを探し、無ければ読み込んで登録する
	 * @param cache 探す対象のキャッシュ
	 * @param cacheMutex キャッシュのmapを守るmutex
	 * @param path キャッシュのキーになるファイルパス
	 * @param load キャッシュに無かった場合に呼ぶ読み込み処理。失敗時はnullptrを返す
	 * @return 共有リソース。読み込みに失敗した場合はnullptr
	 */
	template<typename T, typename LoadFunction>
	std::shared_ptr<T> FindOrLoad(
		std::map<std::string, std::shared_ptr<T>>& cache,
		std::mutex& cacheMutex,
		const std::string& path,
		LoadFunction load)
	{
		{
			std::lock_guard<std::mutex> lock(cacheMutex);
			const auto found = cache.find(path);
			if (found != cache.end()) return found->second;
		}

		// モデルの解析は1ファイルで数秒かかることがあるため、ロックを外して読み込む。
		// ロックしたままだと、ロード画面を描画するメインスレッドが別のリソースを求めたときに、この読み込みが終わるまで止まってしまう。
		std::shared_ptr<T> loaded = load();
		if (!loaded) return nullptr;

		std::lock_guard<std::mutex> lock(cacheMutex);
		// ロックを外している間に別のスレッドが同じパスを登録していた場合は、そちらを返して全員が同じインスタンスを共有する。
		// こちらの読み込みは無駄になるが、同じファイルを同時に求めることはまれなので、待ち合わせの仕組みより単純さを優先する。
		return cache.try_emplace(path, std::move(loaded)).first->second;
	}
}

/** @brief Deviceを破棄する前に、キャッシュが保持するGPUリソースを解放する */
void ResourceManager::Clear()
{
	std::lock_guard<std::mutex> lock(sCacheMutex);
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
	return FindOrLoad(sTextureCache, sCacheMutex, path, [&path]
		{
			auto texture = std::make_shared<Texture>();
			// テクスチャロード
			bool sts = texture->Load(path);
			assert(sts == true);
			return texture;
		});
}

/**
 * @brief 静的メッシュをパス単位で再利用し、形状データの重複ロードを防ぐ
 * @param path モデルファイルのパス
 * @param textureDirectory 外部テクスチャを検索するディレクトリ
 * @return キャッシュに保持する共有メッシュ
 */
std::shared_ptr<StaticMesh> ResourceManager::LoadStaticMesh(const std::string& path, const std::string& textureDirectory)
{
	return FindOrLoad(sStaticMeshCache, sCacheMutex, path, [&path, &textureDirectory]
		{
			auto mesh = std::make_shared<StaticMesh>();
			mesh->Load(path, textureDirectory);
			return mesh;
		});
}

/**
 * @brief スケルタルメッシュを読み込み、パス単位で再利用する
 * @param path モデルファイルのパス
 * @param textureDirectory 外部テクスチャを検索するディレクトリ
 * @return 読み込んだ共有メッシュ。読込失敗時はnullptr
 */
std::shared_ptr<SkeletalMesh> ResourceManager::LoadSkeletalMesh(const std::string& path, const std::string& textureDirectory)
{
	return FindOrLoad(sSkeletalMeshCache, sCacheMutex, path, [&path, &textureDirectory]() -> std::shared_ptr<SkeletalMesh>
		{
			auto mesh = std::make_shared<SkeletalMesh>();
			if (!mesh->Load(path, textureDirectory)) return nullptr;
			return mesh;
		});
}

/**
 * @brief FBXから読み込んだ不変のキーデータをパス単位で再利用する
 * @param path アニメーションFBXのパス
 * @return 共有クリップ。失敗したアセットはキャッシュせずnullptrを返す
 *
 * クリップの隣にあるイベントのJSONも一緒に読み込む。イベントもクリップ単位で共有されるため、
 * エディターで編集すると同じクリップを再生中の全キャラクターへすぐに反映される。
 */
std::shared_ptr<const AnimationClip> ResourceManager::LoadAnimation(const std::string& path)
{
	if (path.empty()) return nullptr;
	return FindOrLoad(sAnimationCache, sCacheMutex, path, [&path]() -> std::shared_ptr<const AnimationClip>
		{
			auto clip = std::make_shared<AnimationClip>(SkeletalMesh::LoadAnimation(path));
			if (!clip->IsValid()) return nullptr;
			// イベントを置いていないクリップにもエディターから追加できるよう、ファイルが無くても空の一覧を持たせる。
			clip->events = std::make_shared<AnimationEventTable>(AnimationEventTable::MakeFilePath(path), static_cast<float>(clip->GetDurationSeconds()));
			clip->events->Load();
			return clip;
		});
}
