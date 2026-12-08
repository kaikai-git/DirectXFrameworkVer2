#pragma once

#include "AnimationBlender.h"
#include "AnimationIKSettings.h"
#include "Component.h"
#include "PoseRecord.h"

class HumanoidRig;

/**
 * @brief モデルの差し替えや配置の編集を、次の姿勢評価へ渡すための値
 *
 * モデルを管理するコンポーネントが更新し、Animator は読み取り専用で参照する。
 */
struct AnimationPoseSource
{
	std::shared_ptr<SkeletalMesh> mesh;	///< 姿勢の計算と描画に使うモデル
	std::uint64_t modelRevision = 0;	///< 同じモデルの再読み込みも含めて、以前の姿勢を区別する番号
	DirectX::SimpleMath::Matrix modelToOwner = DirectX::SimpleMath::Matrix::Identity;	///< モデルの正面と配置を補正して所有者の座標へ移す変換
	bool isLimbPreviewEnabled = false;	///< Inspector で設定した腕の補正を使うか
	DirectX::SimpleMath::Vector3 previewWristOffset = DirectX::SimpleMath::Vector3::Zero;	///< プレビュー中に手首をずらす量（ワールド空間）
	float previewWeight = 1.0f;	///< プレビュー中の腕の IK の重み
};

/** @brief アニメーションの再生を管理し、再生中のクリップから完成した骨の姿勢を求めるコンポーネント */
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
	void LateUpdateRuntime(float deltaTime) override;
	void LateUpdateEditor(float deltaTime) override;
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
	 * @brief 再生中の各クリップの時刻と重みを参照する
	 * @return この Animator の再生状態への読み取り専用の参照
	 */
	const AnimationBlender& GetBlender() const { return mBlender; }
	/** @return 現在のクリップの再生時刻（秒）。ループ中はクリップ内の時刻を返す */
	float GetAnimationTime() const { return mBlender.GetTime(); }
	/** @return 全クリップに共通の再生速度の倍率 */
	float GetPlaybackSpeed() const { return mPlaybackSpeed; }
	/** @return 通常更新でクリップの時刻を進める設定なら true */
	bool IsPlaying() const { return mPlaying; }
	/** @return 現在のクリップを終端から先頭へ戻す設定なら true */
	bool IsLooping() const { return mLoop; }

	/**
	 * @brief 姿勢の計算に使うモデルと配置の更新を受け取る
	 * @param source モデルの持ち主が管理する入力。持ち主が外れたら参照を失効させる
	 * @return 新しい入力に接続した場合は true
	 */
	bool ConnectPoseSource(const std::shared_ptr<const AnimationPoseSource>& source);
	/** @return 指定されたモデルの入力を使っている場合は true */
	bool IsUsingPoseSource(const AnimationPoseSource& source) const;
	/** @return 最後に評価したノードの姿勢行列。対応するモデルや評価結果がなければ nullptr */
	const std::vector<DirectX::SimpleMath::Matrix>* GetFinalPose() const;
	/** @return 最後の姿勢に結び付いた時刻と配置。未評価なら通し番号は 0 */
	const PoseRecord& GetPoseRecord() const;
	/** @return 最後の姿勢を評価したときのモデルからワールド空間への変換 */
	const DirectX::SimpleMath::Matrix& GetPoseRenderWorldMatrix() const { return mPoseRenderWorld; }
	/** @return 姿勢を評価できるモデルが登録されているなら true */
	bool HasSkeleton() const;
	/** @return 現在のモデルの保存済み骨対応表。未保存または読み込めなかった場合は nullptr */
	std::shared_ptr<const HumanoidRig> GetHumanoidRig() const;
	/**
	 * @brief 最後に評価した姿勢から、指定した骨のワールド行列を取得する
	 * @param nodeName 骨の名前
	 * @param nodeToWorld 行列の格納先
	 * @param useEvaluatedPlacement true なら姿勢と一緒に記録した配置、false なら現在の体の配置を使う
	 * @return 指定の骨が評価済みなら true
	 */
	bool TryGetNodeWorldMatrix(const std::string& nodeName, DirectX::SimpleMath::Matrix& nodeToWorld,
		bool useEvaluatedPlacement = false) const;
	/**
	 * @brief 最後に評価した骨の位置と、その骨が向く正面を取得する
	 * @param nodeName 骨の名前
	 * @param position 位置の格納先（ワールド座標）
	 * @param forward 正面を向く単位ベクトルの格納先（ワールド空間）
	 * @param useEvaluatedPlacement true なら姿勢と一緒に記録した配置、false なら現在の体の配置を使う
	 * @return 指定の骨の位置と正面が求まったなら true
	 */
	bool TryGetNodeWorldPose(const std::string& nodeName, DirectX::SimpleMath::Vector3& position,
		DirectX::SimpleMath::Vector3& forward, bool useEvaluatedPlacement = false) const;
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
	/** @return 腕の IK で使う骨と、腕を伸ばしてよい割合 */
	const LimbIKSettings& GetLimbIKSettings() const { return mLimbIKSettings; }


