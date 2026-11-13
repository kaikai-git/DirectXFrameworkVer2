#include "PlayerDamageVignette.h"
#include "GameObject.h"
#include "PlayerHealth.h"
#include "ScreenEffectState.h"
#include <algorithm>
#include <cmath>

namespace
{
	// 心音の「ドクン、ドクン」に合わせ、1拍の中に強い山と少し遅れた弱い山を置く。
	// 山の中心を拍の始めから離し、位相が1から0へ戻る瞬間の値をほぼ0にして段差を出さない。
	constexpr float FirstBeatCenter = 0.12f;
	constexpr float FirstBeatWidth = 0.05f;
	constexpr float SecondBeatCenter = 0.32f;
	constexpr float SecondBeatWidth = 0.06f;
	constexpr float SecondBeatScale = 0.6f;
	constexpr float SecondsPerMinute = 60.0f;

	// 広がりきったときに、色が付き始める位置を中央よりこの距離だけ外側（負の側）へ置く。
	// シェーダーは境界の幅に最小値を設けているため、幅0でも中央の画素まで確実に色が付くよう余裕を持たせる。
	constexpr float DeathSpreadEndMargin = 0.05f;

	/**
	 * @brief 1拍の中の位置から、心音に合わせた脈の強さを求める
	 * @param phase 1拍を0～1とした位置
	 * @return 0～1の脈の強さ。拍の始めに強い山、少し後に弱い山があり、残りはほぼ0になる
	 */
	float EvaluateHeartbeat(float phase)
	{
		// ガウス関数の山にし、急に立ち上がって滑らかに引く脈の形にする。
		auto bump = [phase](float center, float width)
		{
			const float offset = (phase - center) / width;
			return std::exp(-offset * offset);
		};

		// 2つの山は重ならない位置にあるため、大きい方を採用して強さを1以下に収める。
		return (std::max)(
			bump(FirstBeatCenter, FirstBeatWidth),
			SecondBeatScale * bump(SecondBeatCenter, SecondBeatWidth));
	}
}

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerDamageVignette::PlayerDamageVignette(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterColor3Property("Color", "Color", mColor);
	RegisterFloatProperty("MaxIntensity", "Max Intensity", mMaxIntensity, 0.01f, 0.0f, 5.0f);
	RegisterFloatProperty("Radius", "Radius", mRadius, 0.01f, 0.0f, 1.5f);
	RegisterFloatProperty("Smoothness", "Smoothness", mSmoothness, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("HitFlashIntensity", "Hit Flash Intensity", mHitFlashIntensity, 0.01f, 0.0f, 5.0f);
	RegisterFloatProperty("HitFlashDuration", "Hit Flash Duration", mHitFlashDuration, 0.01f, 0.0f, 5.0f);
	// 0にすると体力が変わっても赤みが変化しなくなるため、下限を設ける。
	RegisterFloatProperty("LevelChangeSpeed", "Level Change Speed", mLevelChangeSpeed, 0.05f, 0.1f, 20.0f);
	RegisterFloatProperty("HeartbeatIntensity", "Heartbeat Intensity", mHeartbeatIntensity, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("HeartbeatRadiusShift", "Heartbeat Radius Shift", mHeartbeatRadiusShift, 0.005f, 0.0f, 0.5f);
	RegisterFloatProperty("HeartbeatRateMin", "Heartbeat Rate Min (bpm)", mHeartbeatRateMin, 1.0f, 0.0f, 240.0f);
	RegisterFloatProperty("HeartbeatRateMax", "Heartbeat Rate Max (bpm)", mHeartbeatRateMax, 1.0f, 0.0f, 240.0f);
	RegisterFloatProperty("DeathSpreadDuration", "Death Spread Duration", mDeathSpreadDuration, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("CurrentIntensity", "Current Intensity", mCurrentIntensity, 0.01f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
}

PlayerDamageVignette::~PlayerDamageVignette()
{
	// 他のComponentは先に破棄されている可能性があるため触れず、共有のビネット状態だけを戻す。
	ScreenEffectState::ClearDamageVignette();
}

void PlayerDamageVignette::StartRuntime()
{
	mPlayerHealth = mOwner->GetComponent<PlayerHealth>();
	mPreviousHealth = mPlayerHealth ? mPlayerHealth->GetCurrentHealth() : 0;

	// 開始時点ですでに体力が減っていても、0から赤みが増していく演出を見せずに現在の状態から始める。
	mDamageLevel = CalculateTargetDamageLevel();
	mHitFlashTimer = 0.0f;
	mHeartbeatPhase = 0.0f;
	// 脈動も現在の状態から始め、死亡したまま再開した場合は止まった状態にしておく。
	mHeartbeatWeight = (mPlayerHealth && !mPlayerHealth->IsDead()) ? mDamageLevel : 0.0f;
	mIsDeathSpreadStarted = false;
	mDeathSpreadElapsedTime = 0.0f;
	mCurrentIntensity = 0.0f;

	// 無効なComponentもStartRuntimeは呼ばれるため、Enableを外した場合も前回の赤みが残らないよう一度消しておく。
	ScreenEffectState::ClearDamageVignette();
}

void PlayerDamageVignette::UpdateRuntime(float deltaTime)
{
	if (!mPlayerHealth)
	{
		return;
	}

	// 体力の減少を検知した瞬間だけ強さを上乗せし、常に表示する赤みだけでは分かりにくい被弾の瞬間を伝える。
	// 回復で体力が増えた場合は上乗せせず、常に表示する赤みが薄れていくだけにする。
	const int currentHealth = mPlayerHealth->GetCurrentHealth();
	if (currentHealth < mPreviousHealth)
	{
		mHitFlashTimer = mHitFlashDuration;
	}
	mPreviousHealth = currentHealth;

	// 体力が変わった瞬間に赤みが切り替わると唐突に見えるため、1フレームの変化量を制限して目標の割合へ近づける。
	const float targetLevel = CalculateTargetDamageLevel();
	const float maxStep = mLevelChangeSpeed * deltaTime;
	mDamageLevel += std::clamp(targetLevel - mDamageLevel, -maxStep, maxStep);

	float hitFlash = 0.0f;
	if (mHitFlashTimer > 0.0f && mHitFlashDuration > 0.0f)
	{
		mHitFlashTimer = (std::max)(mHitFlashTimer - deltaTime, 0.0f);

		// 残り時間の割合を2乗し、被弾直後に強く光ってから素早く引いていく減衰にする。
		const float remainingRatio = mHitFlashTimer / mHitFlashDuration;
		hitFlash = remainingRatio * remainingRatio;
	}

	// 死亡後は心臓が止まった表現として脈動だけを消す。
	// 急に0にすると赤みが跳ねるため、被ダメージ割合と同じ速さで弱める。
	const float heartbeatTarget = mPlayerHealth->IsDead() ? 0.0f : mDamageLevel;
	mHeartbeatWeight += std::clamp(heartbeatTarget - mHeartbeatWeight, -maxStep, maxStep);

	// 体力が減るほど鼓動を速め、危険が迫っていることを伝える。
	// 経過時間に速さを掛けて位相を求めると速さが変わった瞬間に位相が飛ぶため、毎フレームの進み分を積み上げる。
	const float heartbeatRate = mHeartbeatRateMin + (mHeartbeatRateMax - mHeartbeatRateMin) * mDamageLevel;
	mHeartbeatPhase += heartbeatRate / SecondsPerMinute * deltaTime;
	mHeartbeatPhase -= std::floor(mHeartbeatPhase);
	const float heartbeat = EvaluateHeartbeat(mHeartbeatPhase) * mHeartbeatWeight;

	// 常に表示する赤みへ鼓動と被弾時の上乗せを加算する。合計が1を超えると、色が最大になる範囲が中央へ広がる。
	float intensity = mDamageLevel * mMaxIntensity + heartbeat * mHeartbeatIntensity + hitFlash * mHitFlashIntensity;
	// 鼓動の山では色が付き始める位置も中央へ寄せ、強まるだけでなく赤い縁が押し寄せるように動かす。
	float radius = mRadius - heartbeat * mHeartbeatRadiusShift;

	if (mIsDeathSpreadStarted)
	{
		mDeathSpreadElapsedTime += deltaTime;
		const float progress = (mDeathSpreadDuration > 0.0f)
			? std::clamp(mDeathSpreadElapsedTime / mDeathSpreadDuration, 0.0f, 1.0f)
			: 1.0f;
		// 動き出しと止まり際をゆっくりにし、赤が流れ込んで画面を満たしていくように見せる。
		const float easedProgress = progress * progress * (3.0f - 2.0f * progress);

		// 色が付き始める位置を、境界の幅の分だけ中央より外側まで動かす。
		// 中央からの距離0でも境界の幅を通り過ぎた側になり、画面中央まで色が最大になる。
		const float endRadius = -(mSmoothness + DeathSpreadEndMargin);
		radius += (endRadius - radius) * easedProgress;

		// 色の割合は境界上の位置×強さを0～1に収めた値なので、強さが1未満だと境界の内側でも色が最大にならない。
		// 設定で最大の強さを1未満にしていても、広がりきったときに画面全体が指定色になるよう1以上まで上げる。
		const float endIntensity = (std::max)(intensity, 1.0f);
		intensity += (endIntensity - intensity) * easedProgress;
	}
	mCurrentIntensity = intensity;

	ScreenEffectState::DamageVignette vignette;
	vignette.color = mColor;
	vignette.intensity = mCurrentIntensity;
	vignette.radius = radius;
	vignette.smoothness = mSmoothness;
	ScreenEffectState::SetDamageVignette(vignette);
}

void PlayerDamageVignette::BeginDeathSpread()
{
	if (mIsDeathSpreadStarted)
	{
		return;
	}
	mIsDeathSpreadStarted = true;
	mDeathSpreadElapsedTime = 0.0f;
}

bool PlayerDamageVignette::IsDeathSpreadFinished() const
{
	return mIsDeathSpreadStarted && mDeathSpreadElapsedTime >= mDeathSpreadDuration;
}

float PlayerDamageVignette::CalculateTargetDamageLevel() const
{
	if (!mPlayerHealth)
	{
		return 0.0f;
	}

	// 最大体力に対する失った体力の割合にし、最大体力を変えても体力0のときに最大の赤みになるようにする。
	const int maxHealth = (std::max)(mPlayerHealth->GetMaxHealth(), 1);
	const int lostHealth = std::clamp(maxHealth - mPlayerHealth->GetCurrentHealth(), 0, maxHealth);
	return static_cast<float>(lostHealth) / static_cast<float>(maxHealth);
}
