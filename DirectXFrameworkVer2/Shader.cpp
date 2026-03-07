#include "Shader.h"
#include "Renderer.h"

//=======================================
//Shader作成
//=======================================
void Shader::Create(std::string vs, std::string ps,InputElementType inputElementType)
{
	//頂点データの定義 DIした方が拡張性あるか？
	std::vector<D3D11_INPUT_ELEMENT_DESC> layout = GetLayoutDescription(inputElementType);


	unsigned int numElements = static_cast<unsigned int>(layout.size());

	ID3D11Device* device = Renderer::GetDevice();

	//頂点シェーダーオブジェクトを生成、同時に頂点レイアウトも生成
	HRESULT hr = Renderer::CreateVertexShader(
		&m_pVertexShader,
		&m_pVertexLayout,
		layout.data(),
		numElements,
		vs.c_str()
	);

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreateVertexShader error", "error", MB_OK);
		return;
	}


	//ピクセルシェーダーを生成
	hr = Renderer::CreatePixelShader	//ピクセルシェーダーオブジェクトを生成
	(
		&m_pPixelShader,
		ps.c_str()
	);

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreatePixelShader error", "error", MB_OK);
		return;
	}

	return;
}

std::vector<D3D11_INPUT_ELEMENT_DESC> Shader::GetLayoutDescription(InputElementType type)
{
	switch (type)
	{
	case InputElementType::SPRITE: // 2D用
		return {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};

	case InputElementType::MODEL: // 3D用
	default:
		return {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};
	}
}

//=======================================
//GPUにデータを送る
//=======================================
void Shader::SetGPU()
{
	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

	//レンダリングパイプラインにセット
	deviceContext->VSSetShader(m_pVertexShader.Get(), nullptr, 0);	//頂点シェーダーをセット
	deviceContext->PSSetShader(m_pPixelShader.Get(), nullptr, 0);	//ピクセルシェーダーをセット
	deviceContext->IASetInputLayout(m_pVertexLayout.Get());	//頂点シェーダーをセット


}