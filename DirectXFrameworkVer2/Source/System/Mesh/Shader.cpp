#include "Shader.h"
#include "Renderer.h"

//=======================================
//Shader作成
//=======================================
HRESULT Shader::Create(std::string vs, std::string ps,InputElementType inputElementType)
{
	m_pVertexShader.Reset();
	m_pPixelShader.Reset();
	m_pVertexLayout.Reset();
	ComPtr<ID3D11VertexShader> vertexShader;
	ComPtr<ID3D11PixelShader> pixelShader;
	ComPtr<ID3D11InputLayout> vertexLayout;
	//頂点データの定義 DIした方が拡張性あるか？
	std::vector<D3D11_INPUT_ELEMENT_DESC> layout = GetLayoutDescription(inputElementType);


	unsigned int numElements = static_cast<unsigned int>(layout.size());

	//頂点シェーダーオブジェクトを生成、同時に頂点レイアウトも生成
	HRESULT hr = Renderer::CreateVertexShader(
		vertexShader.GetAddressOf(),
		vertexLayout.GetAddressOf(),
		layout.data(),
		numElements,
		vs.c_str()
	);

	if (FAILED(hr))
	{
		OutputDebugStringA("Shader::Create: CreateVertexShader failed.\n");
		return hr;
	}


	//ピクセルシェーダーを生成
	hr = Renderer::CreatePixelShader	//ピクセルシェーダーオブジェクトを生成
	(
		pixelShader.GetAddressOf(),
		ps.c_str()
	);

	if (FAILED(hr))
	{
		OutputDebugStringA("Shader::Create: CreatePixelShader failed.\n");
		return hr;
	}

	m_pVertexShader = vertexShader;
	m_pPixelShader = pixelShader;
	m_pVertexLayout = vertexLayout;
	return S_OK;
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

	case InputElementType::SHADOW: // Shadow Passは位置だけを使用する
		return {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }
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
