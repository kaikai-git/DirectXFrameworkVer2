#pragma once
#include <atomic>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

/** @brief 先読みするモデル1個分の情報 */
struct PreloadModel
{
	std::string path;			// ResourceManagerのキーになるファイルパス
	bool isSkeletal = false;	// SkeletalMeshとして読み込むか
	std::uintmax_t weight = 0;	// 進捗の重み。読み込み時間におおむね比例するファイルサイズを使う
};

/**
 * @brief 次のシーンで使う重いアセットを、ロード画面の裏でワーカーからキャッシュへ読み込む
 *
 * GameObjectの生成は現在のシーンやシングルトンに依存するためワーカーでは行わない。
 * シーンの生成はこの後、キャッシュを使ってメインスレッドが暗転中に同期で行う。
 *
 * ResourceManagerとShaderはロックを持たないため、ワーカーの動作中はメインスレッドから読み込みを行ってはならない。
 * ロード画面で使う画像やシェーダーは、Beginを呼ぶ前に読み込んでおくこと。
 */
class ScenePreloader
{
public:
	ScenePreloader() = default;
	/** @brief 読み込み中でもワーカーの終了を待ってから破棄する */
	~ScenePreloader();
	ScenePreloader(const ScenePreloader&) = delete;
	ScenePreloader& operator=(const ScenePreloader&) = delete;

	/**
	 * @brief ワーカーを起動して先読みを始める
	 * @param sceneJsonPath 次のシーンのJSONファイル
	 */
	void Begin(const std::string& sceneJsonPath);
	/**
	 * @brief ワーカーへ中断を要求し、終了を待つ。完了済みならスレッドの後始末だけを行う
	 *
	 * 読み込み中の1ファイルが終わるまで待つため、すぐには戻らない場合がある。
	 */
	void Cancel();
	bool IsFinished() const { return mIsFinished.load(); }
	/** @brief 先読みの進み具合を返す @return 0～1の割合。1になるのは完了した後だけ */
	float GetProgress() const { return mProgress.load(); }

	/**
	 * @brief シーンJSONから、読み込みに時間のかかるモデルを重複なく集める
	 *
	 * プレハブのインスタンスも展開済みの状態でシーンJSONに保存されているため、プレハブファイルは読まない。
	 * 見落としたアセットは暗転中のシーン生成で読み込まれるので、画面には影響しない。
	 * @param sceneJson シーン保存形式のJSON
	 * @return 先読みするモデルの一覧。AssetRegistryに無いキーは含まない
	 */
	static std::vector<PreloadModel> CollectModels(const nlohmann::json& sceneJson);

private:
	/**
	 * @brief ワーカーの本体。シーンJSONを解析し、参照するアセットをキャッシュへ読み込む
	 * @param stopToken 中断要求の確認に使う
	 * @param sceneJsonPath シーンJSONのパス
	 */
	void Run(const std::stop_token& stopToken, const std::string& sceneJsonPath);
	/**
	 * @brief シェーダーとモデルを順にキャッシュへ読み込み、進捗を更新する
	 * @param stopToken 中断要求の確認に使う
	 * @param sceneJson シーン保存形式のJSON
	 */
	void LoadAssets(const std::stop_token& stopToken, const nlohmann::json& sceneJson);

	std::jthread mWorker;					// アセットを読み込むスレッド
	std::atomic<float> mProgress = 0.0f;	// 先読みの進み具合（0～1）
	std::atomic<bool> mIsFinished = false;	// 先読みが終わったか
};
