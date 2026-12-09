#pragma once
#include "Component.h"
#include "Render/Particle/ParticleEffect.h"
#include "Render/Particle/ParticleEffectEditor.h"
#include "Render/Particle/ParticleSystem.h"
#include <memory>
#include <string>
#include <vector>

class SkeletalMesh;

/**
 * @brief 敵が引きずる鉈の刃が床をこすっている間、接点から火花と光のにじみを出す
 *
 * 鉈はモデルの一部としてボーン（prop_cleaver）へ固定されているため、そのボーンが動かす頂点をノード空間で覚えておき、
 * 毎フレームボーン行列で移して最も低い頂点を床との接点とみなす。刃の向きや長さを数値で設定せずに済み、
 * モーションを差し替えても実際に床へ届いている所から火花が出る。
 * 接点の真下の床までの高さがしきい値以下で、接点が床に沿って動いている間だけ、こすった距離に比例した数の火花を出す。
 * 歩き・走り・停止の区別は持たず、刃先の実際の動きだけで判断するため、攻撃や調理で刃を持ち上げている間は出ない。
 *
 * このComponentが決めるのは「いつ・どこから・どの向きへ」だけで、パーティクルの動きと見た目は
 * 名前で選ぶParticleEffect（CleaverSpark・CleaverSparkGlow）に任せる。見た目はParticleSceneで調整して保存する。
 */
class WeaponSparkEmitter : public Component
{
	DECLARE_COMPONENT(WeaponSparkEmitter)

public:
	/**
	 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
	 * @param owner 所有するゲームオブジェクト。同じ GameObject にモデルを持つ SkeletalMeshRenderer とポーズを計算する Animator が必要
	 * @param updateOrder 更新順序
	 */
	WeaponSparkEmitter(GameObject* owner, int updateOrder = 100);
	/** @brief 前回のPlayのパーティクルと接点の記録を捨て、刃の頂点を読み込み直す */
	void StartRuntime() override;
	void UpdateRuntime() override;
	void DrawTransparent(Renderer* renderer) override;
	/** @brief 接点を球で表示し、床をこすっていると判定した間は色を変えて、しきい値の調整に使えるようにする */
	void DrawDebug(Renderer* renderer) override;
	/** @brief 登録した設定に加え、火花と光のパーティクル設定の選択・編集・保存を表示する */
	void DebugComponent() override;

	bool IsTouchingFloor() const { return mIsTouchingFloor; }
	const ParticleSystem& GetSparks() const { return mSparks; }
	const ParticleSystem& GetGlows() const { return mGlows; }

	/**
	 * @brief ノード空間の頂点をワールド空間へ移し、最も低い点を求める
	 * @param nodePositions ノード空間の頂点位置
	 * @param nodeToWorld ノード空間からワールド空間への変換行列
	 * @param lowestPoint 最も低い点のワールド座標の格納先
	 * @return 頂点が1つも無い場合はfalse
	 */
	static bool TryFindLowestPoint(
		const std::vector<DirectX::SimpleMath::Vector3>& nodePositions,
		const DirectX::SimpleMath::Matrix& nodeToWorld,
		DirectX::SimpleMath::Vector3& lowestPoint);

	/**
	 * @brief 火花を飛ばす向きの軸を、上と引きずる向きの逆を合成して求める
	 *
	 * 軸のまわりのばらつきは、パーティクル設定のSpread Angleで付ける。
	 * @param dragDirection 刃先が床に沿って動いている水平な単位ベクトル
	 * @param upwardBias 上へ向ける強さ
	 * @param backwardBias 引きずる向きの逆へ向ける強さ
	 * @return 単位ベクトル。どちらの強さも0で向きが定まらない場合は真上
	 */
	static DirectX::SimpleMath::Vector3 CalculateSparkDirection(
		const DirectX::SimpleMath::Vector3& dragDirection,
		float upwardBias,
		float backwardBias);

private:
	/** @brief 設定名が変わっていればParticleEffectLibraryから取得し直し、火花の上限数も設定値へ合わせる */
	void EnsureEffects();

	/**
	 * @brief 描画中のモデルが変わっていれば、刃のボーンが動かす頂点を集め直す
	 * @param mesh 描画しているモデル
	 * @return 刃の頂点がそろっていればtrue
	 */
	bool EnsureBladeVertices(const SkeletalMesh& mesh);

