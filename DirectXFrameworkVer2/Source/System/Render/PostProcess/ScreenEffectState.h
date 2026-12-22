#pragma once

/**
 * @brief ゲーム中の演出からポストプロセスへ渡す、保存しない画面効果の状態
 *
 * PostProcessの設定はJSONへ保存されるため、演出中だけ変化する値をそこへ書くと
 * 次回起動時まで効果が残ってしまう。演出用の値はこのクラスに分けて保持する。
 */
class ScreenEffectState
{
public:
	/**
	 * @brief 目覚めなどで使う視界ぼかしの強さを設定する
	 * @param strength ぼかしの強さ。0で無効、1で最大
	 * @param maxRadiusPixels 強さ1のときに画面端で周囲を参照する半径（1080p換算のピクセル）。実際の半径は画面の高さに比例させる
	 */
	static void SetVisionBlur(float strength, float maxRadiusPixels);

	/** @brief 視界ぼかしを無効にする */
	static void ClearVisionBlur();

	/** @return 0～1に制限した視界ぼかしの強さ */
	static float GetVisionBlurStrength() { return sVisionBlurStrength; }

	/** @return 強さ1のときに参照する半径（1080p換算のピクセル） */
	static float GetVisionBlurRadiusPixels() { return sVisionBlurRadiusPixels; }

private:
	static float sVisionBlurStrength;
	static float sVisionBlurRadiusPixels;
};
