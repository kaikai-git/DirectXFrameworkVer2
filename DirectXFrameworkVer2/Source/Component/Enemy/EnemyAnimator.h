#pragma once
#include "Component.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>

class Animator;
class EnemyAIBlackBoard;
class EnemyAIController;
class EnemyMover;
class EnemyPeekPlanner;
class Transform;
struct PosedClipTime;

/**
 * @brief 敵AIの状態と移動状況に応じてアニメーションを切り替え、首と頭を注目対象へ向ける
 *
 * 調理中の包丁の音は、調理クリップ（Warden_Kitchen_Work_Loop_v26）のPlaySEイベントとしてクリップの隣のJSONに置いてあり、
 * AnimationEventSoundが鳴らす。時刻は鉈のボーン（prop_cleaver）が振り上げた後に最も低くなるフレームで、
 * 1ループに4回あるため、CuttingAとCuttingBを交互に置けばループをまたいでも交互の順が崩れない。
 * 同じ時刻にはChopイベントも置いてあり、EnemyAttackがそれを受けてChop Target（まな板の肉）の傷口から血を出させる。
 * 調理アニメーションを別のクリップへ差し替えた場合は、そのクリップに両方のイベントを置き直す必要がある。
 */
class EnemyAnimator : public Component
{
	DECLARE_COMPONENT(EnemyAnimator)

private:
	EnemyAIController* mEnemyAIController = nullptr;
	EnemyMover* mEnemyMover = nullptr;
	EnemyPeekPlanner* mEnemyPeekPlanner = nullptr;	//覗き込みの計画。付いていない敵は覗き込まないので、覗き込みのクリップも再生しない
	std::string mIdleAnimationKey = "Warden_Idle_v26";
	std::string mWalkAnimationKey = "Warden_DragWalk_v30";
	std::string mRunAnimationKey = "Warden_DragStride_v30";
	std::string mAttackAnimationKey = "Warden_Player_Overhead_v26";
	std::array<std::string, 3> mPlayerAttackAnimationKeys;
	std::size_t mNextPlayerAttackIndex = 0;	///< 次の対プレイヤー攻撃で最初に調べるクリップの位置
	std::string mActiveAttackAnimationKey;	///< 攻撃開始時に選んだクリップ。攻撃中のポーズ判定にも同じキーを使う
	std::string mCookAnimationKey = "Warden_Kitchen_Work_Loop_v26";
	std::string mCurrentAnimationKey;
	std::uint64_t mSwingStartSerial = 0;	///< 同じクリップを連続再生したとき前の振りの終端を読まないための描画番号
	bool mWarnedInvalidAttack = false;	///< 無効な攻撃設定を追跡中に毎フレーム警告しないための印
	float mCrossFadeSeconds = 0.25f;		//待機・歩き・走り・調理を切り替えるときに前のモーションから補間する秒数
	float mAttackCrossFadeSeconds = 0.1f;	//攻撃へ切り替えるときの補間秒数。長いと振りかぶりが遅れて見えるため短くする
	// クリップごとの再生速度の倍率。AnimatorのPlayback Speed（全クリップ共通）と掛け合わせる。
	// 歩き・走りは移動の速さに足運びを合わせるために使い、足音のイベントも同じ速さで鳴る。
	float mIdleAnimationSpeed = 1.0f;
	float mWalkAnimationSpeed = 1.0f;
	float mRunAnimationSpeed = 1.0f;
	float mAttackAnimationSpeed = 1.0f;	//振り全体の倍率。判定区間と終了は同じクリップに従う
	float mCookAnimationSpeed = 1.0f;	//包丁の音はクリップのイベントなので、変えても振り下ろしと音はずれない

	float mLookBlendSpeed = 4.0f;		//アニメーション本来の向きと注目対象の向きを切り替える速さ（1/秒）
	float mLookFollowSpeed = 6.0f;		//見ている位置が注目対象の移動へ追いつく速さ（1/秒）
	float mSuspicionForFullLook = 0.5f;	//警戒前の状態でプレイヤーへ完全に顔を向ける疑念度。これより低いと疑念度に応じて少しだけ向ける
	float mLookWeight = 0.0f;			//現在の視線制御の補間率（0～1）
	DirectX::SimpleMath::Vector3 mLookPosition = DirectX::SimpleMath::Vector3::Zero; //現在見ている位置（ワールド座標）
	GameObject* mEyeSearchedPlayer = nullptr;	//目の位置を探し終えたプレイヤー。プレイヤーが替わったときだけ探し直す
	Transform* mPlayerEyeTransform = nullptr;	//プレイヤーの目の位置にある一人称カメラのTransform

