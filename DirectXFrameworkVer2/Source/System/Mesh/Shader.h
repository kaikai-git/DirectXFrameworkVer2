#pragma once
#include	<d3d11.h>
#include	<string>
#include	<wrl/client.h>	//ComPtrを使用できるようにする
#include	<vector>
class Renderer;
using Microsoft::WRL::ComPtr;
enum class InputElementType
{
	Sprite,
	Model,
	Shadow
};

class Shader
{
public:

	// 失敗時は未初期化状態になり、呼び出し側は描画をスキップする。
	[[nodiscard]] HRESULT Create(std::string vs, std::string ps, InputElementType inputElementType);
	bool IsValid() const { return mVertexShader && mPixelShader && mVertexLayout; }

	/**
	 * @brief 描画用途に応じた頂点InputLayoutの定義を返す
	 * @param type 頂点入力の用途
	 * @return InputLayoutの要素定義
	 */
	static std::vector<D3D11_INPUT_ELEMENT_DESC> GetLayoutDescription(InputElementType type);

	/**
	 * @brief コンパイル済みシェーダーの共有キャッシュを空にする
	 *
	 * 作成済みのShaderは自身の参照で動き続ける。
	 * デバイスの破棄前と、編集したHLSLを次のCreateへ反映したいときに呼ぶ。
	 */
	static void ClearCache();

	void SetGPU();

private:
	ComPtr<ID3D11VertexShader>mVertexShader;	//頂点シェーダー
	ComPtr<ID3D11PixelShader> mPixelShader;	//ピクセルシェーダー
	ComPtr<ID3D11InputLayout> mVertexLayout;	//頂点レイアウト

};

