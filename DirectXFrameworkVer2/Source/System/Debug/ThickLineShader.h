#pragma once
#include "Shader.h"
#include <d3d11.h>
#include <wrl/client.h>

/**
 * @brief デバッグ用の線（LINELIST）を、画面上で指定したピクセル幅で描くシェーダー
 *
 * D3D11の線は太さを指定できず常に1ピクセルで描かれるため、ジオメトリシェーダーで線1本を画面上の四角形へ広げる。
 * 頂点とインデックスは通常のデバッグ線と同じく、ワールド座標のVertex3DをLINELISTで描く形で作ればよく、
 * 通常のデバッグ線用シェーダーの代わりにこのSetGPUを呼ぶだけで太くできる。
 * 太さはピクセル単位なので、カメラからの距離や見る角度によらず同じ太さで見える。
 *
 * 描き終えたら必ずUnbindを呼ぶこと。Shaderクラスを通さずにシェーダーを設定する描画もあり、
 * 線を受け取るジオメトリシェーダーが残ったままだと、そちらで三角形を描いたときに入力の形が合わず何も描かれなくなる。
 */
class ThickLineShader
{
public:
	/**
	 * @brief シェーダーと、太さを渡す定数バッファを作成する
	 * @return 作成結果。失敗した場合はIsValidがfalseのままになる
	 */
	[[nodiscard]] HRESULT Create();

	bool IsValid() const { return mShader.IsValid() && mConstantBuffer; }

	/**
	 * @brief シェーダーを設定し、これから描く線の太さを渡す
	 *
	 * 太さを変えて描き分ける場合は、DrawIndexedのたびに呼び直す。
	 * @param lineWidth 線の太さ（ピクセル）。1ピクセル未満は1ピクセルとして扱う
	 * @return 描画できる状態にできた場合はtrue。作成に失敗している場合や、ビューポートが設定されていない場合はfalse
	 */
	bool SetGPU(float lineWidth);

	/** @brief SetGPUで設定したジオメトリシェーダーを外す。太線を描き終えたら必ず呼ぶ */
	static void Unbind();

private:
	Shader mShader;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstantBuffer;	//ビューポートの大きさと線の太さをジオメトリシェーダーへ渡す
};
