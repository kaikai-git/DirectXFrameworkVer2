#pragma once

#include <SimpleMath.h>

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
	 * @brief 被ダメージを表す画面端の色付きビネットの状態
	 */
	struct DamageVignette
	{
		DirectX::SimpleMath::Vector3 color;	// 画面端へ近づける色
		float intensity = 0.0f;				// 0で無効。1を超えると色が最大になる範囲が中央へ広がる
		float radius = 0.0f;				// 色が付き始める画面中央からの距離（中央0、上下左右の端1）。負の値で中央まで色が付く
		float smoothness = 0.0f;			// 色が付き始めてから最大になるまでの距離の幅
	};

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

	/**
	 * @brief 被ダメージを表す画面端の色付きビネットを設定する
	 * @param vignette 設定する色・強さ・範囲。NaNや範囲外の値はシェーダーで扱える値へ補正する
	 */
	static void SetDamageVignette(const DamageVignette& vignette);

	/** @brief 被ダメージのビネットを無効にする */
	static void ClearDamageVignette();

	/** @return 補正済みの被ダメージのビネットの状態 */
	static const DamageVignette& GetDamageVignette() { return sDamageVignette; }

private:
	static float sVisionBlurStrength;
	static float sVisionBlurRadiusPixels;
	static DamageVignette sDamageVignette;
};