	/** @brief AI の状態と移動経路から、そのフレームで使うクリップと速度を選ぶ */
	void UpdateAnimation();
	/** @return 描画できるモデルがあり、攻撃クリップの再生速度が有限の正の値なら true */
	bool HasAttackPlaybackSpeed() const;
	/** @return プレイヤーへの攻撃で次に使えるクリップの位置。再生できる設定がなければ空 */
	std::optional<std::size_t> FindNextPlayerAttackIndex() const;
	/**
	 * @brief 敵に選んだクリップの再生を指示する。初回はすぐに表示し、以降の切り替えではポーズを補間する
	 * @param animator 同じ GameObject の再生を管理するコンポーネント
	 * @param key 再生するクリップのキー
	 * @param speed この動作に使う再生速度の倍率
	 * @param fadeSeconds 切り替えにかける秒数
	 */
	void PlayAnimation(Animator& animator, const std::string& key, float speed, float fadeSeconds);
	/**
	 * @brief 覗き込みの最中に、腕のIKで左手を家具の掌の点へ合わせる
	 *
	 * 家具の高さはクリップを作ったときの高さと少し違うため、クリップのままでは手が浮いたり家具にめり込んだりする。
	 * 手が家具に触れている間だけ、クリップの再生時刻に合わせて効かせる割合を変えながら手首をずらす。
	 */
	void UpdatePeekArm();
	/** @brief AIが使用する全クリップをゲーム進行前にキャッシュへ読み込む */
	void PreloadAnimations();

	/**
	 * @brief 注目対象へ首と頭を滑らかに向ける
	 *
	 * 注目対象が変わったり見失ったりしても首が一瞬で振り向かないよう、見る位置と補間率をそれぞれ時間をかけて目標へ近づける。
	 * @param deltaTime 前フレームからの経過時間（秒）
	 */
	void UpdateHeadLook(float deltaTime);
	/**
	 * @brief AIの状態と知覚から、首を向けたい位置と補間率を決める
	 * @param targetPosition 見る位置の格納先（ワールド座標）。注目対象が無い場合は変更しない
	 * @return 目標の補間率（0～1）。注目対象が無い場合は0
	 */
	float DecideLookTarget(DirectX::SimpleMath::Vector3& targetPosition);
	/**
	 * @brief プレイヤーの目の位置を取得する
	 * @param blackboard プレイヤーの参照を持つBlackboard
	 * @param eyePosition 目の位置の格納先（ワールド座標）。一人称カメラが無い場合はプレイヤーの位置
	 * @return プレイヤーが存在しない場合はfalse
	 */
	bool TryGetPlayerEyePosition(const EnemyAIBlackBoard& blackboard, DirectX::SimpleMath::Vector3& eyePosition);

public:
	/**
	 * @brief 敵の状態ごとに使用するクリップと速度、視線の設定を用意する
	 * @param owner アニメーションを制御する敵
	 * @param updateOrder 同じ GameObject 内での更新順
	 */
	EnemyAnimator(GameObject* owner, int updateOrder = 50);
	void StartRuntime() override;
	void StartEditor() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	void UpdateRuntime() override;
	/**
	 * @brief 攻撃対象に合うクリップが再生可能かを、プレイヤーへの攻撃順を進めずに調べる
	 * @param targetsPlayer プレイヤーに対する攻撃なら true。家具には共通の攻撃クリップを使う
	 * @return 有効なモデルと正の再生速度があり、クリップを再生できるなら true
	 */
	bool CanPlayAttack(bool targetsPlayer = true);
	/**
	 * @brief 攻撃対象に合うクリップを先頭から再生し、プレイヤーへの攻撃を始めた場合は次の候補へ進む
	 * @param targetsPlayer プレイヤーに対する攻撃なら true。家具への攻撃では順番を進めない
	 */
	void RestartAttackAnimation(bool targetsPlayer = true);
	/** @return 攻撃用のクリップが再生中で、その時刻を進められるなら true */
	bool IsAttackPlaying() const;
	/** @return 今回の振りで最後に計算した攻撃クリップの時刻情報。該当するポーズがまだなければ nullptr */
	const PosedClipTime* GetDrawnAttackPose() const;
	/** @return 敵が最後に再生を指示したクリップのキー */
	const std::string& GetCurrentAnimationKey() const { return mCurrentAnimationKey; }

	/**
	 * @brief 首の向きを反映した頭の位置と正面方向を取得する
	 *
	 * 視覚が見た目の顔と同じ方向を見るよう、モデルのボーンマッピングで Head に割り当てられたボーンを使う。
	 * 通常更新中は、前のフレームで計算したポーズになる。
	 * @param position 頭のワールド座標の格納先
	 * @param forward 顔の正面方向の単位ベクトルの格納先
	 * @param useEvaluatedPlacement true ならボーンの計算と同じ時点の配置を使う
	 * @return 頭の割り当てや計算済みのポーズが無い場合は false
	 */
	bool TryGetHeadPose(DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Vector3& forward,
		bool useEvaluatedPlacement = false) const;
};
