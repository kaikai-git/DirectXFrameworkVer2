#pragma once
#include "ItemComponent.h"
#include "System/Animation/HandMotion.h"
#include "Physics/Physics.h"
#include "Physics/ProjectileMath.h"
#include "TrajectoryRibbonRenderer.h"
#include <vector>

/** @brief 投擲前の手の動きと軌道予測、飛行、破損音による敵の誘導を扱う瓶のアイテム */
class BottleItem : public ItemComponent
{
	DECLARE_COMPONENT(BottleItem)

	enum class BottleState
	{
		Wait,
		Flying,
		Cracked	,
		End,
	};


	std::optional<HandMotionDefinition> mThrowMotion; ///< Prefab に保存する、カメラ基準の投げる手の動き
	bool mIsAiming = false; ///< 構え操作中か。保存せず、持ち主の入力から決める
	float mAimElapsed = 0.0f; ///< 構えへ上げ下げするモーションの経過秒数
	/** @brief 手持ち中の構えポーズを進め、解除したら持ち始めのポーズへ戻す @param deltaTime ゲームの経過秒数 */
	void UpdateAim(float deltaTime);
	BottleState mState = BottleState::Wait;
	float mThrowForce = 130.0f; //投げる力（初速）。重力と合わせて、室内で弧が見える距離に落ちるよう調整している
	float mThrowRotateSpeed = 720.0f; //投げている間の前転速度（毎秒2回転）
	// カメラのピッチ角へ加える投擲角度。正の値ほど上向きに投げる。
	// 縦の視野角の半分（22.5度）を超えると投げ出す方向が画面の上端より上になり、予測線の弧と着弾点が画面外へ出るため、それより十分小さくする。
	float mThrowAngle = 10.0f;

	float mGravity = 150.0f; //重力加速度。ワールドは1単位がおよそ7cmなので、9.81m/s^2をこの単位へ換算した値に近づけている
	float mMaximumFlightTime = 10.0f; //衝突しなかった場合に残り続けることを防ぐ時間
	float mFlightTime = 0.0f; //投げてから経過した時間
	DirectX::SimpleMath::Vector3 mVelocity = DirectX::SimpleMath::Vector3::Zero; //現在の移動速度
	DirectX::SimpleMath::Vector3 mAngularVelocity = DirectX::SimpleMath::Vector3::Zero; //飛行中に維持するワールド空間の角速度（rad/s）
	DirectX::SimpleMath::Quaternion mFlightRotation = DirectX::SimpleMath::Quaternion::Identity; //Euler角への往復を避けて保持する飛行中の姿勢
	DirectX::SimpleMath::Quaternion mCollisionRotation = DirectX::SimpleMath::Quaternion::Identity; //回転の見た目によらず予測線と当たる位置をそろえるため、投擲時のまま衝突判定に使う姿勢
	GameObject* mThrower = nullptr; //投げたプレイヤーを衝突判定から除外するための参照
	bool mDrawTrajectory = true; //所持中に投擲予測線を表示するか
	float mTrajectoryDuration = 3.0f; //予測する最大時間
	float mTrajectoryStepTime = 0.05f; //予測線を分割する時間間隔
	float mTrajectoryUpdateInterval = 0.1f; //衝突位置を再計算する間隔
	float mTrajectoryUpdateTimer = mTrajectoryUpdateInterval; //衝突位置を再計算するまでの経過時間。構えた直後に計算するよう間隔の値から始める
	DirectX::SimpleMath::Vector3 mTrajectoryColor = { 0.92f, 0.92f, 0.88f }; //予測線の色
	float mTrajectoryOpacity = 0.85f; //予測線と着弾点の光の不透明度
	float mTrajectoryStartWidth = 0.028f; //手元側のリボンの幅。カメラからの距離に対する比率
	float mTrajectoryEndWidth = 0.003f; //着弾点側のリボンの幅。カメラからの距離に対する比率
	float mImpactMarkerSize = 0.22f; //着弾点の光の直径。カメラからの距離に対する比率。外側の淡い部分まで含めた大きさ
	float mPredictedFlightTime = 0.0f; //予測線を描く飛行時間。衝突しない場合は予測する最大時間
	bool mHasPredictedImpact = false; //予測する時間内に何かへ衝突するか
	DirectX::SimpleMath::Vector3 mPredictedBreakPosition = DirectX::SimpleMath::Vector3::Zero; //衝突した瞬間の瓶の基点の位置
	// 衝突した瞬間の瓶の基点から、瓶が触れる面上の点までのずれ。手持ち位置の向きを基準にした座標で持つ。
	// 衝突判定は一定間隔でしか行わないため、その間に視点を回してもずれが視点と一緒に回り、予測線が前の向きでのずれへ引っ張られないようにする。
	DirectX::SimpleMath::Vector3 mPredictedImpactOffsetInHand = DirectX::SimpleMath::Vector3::Zero;
	std::vector<DirectX::SimpleMath::Vector3> mTrajectoryPoints; //描画する予測線上の点。最後の点が着弾点になる
	TrajectoryRibbonRenderer mTrajectoryRenderer; //予測線の点列をリボンと着弾点の光として描く
	std::string mShardEffectName = "GlassShard"; //割れたときに飛び散る破片のパーティクル設定の名前
	int mShardCount = 24; //割れたときに出す破片の数
	std::string mGlintEffectName = "GlassGlint"; //破片と一緒に出す、ガラスが光を反射するきらめきのパーティクル設定の名前
	int mGlintCount = 8; //割れたときに出すきらめきの数

