#include "ResourceManager.h"
#include "AnimationEvent.h"
#include "System/Animation/HumanoidRig.h"
#include <cassert>
#include <filesystem>
#include <utility>

// static メンバの定義
std::map<std::string, std::shared_ptr<Texture>> ResourceManager::sTextureCache;
std::map<std::string, std::shared_ptr<StaticMesh>> ResourceManager::sStaticMeshCache;
std::map<std::string, std::shared_ptr<SkeletalMesh>> ResourceManager::sSkeletalMeshCache;
std::map<std::string, std::shared_ptr<const AnimationClip>> ResourceManager::sAnimationCache;
std::mutex ResourceManager::sCacheMutex;

/** @brief 共有リソースのキャッシュ操作とモデルに対応するリグの読み込み処理をまとめる */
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

	/**
	 * @brief モデルと同じフォルダ内のボーンマッピングを読み込み、ボーンの割り当てと、Inspector に表示する読み込み状態・モデル内で特定できなかったボーン名を返す
	 * @param modelPath モデルファイルのパス
	 * @param mesh ノード名を検証するための読み込み済みモデル
	 * @return モデルと一緒に公開する読み取り専用のデータ
	 * @details
	 * - ファイルがない場合や読めない場合は、それぞれの状態を記録し、Inspector 用の候補を推測する。
	 * - ファイルを読めた場合は、モデル内で一意に特定できない名前を役割ごとに記録する。
	 */
	std::shared_ptr<const HumanoidRigAsset> LoadHumanoidRigAsset(const std::string& modelPath, const SkeletalMesh& mesh)
	{
		const std::string filePath = HumanoidRig::MakeFilePath(modelPath);
		std::error_code error;
		const bool exists = std::filesystem::exists(filePath, error);
		HumanoidRig rig;
		if (error || !exists || !rig.Load(filePath))
		{
			// Inspector が「まだ保存していない」と「保存済みファイルを読めない」を区別できるようにする。
			const HumanoidRigFileStatus status = !error && !exists ? HumanoidRigFileStatus::Missing : HumanoidRigFileStatus::Failed;
			return std::make_shared<const HumanoidRigAsset>(
				HumanoidRigAsset{filePath, status, std::make_shared<const HumanoidRig>(HumanoidRig::Guess(mesh)), {}});
		}

		HumanoidRig verified;
		std::map<HumanBone, std::string> unresolvedNodes;
		for (const auto& [role, name] : rig.GetAssignments())
		{
			// Animator には安全に引ける名前を渡し、元の名前は Inspector で修正箇所が分かるように残す。
			if (mesh.HasUniqueNodeName(name)) verified.SetNodeName(role, name);
			else unresolvedNodes.emplace(role, name);
		}

		return std::make_shared<const HumanoidRigAsset>(
			HumanoidRigAsset{filePath, HumanoidRigFileStatus::Loaded,
				std::make_shared<const HumanoidRig>(std::move(verified)), std::move(unresolvedNodes)});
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
 * @details
 * - 別のフォルダから同じ画像を参照する相対パスを正規化してキャッシュを検索する
 * - 未登録なら画像を読み込み、成功したテクスチャだけをキャッシュする
 */
std::shared_ptr<Texture> ResourceManager::LoadTexture(const std::string& path)
{
	const std::string key = std::filesystem::path(path).lexically_normal().generic_string();
	return FindOrLoad(sTextureCache, sCacheMutex, key, [&key]() -> std::shared_ptr<Texture>
		{
			auto texture = std::make_shared<Texture>();
			// モデル側で代替画像に切り替えられるよう、失敗時は空のテクスチャを返さない。
			if (!texture->Load(key)) return nullptr;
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
 * @details
 * - キャッシュに無ければファイルを解析し、成功したメッシュとボーンマッピングだけをキャッシュに公開する
 * - キャッシュにあった場合は成功を、読み込んだ場合は解析時の結果を呼び出し側へ返す
 */
std::shared_ptr<SkeletalMesh> ResourceManager::LoadSkeletalMesh(const std::string& path, const std::string& textureDirectory,
	SkeletalModelLoadStatus* outStatus)
{
	SkeletalModelLoadStatus status = SkeletalModelLoadStatus::Loaded;
	std::shared_ptr<SkeletalMesh> loaded = FindOrLoad(sSkeletalMeshCache, sCacheMutex, path, [&path, &textureDirectory, &status]() -> std::shared_ptr<SkeletalMesh>
		{
			auto mesh = std::make_shared<SkeletalMesh>();
			status = mesh->LoadWithStatus(path, textureDirectory);
			if (status != SkeletalModelLoadStatus::Loaded) return nullptr;
			// キャッシュがモデルを他のスレッドに返す前に、モデルとボーンマッピングを同じ組として完成させる。
			mesh->SetHumanoidRigAsset(LoadHumanoidRigAsset(path, *mesh));
			return mesh;
		});
	if (outStatus) *outStatus = status;
	return loaded;
}

/**
 * @details
 * - 編集された役割のノード名を、モデル内で一意に特定できるか確かめる。
 * - ボーンマッピングを .rig.json に書き、保存が成功してから新しい値を公開する。
 */
bool ResourceManager::SaveHumanoidRig(SkeletalMesh& mesh, const HumanoidRig& rig)
{
	const std::shared_ptr<const HumanoidRigAsset> current = mesh.GetHumanoidRigAsset();
	if (!current) return false;

	for (const auto& [role, name] : rig.GetAssignments())
	{
		// 名前がモデルから引けないと Animator が役割を使えないため、ファイルを書き換える前に検証する。
		if (!mesh.HasUniqueNodeName(name)) return false;
	}
	const auto saved = std::make_shared<const HumanoidRigAsset>(
		HumanoidRigAsset{current->filePath, HumanoidRigFileStatus::Loaded, std::make_shared<const HumanoidRig>(rig), {}});
	if (!saved->rig->Save(current->filePath)) return false;

	// 以前のボーンマッピングを参照中の呼び出し元が、そのボーンマッピングを最後まで読み取れるように共有ポインタごと差し替える。
	mesh.SetHumanoidRigAsset(saved);
	return true;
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
