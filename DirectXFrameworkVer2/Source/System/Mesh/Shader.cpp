#include "Shader.h"
#include "Renderer.h"

#include <map>
#include <mutex>
#include <utility>

namespace
{
	struct CompiledShader
	{
		ComPtr<ID3D11VertexShader> vertexShader;
		ComPtr<ID3D11GeometryShader> geometryShader;
		ComPtr<ID3D11PixelShader> pixelShader;
		ComPtr<ID3D11InputLayout> vertexLayout;
	};

	// シェーダーの組み合わせごとのコンパイル結果。
	// ロード画面の裏でワーカーがシーンを生成している間は、メインスレッドとワーカーの両方からCreateが呼ばれる（SceneBuilder参照）。
	std::map<std::string, CompiledShader> shaderCache;
	// shaderCacheのmapを守る。コンパイル自体はロックの外で行う。
	std::mutex shaderCacheMutex;
}

//=======================================
//Shader作成
//=======================================
HRESULT Shader::Create(std::string vs, std::string ps,InputElementType inputElementType)
{
	return Create(std::move(vs), std::string(), std::move(ps), inputElementType);
}

HRESULT Shader::Create(std::string vs, std::string gs, std::string ps, InputElementType inputElementType)
{
	mVertexShader.Reset();
	mGeometryShader.Reset();
	mPixelShader.Reset();
	mVertexLayout.Reset();

	// 通常はビルド時に出力した.csoを読むだけだが、HLSLを編集した直後は実行時のコンパイルになり数百ミリ秒かかる。
	// どちらの場合もComponentの個体ごとに作り直さないよう、同じ組み合わせはGPUオブジェクトを共有して一度だけ作る。
	// 同じ頂点・ピクセルシェーダーでもジオメトリシェーダーの有無で別物になるため、キーにジオメトリシェーダーも含める。
	const std::string cacheKey = vs + '|' + gs + '|' + ps + '|' + std::to_string(static_cast<int>(inputElementType));
	{
		std::lock_guard<std::mutex> lock(shaderCacheMutex);
		const auto found = shaderCache.find(cacheKey);
		if (found != shaderCache.end())
		{
			mVertexShader = found->second.vertexShader;
			mGeometryShader = found->second.geometryShader;
			mPixelShader = found->second.pixelShader;
			mVertexLayout = found->second.vertexLayout;
			return S_OK;
		}
	}

	// 実行時のコンパイルになった場合は数百ミリ秒かかるため、ロックを外して作成する。
	// ロックしたままだと、ワーカーのコンパイル中にメインスレッドの別のシェーダー取得まで止まってしまう。

	ComPtr<ID3D11VertexShader> vertexShader;
	ComPtr<ID3D11GeometryShader> geometryShader;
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

	if (!gs.empty())
	{
		hr = Renderer::CreateGeometryShader(geometryShader.GetAddressOf(), gs.c_str());
		if (FAILED(hr))
		{
			OutputDebugStringA("Shader::Create: CreateGeometryShader failed.\n");
			return hr;
		}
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

	std::lock_guard<std::mutex> lock(shaderCacheMutex);
	// ロックを外している間に別のスレッドが同じ組み合わせを登録していた場合は、そちらを使って全員で同じGPUオブジェクトを共有する。
	const std::pair<std::map<std::string, CompiledShader>::iterator, bool> inserted = shaderCache.try_emplace(cacheKey, CompiledShader{ vertexShader, geometryShader, pixelShader, vertexLayout });
	const CompiledShader& shared = inserted.first->second;
	mVertexShader = shared.vertexShader;
	mGeometryShader = shared.geometryShader;
	mPixelShader = shared.pixelShader;
	mVertexLayout = shared.vertexLayout;
	return S_OK;
}

void Shader::ClearCache()
{
	std::lock_guard<std::mutex> lock(shaderCacheMutex);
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
	// ジオメトリシェーダーを使わないシェーダーでもnullptrで設定し直す。
	// 太線のデバッグ描画が設定した、線を受け取るジオメトリシェーダーが残ったまま三角形を描くと、入力の形が合わず何も描かれなくなるため。
	deviceContext->GSSetShader(mGeometryShader.Get(), nullptr, 0);
	deviceContext->PSSetShader(mPixelShader.Get(), nullptr, 0);	//ピクセルシェーダーをセット
	deviceContext->IASetInputLayout(mVertexLayout.Get());	//頂点シェーダーをセット


}
