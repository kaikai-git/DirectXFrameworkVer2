#pragma once

#include "AnimationBlender.h"
#include "AnimationIKSettings.h"
#include "Component.h"

/** @brief アニメーションの再生を管理し、再生中のクリップから骨の姿勢を求めるコンポーネント */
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

	/**
	 * @brief 現在の再生位置で骨の姿勢を求め、待機中の腕の IK と顔向けの指定を一度使う
	 * @param mesh 姿勢を求めるモデル
	 * @param modelToWorld 正面補正と配置を含むモデルからワールド空間への変換
	 * @param nodePose ノード空間からモデルのルート空間への姿勢行列の格納先
	 */
	void EvaluatePose(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& modelToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose);
	/**
	 * @brief 次に姿勢を求めるときに首と頭を目標へ向ける
	 * @param targetPosition 見る位置（ワールド座標）
	 * @param weight アニメーション本来の向きから目標の向きへの補間率（0～1）
	 * @param settings 回す骨と可動範囲
	 */
	void SetLookAt(const DirectX::SimpleMath::Vector3& targetPosition, float weight, const LookAtSettings& settings);
	/**
	 * @brief 次に姿勢を求めるときに腕を曲げ直し、手首を指定量だけずらす
	 * @param wristOffset アニメーションの手首の位置からずらす量（ワールド空間）
	 * @param weight ずらす量に掛ける割合（0～1）
	 * @param settings 回す骨と腕を伸ばしてよい割合
	 */
	void SetLimbIK(const DirectX::SimpleMath::Vector3& wristOffset, float weight, const LimbIKSettings& settings);
	/**
	 * @brief 現在の骨の設定で、次の姿勢に適用する手首のずれを指定する
	 * @param wristOffset アニメーションの手首の位置からずらす量（ワールド空間）
	 * @param weight ずらす量に掛ける割合（0～1）
	 */
	void SetLimbIKOffset(const DirectX::SimpleMath::Vector3& wristOffset, float weight);
	/** @return 腕の IK で使う骨と、腕を伸ばしてよい割合 */
	const LimbIKSettings& GetLimbIKSettings() const { return mLimbIKSettings; }

	/**
	 * @brief バインド姿勢を基準に、ノードのローカル空間で体の正面に当たる軸を求める
	 * @param mesh バインド姿勢を持つモデル
	 * @param nodeIndex ノード番号
	 * @param bodyForward 体の正面を表す水平な単位ベクトル（ワールド空間）
	 * @param worldToRoot ワールド空間からモデルのルート空間への変換
	 * @return ノードのローカル空間での正面方向。拡大率によっては単位ベクトルにならない
	 */
	static DirectX::SimpleMath::Vector3 CalculateNodeLocalForward(const SkeletalMesh& mesh, int nodeIndex,
		const DirectX::SimpleMath::Vector3& bodyForward, const DirectX::SimpleMath::Matrix& worldToRoot);

private:
	/**
	 * @brief 手首が目標へ近づくように腕を曲げ直し、掌の向きを保つ
	 * @param mesh 腕の骨の階層を持つモデル
	 * @param modelToWorld モデルからワールド空間への変換
	 * @param nodePose 補正する姿勢行列
	 */
	void ApplyLimbIK(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& modelToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose);
	/**
	 * @brief 可動範囲内で首と頭に回転を分担させ、目標へ視線を向ける
	 * @param mesh 首と頭の骨の階層を持つモデル
	 * @param modelToWorld モデルからワールド空間への変換
	 * @param nodePose 補正する姿勢行列
	 */
	void ApplyLookAt(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& modelToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose);
	/** @brief 今回の再生更新で通過したイベントを同じ GameObject の受け取り側へ通知する */
	void DispatchAnimationEvents();
	/**
	 * @brief シークや再生状態の切り替えで、前後の姿勢を区別する必要があることを描画側に伝える
	 * @param updateSkin true なら次の描画で姿勢も計算し直す
	 */
	void InvalidatePose(bool updateSkin);
	std::vector<SkeletalMesh::NodeTransform> mLocalPose;	///< クリップを混ぜたローカル姿勢。毎回の確保を避けるため保持する
	LookAtSettings mLookAtSettings;	///< 首と頭の骨、視線の可動範囲
	DirectX::SimpleMath::Vector3 mLookAtTarget = DirectX::SimpleMath::Vector3::Zero;	///< 見る位置（ワールド座標）
	float mLookAtWeight = 0.0f;	///< 視線の補間率。姿勢の評価後は 0 に戻す
	LimbIKSettings mLimbIKSettings;	///< 腕を曲げ直す骨と、腕を伸ばしてよい割合
	DirectX::SimpleMath::Vector3 mLimbIKWristOffset = DirectX::SimpleMath::Vector3::Zero;	///< 手首をずらす量（ワールド空間）
	float mLimbIKWeight = 0.0f;	///< 腕の IK の重み。姿勢の評価後は 0 に戻す
	AnimationBlender mBlender;       ///< 再生中の時刻とフェード元を含むトラック
	std::string mAnimationKey;       ///< 保存とInspectorで選択したクリップの登録名
	float mPlaybackSpeed = 1.0f;     ///< 全トラックに共通の再生倍率
	bool mPlaying = true;            ///< 通常更新でクリップの時刻を進めるか
	bool mLoop = true;               ///< 現在のクリップを先頭へ折り返すか
	float mDebugCrossFadeSeconds = 0.2f; ///< Inspectorで切り替えを確認するときの補間秒数
};
