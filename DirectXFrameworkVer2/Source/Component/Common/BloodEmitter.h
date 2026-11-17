#pragma once
#include "Component.h"
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>

class Transform;

/**
 * @brief 傷口のずれ（Wound Offset）をどの軸で解釈し、血をどこへ向けて噴き出させるか
 */
enum class BloodWoundSpace : std::int32_t
{
	Owner,			//所有者の回転の軸。鉈が下りる位置が決まっている肉などに使い、血は攻撃してきた側へ噴き出す
	FacingAttacker,	//攻撃してきた側を正面とする軸。どの向きからでも斬られる相手に使い、血は攻撃してきた側へ噴き出す
	View,			//所有者の子のカメラの軸で、カメラからのずれ。一人称のプレイヤーに使い、どこを見ていても視界に入るよう血は視点へ向けて噴き出す
	Count
};

// Inspectorの選択肢に表示するBloodWoundSpaceの名前。BloodWoundSpaceの並び順と一致させる。
inline constexpr const char* BloodWoundSpaceNames[] =
{
	"Owner",
	"Facing Attacker",
	"View"
};

// 種類を追加して名前を書き忘れると、Inspectorの選択肢と値がずれるため、要素数をそろえる。
static_assert(std::size(BloodWoundSpaceNames) == static_cast<std::size_t>(BloodWoundSpace::Count));

/**
 * @brief 攻撃を受けたGameObjectの傷口から、血しぶきと血の霧を出す
 *
 * 血は斬られた側から出るものなので、攻撃する側（EnemyAttackなど）は当たった相手のBloodEmitterを探してBleedを呼ぶだけにし、
 * どこから・どの向きへ・どれだけ出すかは受け手ごとにこのComponentで決める。
 * 傷口の置き方はWound Spaceで選ぶ。調理中の肉のように鉈が下りる位置が決まっている受け手ではOwnerで固定し、
 * 一人称のプレイヤーでは自分の胸が画面に映らないため、Viewでカメラの前に置いて斬られたことが画面で分かるようにする。
 *
 * 粒の動きと見た目は名前で選ぶParticleEffect（BloodSplatter・BloodSpurt・BloodMist）に任せる。見た目はParticleSceneで調整して保存する。
 */
class BloodEmitter : public Component
{
	DECLARE_COMPONENT(BloodEmitter)

public:
	/**
	 * @brief 設定値を登録し、InspectorとJSONで定義を共有する
	 * @param owner 所有するゲームオブジェクト
	 * @param updateOrder 更新順序
	 */
	BloodEmitter(GameObject* owner, int updateOrder = 100);

	/**
	 * @brief 傷口から血しぶきと血の霧を噴き出させる
	 *
	 * 粒は使い捨ての発生元（ParticleEmitter::SpawnBurst）に持たせるため、出るのは次のフレームになる。
	 * Play・Pause中だけ出し、Edit中は何もしない。
	 * @param attackerPosition 攻撃してきた側のワールド座標。Owner・Facing Attackerでは血をこの水平の向きへ噴き出させる
	 */
	void Bleed(const DirectX::SimpleMath::Vector3& attackerPosition) const;

	/**
	 * @brief 傷口のワールド座標を求める
	 * @param attackerPosition 攻撃してきた側のワールド座標。Facing Attackerでだけ使う
	 * @return 傷口のワールド座標。Transformが無い場合は原点
	 */
	DirectX::SimpleMath::Vector3 CalculateWoundPosition(const DirectX::SimpleMath::Vector3& attackerPosition) const;

	/**
	 * @brief 血を噴き出させる相手の位置を求める
	 * @param attackerPosition 攻撃してきた側のワールド座標
	 * @return Viewでは視点（カメラ）のワールド座標、それ以外では攻撃してきた側のワールド座標
	 */
	DirectX::SimpleMath::Vector3 CalculateSprayTarget(const DirectX::SimpleMath::Vector3& attackerPosition) const;

	/** @brief 傷口を球で表示し、Wound Offsetの調整に使えるようにする */
	void DrawDebug(Renderer* renderer) override;
	/** @brief 登録した設定に加え、Play中に正面から攻撃されたものとして血を出すボタンを表示する */
	void DebugComponent() override;

