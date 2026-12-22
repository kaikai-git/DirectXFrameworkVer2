#pragma once

/**
 * @brief 敵の行動を観察しやすくするデバッグ用の設定を、シーンの外で保持する
 *
 * 調理を飛ばして巡回から始めさせたり、行動の速さを変えて巡回や追跡の流れを短時間で確かめたりするための設定。
 * StopやリトライではシーンがJSONから作り直されるため、保存しないComponentのメンバに持たせると毎回初期値へ戻ってしまう。
 * かといってJSONへ保存すると、デバッグ用の状態がシーンデータに残る。
 * そのためstaticに持たせ、シーンのJSONには保存せずにPlay/Stopをまたいで値を保持する。
 */
class EnemyBehaviorDebugSettings
{
private:
	static float sTimeScale;		//敵の行動速度の倍率。移動・アニメーション・AIのタイマーにまとめて掛かる
	static bool sIsCookingSkipped;	//調理から始める設定の敵を、巡回から始めさせるか

public:
	/**
	 * @brief 敵の行動速度の倍率を返す
	 * @return 敵のGameObjectへ渡す経過時間の倍率
	 */
	static float GetTimeScale();

	/**
	 * @brief 敵の行動速度の倍率を設定する
	 * @param timeScale 経過時間の倍率。0で停止し、0～GameObject::MaxTimeScaleの範囲に収める
	 */
	static void SetTimeScale(float timeScale);

	/**
	 * @brief 調理から始める設定の敵を、巡回から始めさせる状態かを返す
	 * @return Play開始時の調理を飛ばす場合はtrue
	 */
	static bool IsCookingSkipped();

	/**
	 * @brief 調理から始める設定の敵を、巡回から始めさせるかを切り替える
	 *
	 * Play開始時の初期ステートだけに影響し、すでに調理中の敵を巡回へ切り替えるものではない。
	 * Play中にすぐ巡回させる場合はEnemyAIController::ForcePatrolを使う。
	 * @param isSkipped Play開始時の調理を飛ばす場合はtrue
	 */
	static void SetCookingSkipped(bool isSkipped);
};
