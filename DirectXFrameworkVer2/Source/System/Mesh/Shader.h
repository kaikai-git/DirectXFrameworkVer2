#pragma once
#include	<d3d11.h>
#include	<string>
#include	<wrl/client.h>	//ComPtrを使用できるようにする
#include	<vector>
class Renderer;
using Microsoft::WRL::ComPtr;
enum class InputElementType
{
	SPRITE,
	MODEL,
	SHADOW
};

class Shader
{
public:

	// 失敗時は未初期化状態になり、呼び出し側は描画をスキップする。
	[[nodiscard]] HRESULT Create(std::string vs, std::string ps, InputElementType inputElementType);
	bool IsValid() const { return m_pVertexShader && m_pPixelShader && m_pVertexLayout; }

	/**
	 * @brief 描画用途に応じた頂点InputLayoutの定義を返す
	 * @param type 頂点入力の用途
	 * @return InputLayoutの要素定義
	 */
	static std::vector<D3D11_INPUT_ELEMENT_DESC> GetLayoutDescription(InputElementType type);


	void SetGPU();

private:
	ComPtr<ID3D11VertexShader>m_pVertexShader;	//頂点シェーダー
	ComPtr<ID3D11PixelShader> m_pPixelShader;	//ピクセルシェーダー
	ComPtr<ID3D11InputLayout> m_pVertexLayout;	//頂点レイアウト

};