	const std::string& GetBloodEffectName() const { return mBloodEffectName; }
	const std::string& GetMistEffectName() const { return mMistEffectName; }
	int GetBloodCount() const { return mBloodCount; }
	int GetMistCount() const { return mMistCount; }
	float GetSpreadRadius() const { return mSpreadRadius; }
	BloodWoundSpace GetWoundSpace() const { return mWoundSpace; }

	/**
	 * @brief 傷口のずれを、攻撃してきた側を正面とする向きに回してワールド空間へ移す
	 *
	 * 攻撃してきた側が真上や真下にいて水平の向きが決まらない場合は、所有者の正面を代わりに使う。
	 * @param offset 傷口のずれ。Xが右、Yが上、Zが攻撃してきた側
	 * @param origin 所有者のワールド座標
	 * @param attackerPosition 攻撃してきた側のワールド座標
	 * @param fallbackForward 向きが決まらない場合に正面とする向き
	 * @return 傷口のワールド座標
	 */
	static DirectX::SimpleMath::Vector3 CalculateFacingWoundPosition(
		const DirectX::SimpleMath::Vector3& offset,
		const DirectX::SimpleMath::Vector3& origin,
		const DirectX::SimpleMath::Vector3& attackerPosition,
		const DirectX::SimpleMath::Vector3& fallbackForward);

	/**
	 * @brief 血を噴き出させる向きの軸を、上と相手への水平の向きを混ぜて求める
	 *
	 * 軸のまわりのばらつきは、パーティクル設定のSpread Angleで付ける。
	 * @param woundPosition 傷口のワールド座標
	 * @param targetPosition 血を向ける相手のワールド座標
	 * @param fallbackForward 相手への水平の向きが決まらない場合に代わりに使う向き
	 * @param upwardBias 上へ向ける強さ
	 * @param towardTargetBias 相手へ向ける強さ
	 * @return 単位ベクトル。どちらの強さも0で向きが定まらない場合は真上
	 */
	static DirectX::SimpleMath::Vector3 CalculateSprayDirection(
		const DirectX::SimpleMath::Vector3& woundPosition,
		const DirectX::SimpleMath::Vector3& targetPosition,
		const DirectX::SimpleMath::Vector3& fallbackForward,
		float upwardBias,
		float towardTargetBias);

private:
	/**
	 * @brief Viewで傷口の基準にする、子のカメラのTransformを探す
	 * @return カメラのTransform。Viewでない、または子にカメラが無い場合はnullptr
	 */
	Transform* FindViewTransform() const;

	// 傷口の位置。Wound Spaceで選んだ軸に合わせて回すが、拡大率は掛けないワールド単位のずれ。
	// 拡大率を掛けると、肉（15倍）とプレイヤー（1倍）で同じ見た目の位置に合わせる値が大きく変わってしまうため。
	DirectX::SimpleMath::Vector3 mWoundOffset = DirectX::SimpleMath::Vector3::Zero;
	BloodWoundSpace mWoundSpace = BloodWoundSpace::Owner;	//傷口のずれを解釈する軸と、血を向ける相手
	float mUpwardBias = 1.0f;			//血を上へ噴き上げる強さ
	// 血を相手（Owner・Facing Attackerでは攻撃してきた側、Viewでは視点）へ向ける強さ。
	// 攻撃してきた側へ向けると斬られた面から外へ飛び出すように、視点へ向けると画面へ向かって飛んでくるように見える。
	float mTowardTargetBias = 0.3f;
	float mSpreadRadius = 0.3f;			//出す位置を散らす球の半径。1点から出すと細い噴水のようにそろって見えるため、傷口ほどの広がりを持たせる
	std::string mBloodEffectName = "BloodSplatter";	//飛び散る血しぶきのパーティクル設定の名前
	int mBloodCount = 40;				//1回の攻撃で出す血しぶきの粒の数
	std::string mMistEffectName = "BloodMist";		//血しぶきと一緒に広がる、細かい血の霧のパーティクル設定の名前
	int mMistCount = 6;					//1回の攻撃で出す血の霧の粒の数
	bool mDrawWound = true;				//デバッグ表示で傷口を描くか
};
