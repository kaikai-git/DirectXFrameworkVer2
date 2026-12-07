#pragma once

#include "AnimationBlender.h"
#include "Component.h"

/** @brief SkeletalMeshRenderer が描画するモデルのアニメーションを管理する。両方のコンポーネントを同じ GameObject に付けて使う */
class Animator : public Component
{
	DECLARE_COMPONENT(Animator)

public:
	/**
	 * @brief アニメーションの再生・ループ・速度を Inspector で編集し、保存できるように初期化する
	 * @param owner この Animator を取り付ける GameObject
	 */
	explicit Animator(GameObject* owner);
	/** @brief 同じ GameObject で更新順が 0 より大きい部品には、その更新が始まる前に再生イベントが届く */
	void UpdateRuntime() override;
	/** @brief プレビュー再生中だけ時刻を進め、効果音はゲーム内の聴覚に通知せず試聴する */
	void UpdateEditor(float deltaTime) override;
	void DebugComponent() override;
	nlohmann::json SaveComponent() override;
	void LoadComponent(const nlohmann::json& data) override;

	/**
	 * @brief 指定したクリップにすぐ切り替え、再生位置を先頭に戻す
	 * @param key クリップの登録名
	 * @param speed このクリップに掛ける再生速度の倍率
	 */
	void SetAnimation(const std::string& key, float speed = 1.0f);
	/**
	 * @brief 現在の姿勢から、指定したクリップの動きへ滑らかに切り替える
	 * @param key 切り替え先のクリップの登録名
	 * @param duration 切り替えにかける秒数。0 以下ならすぐに切り替える
	 * @param speed 切り替え先のクリップに掛ける再生速度の倍率
	 */
	void BlendToAnimation(const std::string& key, float duration, float speed = 1.0f);
	/**
	 * @brief 指定した位置までクリップを移動する。飛ばした区間のイベントは通知しない
	 * @param phase クリップの先頭を 0、終端を 1 とした位置
	 */
	void SetAnimationPhase(float phase);
	/**
	 * @brief 現在のクリップだけの再生速度を変える
	 * @param speed 全クリップ共通の再生速度に掛ける倍率。0 以下ならこのクリップの時刻は進まない
	 */
	void SetAnimationSpeed(float speed) { mBlender.SetSpeed(speed); }
	/**
	 * @brief 現在のクリップが終端に達したときの動作を選ぶ
	 * @param loop true なら先頭に戻り、false なら終端で止まる
	 */
	void SetLoop(bool loop) { mLoop = loop; }
	/**
	 * @brief 再生位置を保ったまま、通常更新でクリップの時刻を進めるかを切り替える
	 * @param playing true で再生、false で一時停止
	 */
	void SetPlaying(bool playing);
	/** @brief 現在の再生位置からクリップの時刻を進める */
	void Play() { SetPlaying(true); }
	/** @brief 現在の再生位置でクリップの時刻を止める */
	void Pause() { SetPlaying(false); }

	/**
	 * @brief 登録名から、複数のキャラクターで共有できるクリップを取得する
	 * @param key クリップの登録名
	 * @return 読み込んだクリップ。未選択または読み込み失敗なら nullptr
	 */
	static std::shared_ptr<const AnimationClip> LoadAnimationClip(const std::string& key);
	/**
	 * @brief 描画する姿勢を求めるために、各クリップの時刻と重みを参照する
	 * @return この Animator の再生状態への読み取り専用の参照
	 */
	const AnimationBlender& GetBlender() const { return mBlender; }
	/** @return 全クリップに共通の再生速度の倍率 */
	float GetPlaybackSpeed() const { return mPlaybackSpeed; }
	/** @return 通常更新でクリップの時刻を進める設定なら true */
	bool IsPlaying() const { return mPlaying; }
	/** @return 現在のクリップを終端から先頭へ戻す設定なら true */
	bool IsLooping() const { return mLoop; }

private:
	/** @brief 今回の再生更新で通過したイベントを同じ GameObject の受け取り側へ通知する */
	void DispatchAnimationEvents();
	/**
	 * @brief シークや再生状態の切り替えで、前後の姿勢を区別する必要があることを描画側に伝える
	 * @param updateSkin true なら次の描画で姿勢も計算し直す
	 */
	void InvalidatePose(bool updateSkin);
	AnimationBlender mBlender;       ///< 再生中の時刻とフェード元を含むトラック
	std::string mAnimationKey;       ///< 保存とInspectorで選択したクリップの登録名
	float mPlaybackSpeed = 1.0f;     ///< 全トラックに共通の再生倍率
	bool mPlaying = true;            ///< 通常更新でクリップの時刻を進めるか
	bool mLoop = true;               ///< 現在のクリップを先頭へ折り返すか
	float mDebugCrossFadeSeconds = 0.2f; ///< Inspectorで切り替えを確認するときの補間秒数
};