	DirectX::SimpleMath::Vector3 CalculateInitialVelocity(const DirectX::SimpleMath::Vector3& forward) const;
	/** @brief 予測線を表示する状態か調べる @return 構えていて投擲前の場合はtrue */
	bool IsTrajectoryVisible() const;
	/**
	 * @brief 使用時刻に瓶を離す位置・向きと、投擲開始時の速度を求める
	 * @param outData 投擲開始時の位置と速度
	 * @param rotation 使用時刻に予測する瓶のワールド回転
	 * @return 手持ち位置から投げる向きを決められた場合はtrue
	 */
	bool TryGetReleaseData(ProjectileMath::ProjectileData& outData, DirectX::SimpleMath::Quaternion& rotation) const;
	/**
	 * @brief 飛行中の衝突判定に使うColliderの姿勢を作る
	 * @param position 瓶の基点のワールド座標
	 * @param rotation 瓶の向き
	 * @return 所持解除後の倍率を含むワールド行列
	 */
	DirectX::SimpleMath::Matrix CreateFlightColliderMatrix(const DirectX::SimpleMath::Vector3& position, const DirectX::SimpleMath::Quaternion& rotation) const;
	/**
	 * @brief 飛行の1区間で瓶のColliderが最初に衝突する位置を調べる。実投擲と予測線で同じ判定を使う
	 * @param position 区間の開始位置
	 * @param displacement 区間の移動量
	 * @param rotation 瓶の向き
	 * @param ignoredObject 衝突判定から除外する投げ手
	 * @return 区間内の最初の衝突結果。BoxColliderが無い場合は衝突なし
	 */
	Physics::CollisionHit SweepFlightPath(const DirectX::SimpleMath::Vector3& position, const DirectX::SimpleMath::Vector3& displacement, const DirectX::SimpleMath::Quaternion& rotation, GameObject* ignoredObject) const;
	/**
	 * @brief 衝突した瞬間の瓶からレイを飛ばし、予測線の終点として示す面上の点を求める
	 *
	 * まず基点から進む方向へ飛ばし、Sweepが当たった物の面に届けばその点を使う。
	 * 届かない場合は、瓶のColliderの中心から各面の向きへ飛ばして、実際に触れた面上の点を探す。
	 * @param breakPosition 衝突した瞬間の瓶の基点の位置
	 * @param rotation 瓶の向き
	 * @param velocity 衝突した瞬間の速度
	 * @param hitObject Sweepで衝突したGameObject
	 * @param ignoredObject レイ判定から除外する投げ手
	 * @param outImpactPoint 面上の点
	 * @return 面を見つけられた場合はtrue
	 */
	bool TryFindImpactPoint(const DirectX::SimpleMath::Vector3& breakPosition, const DirectX::SimpleMath::Quaternion& rotation, const DirectX::SimpleMath::Vector3& velocity, const GameObject* hitObject, GameObject* ignoredObject, DirectX::SimpleMath::Vector3& outImpactPoint) const;
	void UpdateTrajectory(float deltaTime);
	/** @brief 物理判定で現在の構えから投げた場合の衝突時刻と着弾点を求める */
	void UpdatePredictedImpact();
	/** @brief 現在の構えと求めておいた衝突時刻から、描画する予測線の点を作り直す */
	void RebuildTrajectoryPoints();
	void Fly(float deltaTime);
	/**
	 * @brief 飛行中の瓶が当たった相手に、体へ物が当たったことを知らせる
	 *
	 * 衝突判定は瓶が自分の移動をSweepして行うため、当てられた側は接触に気付けない。
	 * 敵が飛んできた方向へ振り向けるよう、当たった瞬間の位置と速度を瓶から渡す。
	 * @param collisionHit 飛行中のSweepで得た衝突結果
	 */
	void NotifyTouch(const Physics::CollisionHit& collisionHit) const;
	void Crack();
	/**
	 * @brief 割れた位置から破片ときらめきを飛び散らせる
	 *
	 * 瓶のGameObjectは割れた直後に破棄されるため、パーティクルは瓶に持たせず、使い捨ての発生元を別に作って出す。
	 * @param breakPosition 割れた瞬間の瓶の基点のワールド座標
	 */
	void SpawnBreakParticles(const DirectX::SimpleMath::Vector3& breakPosition) const;
public:
	/**
	 * @brief BottleItem固有の投擲・軌道予測設定を共通Property一覧へ追加する
	 * @param owner 所有するGameObject
	 * @param updateOrder 更新順序
	 */
	BottleItem(GameObject* owner, int updateOrder = 20);
	void UpdateRuntime() override;
	/** @brief 構えの有無を設定し、解除時は予測線をすぐに消す @param aiming 構え中なら true */
	void SetAiming(bool aiming);
	bool IsAiming() const { return mIsAiming; }
	float GetAimElapsed() const { return mAimElapsed; }
	/** @brief 構えの途中または解除中の手先のポーズを求める @param position カメラ基準の手先の位置 @param rotation カメラ基準の手先の向き @return 有効な構えポーズがあれば true */
	bool TryGetAimPose(DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Quaternion& rotation) const;
	const HandMotionDefinition* GetUseMotion() const override { return mThrowMotion ? &*mThrowMotion : nullptr; }
	void LoadComponent(const nlohmann::json& data) override;
	nlohmann::json SaveComponent() override;
	void DebugComponent() override;
	/**
	 * @brief 投擲前の置かれた瓶だけを取得可能にする
	 *
	 * 投げた瓶は所持状態から外れるが、割れて破棄されるまでの間に拾われると投擲が成立しないため取得させない。
	 * @return 投擲前でインベントリに無い場合はtrue
	 */
	bool IsPickupAvailable() const override { return mState == BottleState::Wait && ItemComponent::IsPickupAvailable(); }
	/**
	 * @brief 予測線と着弾点の光を描画する
	 *
	 * 暗い場所やポストプロセスで見えなくならないよう、ライティングを行わずポストプロセス後に重ねる。
	 * 予測線は最初に衝突する位置で止まるため、深度による遮蔽は行わない。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawWorldUI(Renderer* renderer) override;
	ItemUseResult Use(const ItemUseContext& context) override;

	/** @brief 描画する予測線上の点を取得する。最後の点が着弾点になる */
	const std::vector<DirectX::SimpleMath::Vector3>& GetTrajectoryPoints() const { return mTrajectoryPoints; }
	bool HasPredictedImpact() const { return mHasPredictedImpact; }
	/** @brief 衝突した瞬間の瓶の基点の予測位置を取得する。HasPredictedImpactがtrueの場合だけ有効 */
	const DirectX::SimpleMath::Vector3& GetPredictedBreakPosition() const { return mPredictedBreakPosition; }
};

