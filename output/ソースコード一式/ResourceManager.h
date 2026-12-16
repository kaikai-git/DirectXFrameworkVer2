#pragma once
#include <memory>
#include <map>
#include <mutex>
#include <string>
#include "Texture.h"
#include "StaticMesh.h"
#include "SkeletalMesh.h"

class HumanoidRig;

// ロード画面の裏でワーカーがシーンを生成するため、キャッシュはメインスレッドとワーカーの両方から使われる。
// mapの読み書きはsCacheMutexで守り、時間のかかるファイルの読み込みはロックの外で行う（SceneBuilder参照）。
class ResourceManager
{
private:
	static std::map<std::string, std::shared_ptr<Texture>> sTextureCache;
	static std::map<std::string, std::shared_ptr<StaticMesh>> sStaticMeshCache;
	static std::map<std::string, std::shared_ptr<SkeletalMesh>> sSkeletalMeshCache;
	static std::map<std::string, std::shared_ptr<const AnimationClip>> sAnimationCache;
	static std::mutex sCacheMutex;	// 4つのキャッシュのmapを、スレッドをまたいだ同時アクセスから守る

public:
	/** @brief Deviceを破棄する前に、キャッシュが保持するGPUリソースを解放する */
	static void Clear();

	/**
	 * @brief 同じ画像を複数のモデルやUIで共有する
	 * @param path 画像ファイルのパス
	 * @return 読み込んだテクスチャ。読み込みに失敗した場合はnullptr
	 */
	static std::shared_ptr<Texture> LoadTexture(const std::string& path);

	/** @brief 静的メッシュを読み込み、パス単位でキャッシュする */
	static std::shared_ptr<StaticMesh> LoadStaticMesh(const std::string& path, const std::string& textureDirectory);

	/**
	 * @brief スケルタルメッシュを読み込み、パス単位でキャッシュする
	 * @param path モデルファイルのパス
	 * @param textureDirectory 外部テクスチャを検索するディレクトリ
	 * @param outStatus 解析失敗やメッシュの欠落を区別する読み込み結果。不要ならnullptr
	 * @return 読み込んだスケルタルメッシュ。失敗時はnullptr
	 */
	static std::shared_ptr<SkeletalMesh> LoadSkeletalMesh(const std::string& path, const std::string& textureDirectory,
		SkeletalModelLoadStatus* outStatus = nullptr);

	/**
	 * @brief モデル横の .rig.json にボーンマッピングを保存し、同じモデルを使う全インスタンスへ公開する
	 * @param mesh ResourceManager が読み込み、Inspector が編集中のモデル
	 * @param rig そのモデルのノード名を使ったボーンマッピング
	 * @return ファイルへの保存と共有するボーンマッピングの更新が成功した場合は true
	 * @details Inspector と同じメインスレッドから呼ぶ。
	 */
	static bool SaveHumanoidRig(SkeletalMesh& mesh, const HumanoidRig& rig);

	/**
	 * @brief アニメーションクリップを一度だけ読み込み、全描画インスタンスで共有する
	 *
	 * 動作切替中のFBX再解析と大量のキーデータのコピーを避ける。
	 * 再生時刻は描画コンポーネント側に保持し、同じクリップを使う描画インスタンスごとに再生位置を独立させる。
	 */
	static std::shared_ptr<const AnimationClip> LoadAnimation(const std::string& path);
};
