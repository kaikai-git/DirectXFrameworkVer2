#pragma once

#include "AnimationBlender.h"
#include "Component.h"
#include "PoseRecord.h"

class HumanoidRig;
struct PoseModifierContext;

/**
 * @brief モデルの差し替えや配置の編集を、次のポーズ計算へ渡すための値
 *
 * モデルを管理するコンポーネントが更新し、Animator は読み取り専用で参照する。
 */
struct AnimationPoseSource
{
	std::shared_ptr<SkeletalMesh> mesh;	///< ポーズの計算と描画に使うモデル
	std::uint64_t modelRevision = 0;	///< 同じモデルの再読み込みも含めて、以前のポーズを区別する番号
	DirectX::SimpleMath::Matrix modelToOwner = DirectX::SimpleMath::Matrix::Identity;	///< モデルの正面と配置を補正して所有者の座標へ移す変換
};

/** @brief アニメーションの再生を管理し、再生中のクリップから最終ポーズを求めるコンポーネント */
class Animator : public Component
{
	DECLARE_COMPONENT(Animator)

public:
	/**
	 * @brief アニメーションの再生・ループ・速度を Inspector で編集し、保存できるように初期化する
	 * @param owner この Animator を取り付ける GameObject
	 */
	explicit Animator(GameObject* owner);
	/** @brief 同じ GameObject で更新順が 0 より大きいコンポーネントには、その更新が始まる前に再生イベントが届く */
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
	 * @param key クリップのキー
	 * @param speed このクリップに掛ける再生速度の倍率
	 */
	void SetAnimation(const std::string& key, float speed = 1.0f);
	/**
	 * @brief 現在のポーズから、指定したクリップの動きへ滑らかに切り替える
	 * @param key 切り替え先のクリップのキー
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
	void SetPlaying(bool playing) { mPlaying = playing; }
	/** @brief 現在の再生位置からクリップの時刻を進める */
	void Play() { SetPlaying(true); }
	/** @brief 現在の再生位置でクリップの時刻を止める */
	void Pause() { SetPlaying(false); }

