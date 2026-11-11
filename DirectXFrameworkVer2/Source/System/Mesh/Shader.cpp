#include "Shader.h"
#include "Renderer.h"

#include <map>

namespace
{
	struct CompiledShader
	{
		ComPtr<ID3D11VertexShader> vertexShader;
		ComPtr<ID3D11PixelShader> pixelShader;
		ComPtr<ID3D11InputLayout> vertexLayout;
	};

	// シェーダーの組み合わせごとのコンパイル結果。
	// ロックを持たないため、ロード用ワーカーの動作中はメインスレッドからCreateを呼ばない（ScenePreloader参照）。
	std::map<std::string, CompiledShader> shaderCache;
}

//=======================================
//Shader作成
//=======================================
HRESULT Shader::Create(std::string vs, std::string ps,InputElementType inputElementType)
{
	mVertexShader.Reset();
	mPixelShader.Reset();
	mVertexLayout.Reset();

	// HLSLのコンパイルは1回で数百ミリ秒かかることがあり、Componentの個体ごとに行うとロードの大半を占める。
	// 同じ組み合わせはGPUオブジェクトを共有して、コンパイルを一度だけにする。
	const std::string cacheKey = vs + '|' + ps + '|' + std::to_string(static_cast<int>(inputElementType));
	const auto found = shaderCache.find(cacheKey);
	if (found != shaderCache.end())
	{
		mVertexShader = found->second.vertexShader;
		mPixelShader = found->second.pixelShader;
		mVertexLayout = found->second.vertexLayout;
		return S_OK;
	}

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

	mVertexShader = vertexShader;
	mPixelShader = pixelShader;
	mVertexLayout = vertexLayout;

	shaderCache.try_emplace(cacheKey, CompiledShader{ vertexShader, pixelShader, vertexLayout });
	return S_OK;
}

void Shader::ClearCache()
{
	shaderCache.clear();
}

std::vector<D3D11_INPUT_ELEMENT_DESC> Shader::GetLayoutDescription(InputElementType type)
{
	switch (type)
	{
	case InputElementType::Sprite: // 2D用
		return {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};

	case InputElementType::Shadow: // Shadow Passは位置だけを使用する
		return {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};

	case InputElementType::Model: // 3D用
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
	deviceContext->VSSetShader(mVertexShader.Get(), nullptr, 0);	//頂点シェーダーをセット
	deviceContext->PSSetShader(mPixelShader.Get(), nullptr, 0);	//ピクセルシェーダーをセット
	deviceContext->IASetInputLayout(mVertexLayout.Get());	//頂点シェーダーをセット


}
