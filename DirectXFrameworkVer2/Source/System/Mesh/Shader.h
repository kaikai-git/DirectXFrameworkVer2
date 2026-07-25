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
	MODEL
};

class Shader
{
public:

	void Create(std::string vs, std::string ps, InputElementType inputElementType);

	std::vector<D3D11_INPUT_ELEMENT_DESC> GetLayoutDescription(InputElementType type);


	void SetGPU();

private:
	ComPtr<ID3D11VertexShader>m_pVertexShader;	//頂点シェーダー
	ComPtr<ID3D11PixelShader> m_pPixelShader;	//ピクセルシェーダー
	ComPtr<ID3D11InputLayout> m_pVertexLayout;	//頂点レイアウト

};

