#pragma once

#include "Component.h"
#include <SimpleMath.h>

class PlayerHealth;

/**
 * @brief プレイヤーが失った体力に応じて、画面端を赤くするビネットを表示する
 *
 * 失った体力の割合で常に表示する赤みの強さを決め、被弾した瞬間だけ一時的に強めて被弾を伝える。
 * 体力が減っている間は鼓動に合わせて赤みを脈打たせ、減るほど鼓動を速くする。死亡すると脈動は止まる。
 * 死亡後にBeginDeathSpreadが呼ばれると、赤みを画面中央まで広げて画面全体を赤く染める。
 * 値は保存しない画面効果としてScreenEffectStateへ渡し、PostProcessがゲーム画面へ適用する。
 * 同じGameObjectのPlayerHealthを参照するため、プレイヤーに追加して使う。
 */
class PlayerDamageVignette : public Component
{
	DECLARE_COMPONENT(PlayerDamageVignette)

private:
	DirectX::SimpleMath::Vector3 mColor{ 0.55f, 0.0f, 0.0f };	//画面端へ近づける色
	float mMaxIntensity = 1.2f;			//体力が0のときの強さ。1を超えると色が最大になる範囲が中央へ広がる
	float mRadius = 0.55f;				//色が付き始める画面中央からの距離（中央0、上下左右の端1）
	float mSmoothness = 0.8f;			//色が付き始めてから最大になるまでの距離の幅
	float mHitFlashIntensity = 0.6f;	//被弾した瞬間に上乗せする強さ
	float mHitFlashDuration = 0.5f;		//被弾時の上乗せが消えるまでの時間（秒）
	float mLevelChangeSpeed = 1.5f;		//体力の変化に表示が追いつく速さ（1秒あたりに変化できる被ダメージ割合）

	//鼓動の脈動。強さと距離は被ダメージ割合1のときの値で、割合に比例して弱まる
	float mHeartbeatIntensity = 0.4f;	//鼓動の山で上乗せする強さ
	float mHeartbeatRadiusShift = 0.08f;//鼓動の山で色が付き始める位置を中央へ寄せる距離
	float mHeartbeatRateMin = 60.0f;	//被ダメージ割合0のときの鼓動の速さ（1分あたりの拍数）
	float mHeartbeatRateMax = 130.0f;	//被ダメージ割合1のときの鼓動の速さ（1分あたりの拍数）

	float mDeathSpreadDuration = 1.5f;	//死亡後に赤みが画面中央まで広がりきるまでの時間（秒）

	//実行時の状態
	PlayerHealth* mPlayerHealth = nullptr;
	int mPreviousHealth = 0;			//被弾を検知するための前フレームの体力
	float mDamageLevel = 0.0f;			//表示中の被ダメージ割合（0～1）
	float mHitFlashTimer = 0.0f;		//被弾時の上乗せの残り時間（秒）
	float mHeartbeatPhase = 0.0f;		//1拍を0～1とした現在の位置
	float mHeartbeatWeight = 0.0f;		//脈動のかかり具合。生存中は被ダメージ割合に追従し、死亡後は0へ向かう
	bool mIsDeathSpreadStarted = false;	//死亡後の赤の広がりを開始したか
	float mDeathSpreadElapsedTime = 0.0f;	//赤の広がりを開始してからの経過時間（秒）
	float mCurrentIntensity = 0.0f;		//確認用。最後にポストプロセスへ渡した強さ

	/**
	 * @brief 失った体力の割合から、常に表示する赤みの目標値を求める
	 * @return 0～1の被ダメージ割合。PlayerHealthが無い場合は0
	 */
	float CalculateTargetDamageLevel() const;

public:
	PlayerDamageVignette(GameObject* owner, const int& updateOrder = 100);
	/** @brief Stopやシーン変更で破棄されても、保存されない赤いビネットを画面に残さない */
	~PlayerDamageVignette() override;

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

	/**
	 * @brief 赤みを画面中央まで広げ始める
	 *
	 * 死亡時の倒れ込みが終わった後に、ゲームオーバーの演出から呼ぶ。開始済みの場合は何もしない。
	 */
	void BeginDeathSpread();

	/**
	 * @brief 赤みが画面中央まで広がりきったか調べる
	 * @return BeginDeathSpreadから広がりの時間が経過していればtrue
	 */
	bool IsDeathSpreadFinished() const;
};
