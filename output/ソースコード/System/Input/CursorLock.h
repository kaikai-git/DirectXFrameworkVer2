#pragma once

/**
 * @brief ゲーム中に視点操作用カーソルを隠してGameウィンドウ内へ固定する
 */
class CursorLock
{
public:
	/** @brief 現在のシーン更新フレームでカーソル固定を要求する */
	static void RequestLock();

	/**
	 * @brief 固定条件と入力を評価し、カーソル状態を更新する
	 * @param allowed 呼び出し側の状況がカーソルの固定を許す場合はtrue
	 */
	static void Update(bool allowed);

	/**
	 * @brief カーソルを固定して隠しているかを返す
	 * @return 固定中ならtrue
	 */
	static bool IsLocked();

	/** @brief カーソル固定を解除し、終了時の表示状態を復元する */
	static void Release();
};
