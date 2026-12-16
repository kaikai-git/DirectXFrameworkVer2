#pragma once
#include <atomic>
#include <exception>
#include <memory>
#include <nlohmann/json.hpp>
#include <stop_token>
#include <thread>

class Scene;

/**
 * @brief 次のシーンのGameObjectとComponentを、ロード画面の裏でワーカーから生成する
 *
 * 生成中のシーンはまだ現在のシーンではなく、ワーカーの動作中はメインスレッドから触らない。

 */
class SceneBuilder
{
public:
	SceneBuilder() = default;
	/** @brief 生成中でもワーカーの終了を待ち、作りかけのシーンを破棄する */
	~SceneBuilder();
	SceneBuilder(const SceneBuilder&) = delete;
	SceneBuilder& operator=(const SceneBuilder&) = delete;

	/**
	 * @brief ワーカーを起動し、渡したシーンへGameObjectの生成を始める
	 * @param scene 生成先のシーン。読み込むJSONのパスはこのシーンから取得する
	 */
	void Begin(std::unique_ptr<Scene> scene);
	/**
	 * @brief ワーカーへ中断を要求して終了を待ち、作りかけまたは未受け取りのシーンを破棄する
	 *
	 * 生成中の1個のGameObjectが終わるまで待つため、すぐには戻らない場合がある。
	 * シーンの破棄は呼び出したスレッドで行うので、メインスレッドから呼ぶこと。
	 */
	void Cancel();
	bool IsFinished() const { return mIsFinished.load(); }
	/**
	 * @brief 生成の進み具合を返す
	 *
	 * 生成を終えたGameObjectの数をシーン内の全GameObjectの数で割った値。
	 * @return 0～1の割合。1になるのは完了した後だけ
	 */
	float GetProgress() const { return mProgress.load(); }
	/**
	 * @brief 完成したシーンを受け取る
	 *
	 * 生成中に例外が起きていた場合は、同期で読み込んだときと同じエラーになるよう、ここで投げ直す。
	 * @return 生成したシーン。完了前や受け取り済みならnullptr
	 */
	std::unique_ptr<Scene> TakeBuiltScene();

	/**
	 * @brief 現在のスレッドが、ワーカーとしてGameObjectを生成している最中かを返す
	 *
	 * Componentのコンストラクタなど生成中に呼ばれる処理が、メインスレッド専用の処理を避けるために使う。
	 * @return 生成中のワーカーならtrue。メインスレッドでは常にfalse
	 */
	static bool IsBuildingOnThisThread();

private:
	/**
	 * @brief ワーカーの本体。シーンJSONを解析し、GameObjectの生成を行う
	 * @param stopToken 中断要求の確認に使う
	 */
	void Run(const std::stop_token& stopToken);
	/**
	 * @brief GameObjectを順に生成し、生成を終えた数で進捗を更新する
	 * @param stopToken 中断要求の確認に使う
	 * @param sceneJson シーン保存形式のJSON
	 */
	void Build(const std::stop_token& stopToken, const nlohmann::json& sceneJson);

	std::jthread mWorker;					// GameObjectを生成するスレッド
	std::unique_ptr<Scene> mScene;			// 生成中または完成したシーン。ワーカーの動作中はワーカーだけが触る
	std::exception_ptr mError;				// 生成中に起きた例外。TakeBuiltSceneでメインスレッドから投げ直す
	std::atomic<float> mProgress = 0.0f;	// 生成を終えたGameObjectの割合（0～1）
	std::atomic<bool> mIsFinished = false;	// 生成が終わったか。trueになった後は、メインスレッドがmSceneとmErrorを読んでよい
};