	/**
	 * @brief 刃の最も低い点と真下の床を調べ、床をこすっているかを更新する
	 * @param contactPoint 刃の最も低い点のワールド座標の格納先
	 * @param floorHeight 真下の床の高さの格納先。床が見つからない場合は変更しない
	 * @return 刃の位置と向きを取得できた場合はtrue。床をこすっているかはmIsTouchingFloorへ入れる
	 */
	bool UpdateContact(DirectX::SimpleMath::Vector3& contactPoint, float& floorHeight);

	/**
	 * @brief 刃先が床に沿って動いた距離に応じて火花を、経過時間に応じて光のにじみを出す
	 * @param origin 火花を出す位置。刃の最も低い点を床の上へ戻したワールド座標
	 * @param floorHeight 真下の床の高さ
	 * @param horizontalMove このフレームで刃先が水平に動いた量
	 * @param deltaTime 経過時間
	 */
	void EmitSparks(const DirectX::SimpleMath::Vector3& origin, float floorHeight, const DirectX::SimpleMath::Vector3& horizontalMove, float deltaTime);

	const SkeletalMesh* mLoadedMesh = nullptr;	//刃の頂点を集めたモデル。描画中のモデルと異なれば集め直す
	std::string mLoadedNodeName;				//刃の頂点を集めたノード名。Inspectorで変えられたら集め直す
	std::vector<DirectX::SimpleMath::Vector3> mBladePositions;	//刃のボーンが動かす頂点のノード空間での位置

	std::string mBladeNodeName = "prop_cleaver";	//鉈を動かすボーンのノード名
	float mContactHeight = 0.6f;	//刃の最も低い点が床からこの高さ以内なら床をこすっているとみなす（ワールド単位）
	float mMinDragSpeed = 2.0f;		//刃先がこれより遅く動く間は、床に触れていても火花を出さない（ワールド単位/秒）
	float mSparksPerDistance = 4.0f;	//刃先が床に沿って1単位動くごとに出す火花の平均数。歩く速さ14単位/秒なら毎秒56個ほどになる
	float mUpwardBias = 1.0f;		//火花を上へ向ける強さ
	float mBackwardBias = 0.7f;		//火花を引きずる向きの逆へ向ける強さ。刃の後ろへ尾を引くように散らす
	float mGlowRate = 40.0f;		//こすっている間に接点へ重ねる光のにじみを1秒あたりに出す数。短い寿命の光を重ね続けて揺らめかせる
	int mMaxSparks = 256;			//同時に存在できる火花の数
	std::string mSparkEffectName = "CleaverSpark";		//火花のパーティクル設定の名前
	std::string mGlowEffectName = "CleaverSparkGlow";	//接点の光のにじみのパーティクル設定の名前
	bool mDrawContact = true;		//デバッグ表示で刃の接点を描くか

	ParticleSystem mSparks;
	ParticleSystem mGlows;
	std::shared_ptr<ParticleEffect> mSparkEffect;
	std::shared_ptr<ParticleEffect> mGlowEffect;
	std::string mLoadedSparkEffectName;	//mSparkEffectの取得に使った名前。Inspectorで変えられたら取得し直す
	std::string mLoadedGlowEffectName;	//mGlowEffectの取得に使った名前。Inspectorで変えられたら取得し直す
	ParticleEffectEditor mSparkEditor;	//Inspectorの火花の設定編集欄の入力状態
	ParticleEffectEditor mGlowEditor;	//Inspectorの光の設定編集欄の入力状態
	DirectX::SimpleMath::Vector3 mPreviousContactPoint = DirectX::SimpleMath::Vector3::Zero;
	DirectX::SimpleMath::Vector3 mLastContactPoint = DirectX::SimpleMath::Vector3::Zero;	//デバッグ表示に使う、直近の刃の最も低い点
	bool mHasPreviousContact = false;	//前フレームの接点があるか。無ければ移動量を求められないため、そのフレームは火花を出さない
	bool mHasContactPoint = false;		//直近のフレームで刃の位置と向きを取得できたか
	bool mIsTouchingFloor = false;		//刃が床をこすっているか
	float mEmitBudget = 0.0f;			//こすった距離から求めた、まだ出していない火花の端数
	float mGlowBudget = 0.0f;			//経過時間から求めた、まだ出していない光のにじみの端数
	int mDebugSparkCount = 0;			//Inspectorで確認する、現在存在する火花の数
};