private:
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

	/** @brief そのフレームで依頼された視線の目標と可動範囲 */
	struct LookAtRequest
	{
		std::uint64_t frame;	///< 指定されたランタイム更新のフレーム番号
		DirectX::SimpleMath::Vector3 target;	///< 見る位置（ワールド座標）
		float weight;	///< アニメーション本来の向きからの補間率
		LookAtSettings settings;	///< 回す骨と可動範囲
	};

	/** @brief そのフレームで依頼された手首のずれと腕の可動範囲 */
	struct LimbIKRequest
	{
		std::uint64_t frame;	///< 指定されたランタイム更新のフレーム番号
		DirectX::SimpleMath::Vector3 offset;	///< 手首をずらす量（ワールド空間）
		float weight;	///< 手首のずれに掛ける割合
		LimbIKSettings settings;	///< 回す骨と腕を伸ばしてよい割合
	};

	/** @brief モデルの入力が有効なら、現在の時刻と補正から姿勢を完成させる */
	void EvaluatePose();
	/**
	 * @brief 完成した姿勢に対応する再生時刻・攻撃区間・配置を記録する
	 * @param mesh 姿勢を評価したモデル
	 */
	void RecordPose(const SkeletalMesh& mesh);
	/**
	 * @brief モデルの正面補正と配置を含む、現在のモデルからワールドへの行列を求める
	 * @param source モデルと配置の入力
	 * @return 配置を反映したワールド行列
	 */
	DirectX::SimpleMath::Matrix CalculateRenderWorldMatrix(const AnimationPoseSource& source) const;
	/** @brief シークや切り替えの前後で姿勢の連続性を区切る */
	void BreakPoseContinuity();
	/**
	 * @brief 手首が目標へ近づくように腕を曲げ直し、掌の向きを保つ
	 * @param mesh 腕の骨の階層を持つモデル
	 * @param modelToWorld モデルからワールド空間への変換
	 * @param nodePose 補正する姿勢行列
	 * @param wristOffset 手首をずらす量（ワールド空間）
	 * @param weight 手首のずれに掛ける割合
	 */
	void ApplyLimbIK(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& modelToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose, const DirectX::SimpleMath::Vector3& wristOffset, float weight);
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
	std::weak_ptr<const AnimationPoseSource> mPoseSource;	///< モデルの持ち主が外れたら失効する姿勢入力
	std::vector<DirectX::SimpleMath::Matrix> mNodePose;	///< 完成したノード空間からモデルのルート空間への姿勢行列
	PoseRecord mPoseRecord;	///< 最後に評価した姿勢に対応する時刻と配置
	std::uint64_t mPoseSerial = 0;	///< モデル差し替えをまたいで増やす姿勢の通し番号
	std::uint64_t mContinuityId = 0;	///< クリップやモデルの切り替えを区別する番号
	std::uint64_t mEvaluatedModelRevision = 0;	///< 最後の姿勢を作ったモデルの版
	DirectX::SimpleMath::Matrix mPoseRenderWorld = DirectX::SimpleMath::Matrix::Identity;	///< 描画パス間で共有する評価時点の配置
	DirectX::SimpleMath::Vector3 mPoseBodyForward = DirectX::SimpleMath::Vector3::Zero;	///< 描画時の視線を求めるために記録する体の正面
	std::optional<LookAtRequest> mPendingLookAt;	///< 通常更新で受け取り、後更新で消費する視線の指定
	std::optional<LimbIKRequest> mPendingLimbIK;	///< 通常更新で受け取り、後更新で消費する腕の指定
	std::vector<SkeletalMesh::NodeTransform> mLocalPose;	///< クリップを混ぜたローカル姿勢。毎回の確保を避けるため保持する
	LookAtSettings mLookAtSettings;	///< 首と頭の骨、視線の可動範囲
	DirectX::SimpleMath::Vector3 mLookAtTarget = DirectX::SimpleMath::Vector3::Zero;	///< 見る位置（ワールド座標）
	float mLookAtWeight = 0.0f;	///< 最後の視線の補間率。Pause で同じ目標を解き直すときにも使う
	LimbIKSettings mLimbIKSettings;	///< 腕を曲げ直す骨と、腕を伸ばしてよい割合
	DirectX::SimpleMath::Vector3 mLimbIKWristOffset = DirectX::SimpleMath::Vector3::Zero;	///< 手首をずらす量（ワールド空間）
	float mLimbIKWeight = 0.0f;	///< 最後に適用した腕の IK の重み。Pause で同じ指定を使う
	AnimationBlender mBlender;       ///< 再生中の時刻とフェード元を含むトラック
	std::string mAnimationKey;       ///< 保存とInspectorで選択したクリップの登録名
	float mPlaybackSpeed = 1.0f;     ///< 全トラックに共通の再生倍率
	bool mPlaying = true;            ///< 通常更新でクリップの時刻を進めるか
	bool mLoop = true;               ///< 現在のクリップを先頭へ折り返すか
	float mDebugCrossFadeSeconds = 0.2f; ///< Inspectorで切り替えを確認するときの補間秒数
};