	/**
	 * @brief キーから、複数のキャラクターで共有できるクリップを取得する
	 * @param key クリップのキー
	 * @return 読み込んだクリップ。未選択または読み込み失敗なら nullptr
	 */
	static std::shared_ptr<const AnimationClip> LoadAnimationClip(const std::string& key);
	/**
	 * @brief 再生中の各クリップの時刻とウェイトを参照する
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
	 * @brief ポーズの計算に使うモデルと配置の更新を受け取る
	 * @param source モデルの所有者が管理する入力。所有者が外れたら参照を失効させる
	 * @return 新しい入力に接続した場合は true
	 */
	bool ConnectPoseSource(const std::shared_ptr<const AnimationPoseSource>& source);
	/** @return 指定されたモデルの入力を使っている場合は true */
	bool IsUsingPoseSource(const AnimationPoseSource& source) const;
	/**
	 * @brief 通常の再生状態を変えず、次のLateUpdateEditorで全ビューに表示するポーズを指定する
	 * @param clip 表示するクリップ
	 * @param time 先頭からの秒数
	 */
	void PreviewPose(const std::shared_ptr<const AnimationClip>& clip, float time);
	/** @return 最後に計算したノードのボーン行列。対応するモデルや計算結果がなければ nullptr */
	const std::vector<DirectX::SimpleMath::Matrix>* GetFinalPose() const;
	/** @return 最後のポーズに結び付いた時刻と配置。未計算なら通し番号は 0 */
	const PoseRecord& GetPoseRecord() const;
	/** @return 最後のポーズを計算したときのモデルからワールド空間への変換 */
	const DirectX::SimpleMath::Matrix& GetPoseRenderWorldMatrix() const { return mPoseRenderWorld; }
	/** @return ポーズを計算できるモデルが登録されているなら true */
	bool HasSkeleton() const;
	/** @return 現在のモデルの保存済みボーンマッピング。未保存または読み込めなかった場合は nullptr */
	std::shared_ptr<const HumanoidRig> GetHumanoidRig() const;
	/**
	 * @brief 最後に計算したポーズから、指定したボーンのワールド行列を取得する
	 * @param nodeName ボーンの名前
	 * @param nodeToWorld 行列の格納先
	 * @param useEvaluatedPlacement true ならポーズと一緒に記録した配置、false なら現在の体の配置を使う
	 * @return 指定のボーンが計算済みなら true
	 */
	bool TryGetNodeWorldMatrix(const std::string& nodeName, DirectX::SimpleMath::Matrix& nodeToWorld,
		bool useEvaluatedPlacement = false) const;
	/**
	 * @brief 最後に計算したボーンの位置と、そのボーンが向く正面を取得する
	 * @param nodeName ボーンの名前
	 * @param position 位置の格納先（ワールド座標）
	 * @param forward 正面を向く単位ベクトルの格納先（ワールド空間）
	 * @param useEvaluatedPlacement true ならポーズと一緒に記録した配置、false なら現在の体の配置を使う
	 * @return 指定のボーンの位置と正面が求まったなら true
	 */
	bool TryGetNodeWorldPose(const std::string& nodeName, DirectX::SimpleMath::Vector3& position,
		DirectX::SimpleMath::Vector3& forward, bool useEvaluatedPlacement = false) const;

private:
	/**
	 * @brief モデルの入力が有効なら、現在の時刻と補正から最終ポーズを確定する
	 * @param deltaTime ポーズ計算に渡された経過時間（秒）
	 * @param isRuntime LateUpdateRuntime()でポーズを計算している場合は true
	 */
	void EvaluatePose(float deltaTime, bool isRuntime);
	/**
	 * @brief 最終ポーズに対応する再生時刻・攻撃区間・配置を記録する
	 * @param mesh ポーズを計算したモデル
	 */
	void RecordPose(const SkeletalMesh& mesh);
	/**
	 * @brief モデルの正面補正と配置を含む、現在のモデルからワールドへの行列を求める
	 * @param source モデルと配置の入力
	 * @return 配置を反映したワールド行列
	 */
	DirectX::SimpleMath::Matrix CalculateRenderWorldMatrix(const AnimationPoseSource& source) const;
	/**
	 * @brief 同じ GameObject のポーズ補正を、補正順に適用する
	 * @param context 補正するポーズと、計算に使うモデルおよび配置
	 */
	void ApplyPoseModifiers(PoseModifierContext& context);
	/** @brief 今回の再生更新で通過したイベントを同じ GameObject のリスナーへ通知する */
	void DispatchAnimationEvents();
	std::weak_ptr<const AnimationPoseSource> mPoseSource;	///< モデルの所有者が外れたら失効するポーズ入力
	std::shared_ptr<const AnimationClip> mPreviewClip;	///< このフレームだけ表示する編集用クリップ
	float mPreviewTime = 0.0f;	///< 編集用クリップの表示時刻（秒）
	std::vector<DirectX::SimpleMath::Matrix> mNodePose;	///< 最終ポーズの、ノード空間からモデルのルート空間へのボーン行列
	PoseRecord mPoseRecord;	///< 最後に計算したポーズに対応する時刻と配置
	std::uint64_t mPoseSerial = 0;	///< モデル差し替えをまたいで増やすポーズの通し番号
	std::uint64_t mEvaluatedModelRevision = 0;	///< 最後のポーズを作ったモデルの版
	DirectX::SimpleMath::Matrix mPoseRenderWorld = DirectX::SimpleMath::Matrix::Identity;	///< 描画パス間で共有する計算時点の配置
	DirectX::SimpleMath::Vector3 mPoseBodyForward = DirectX::SimpleMath::Vector3::Zero;	///< 描画時の視線を求めるために記録する体の正面
	std::vector<SkeletalMesh::NodeTransform> mLocalPose;	///< クリップをブレンドしたローカルポーズ。毎回の確保を避けるため保持する
	AnimationBlender mBlender;       ///< 再生中の時刻とフェード元を含むトラック
	std::string mAnimationKey;       ///< 保存とInspectorで選択したクリップのキー
	float mPlaybackSpeed = 1.0f;     ///< 全トラックに共通の再生倍率
	bool mPlaying = true;            ///< 通常更新でクリップの時刻を進めるか
	bool mLoop = true;               ///< 現在のクリップを先頭へ折り返すか
	float mDebugCrossFadeSeconds = 0.2f; ///< Inspectorで切り替えを確認するときの補間秒数
};
