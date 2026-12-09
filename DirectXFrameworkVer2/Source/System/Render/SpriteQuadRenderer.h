#pragma once
#include <SimpleMath.h>

class Renderer;
class Texture;
class Shader;

/**
 * @brief 中心を原点とする一辺1の四角形に画像を貼り、ワールド空間へ描画する
 *
 * SpriteRendererとワールド空間のマーカーで共通の四角形とShaderを1つだけ作って共有し、
 * 描画ごとにワールド行列だけを差し替える。
 */
class SpriteQuadRenderer
{
public:
	/**
	 * @brief 共有の四角形を専用シェーダーで描き、既存Spriteのシェーダーを変更せず拡張する
	 * @param renderer 描画中ウィンドウのRenderer
	 * @param texture 描画する画像。nullptrなら画像を解除する
	 * @param worldMatrix 四角形へ適用するワールド行列
	 * @param shader 呼び出し側が定数を設定済みのシェーダー
	 */
	static void DrawWithShader(Renderer* renderer, Texture* texture,
		const DirectX::SimpleMath::Matrix& worldMatrix, Shader& shader);
	/**
	 * @brief 指定したワールド行列で画像を描画する
	 * @param renderer 描画中ウィンドウのRenderer
	 * @param texture 描画する画像。nullptrの場合は直前に設定された画像を外して描画する
	 * @param worldMatrix 一辺1の四角形へ適用するワールド行列
	 */
	static void Draw(
		Renderer* renderer,
		Texture* texture,
		const DirectX::SimpleMath::Matrix& worldMatrix);

	/**
	 * @brief 描画中ウィンドウの画面と平行な正方形として画像を描画する
	 * @param renderer 描画中ウィンドウのRenderer。保持しているビュー行列から板ポリゴンの向きを決める
	 * @param texture 描画する画像
	 * @param center 画像の中心のワールド座標
	 * @param size 画像の一辺の長さ（ワールド単位）
	 */
	static void DrawBillboard(
		Renderer* renderer,
		Texture& texture,
		const DirectX::SimpleMath::Vector3& center,
		float size);

private:
	/**
	 * @brief 共有する四角形とShaderを、最初の描画時に一度だけ作成する
	 * @return 描画に必要な資源がそろっている場合はtrue
	 */
	static bool EnsureResources();
};
