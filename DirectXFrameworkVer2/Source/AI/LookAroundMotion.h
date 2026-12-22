#pragma once
#include <SimpleMath.h>

/**
 * @brief 立ち止まって、正面を中心に左右を見回す首振りの向きを計算する
 *
 * 捜索と巡回で、着いた場所の周りを確かめるときに同じ見回し方を使うためにまとめる。
 * 向きを計算するだけで、敵を回す処理は呼び出し側がEnemyMover::LookAtDirectionへ渡して行う。
 */
class LookAroundMotion
{
public:
	/**
	 * @brief 見回しを最初から始める
	 * @param forward 見回しの中心にする向き。ふつうは敵の今の正面を渡す
	 */
	void Begin(const DirectX::SimpleMath::Vector3& forward);

	/**
	 * @brief 時間を進め、今向くべき方向を求める
	 *
	 * 中心の向きから、経過時間に応じて左右へ滑らかに振った方向を返す。
	 * @param deltaTime 前フレームからの経過時間
	 * @return 今向くべき水平方向
	 */
	DirectX::SimpleMath::Vector3 Update(float deltaTime);

	/** @brief 正面から左右を見て正面へ戻る1周期の時間。左右を1回ずつ見終えるのにかかる時間の目安に使う */
	float GetCycleDuration() const { return mCycleDuration; }

private:
	float mCycleDuration = 4.0f;		// 正面から左右を見て正面へ戻る1周期の時間
	float mAngleDegrees = 60.0f;		// 基準方向から左右へ向ける角度
	float mElapsedTime = 0.0f;			// 見回しを開始してからの経過時間
	// 左右の見回し角度を計算する基準となる水平方向
	DirectX::SimpleMath::Vector3 mBaseDirection = DirectX::SimpleMath::Vector3::Forward;
};
