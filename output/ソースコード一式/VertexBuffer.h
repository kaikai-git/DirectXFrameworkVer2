#pragma once
#include <vector>
#include <wrl/client.h>		//Comptrに必要
#include <cstring>
#include "Renderer.h"

using Microsoft::WRL::ComPtr;


//-----------------------------------------------------------------------------
//VertexBufferクラス
//-----------------------------------------------------------------------------
template<typename T> class VertexBuffer
{
	ComPtr<ID3D11Buffer> mVertexBuffer;

public:

	void Create(const std::vector<T>& vertices)
	{
		mVertexBuffer.Reset();

		//デバイス取得
		ID3D11Device* device = nullptr;
		device = Renderer::GetDevice();
		assert(device);	//デバイスが存在することを確認

		//頂点バッファ作成
		bool sts = Renderer::CreateVertexBufferWrite(
			sizeof(T),						//頂点当たりバイト数
			(unsigned int)vertices.size(),	//頂点数
			(void*)vertices.data(),			//頂点バッファデータ格納メモリ先頭アドレス
			&mVertexBuffer					//頂点バッファ
		);

		assert(sts == true);	//結果を確認
	}

	void SetGPU()
	{
		//デバイスコンテキスト取得
		ID3D11DeviceContext* deviceContext = nullptr;
		deviceContext = Renderer::GetDeviceContext();

		//頂点バッファをセットする
		unsigned int stride = sizeof(T);
		unsigned offset = 0;
										//スロット番号
		deviceContext->IASetVertexBuffers(
			0,								//スロット0にセット
			1,								//バッファ数1
			mVertexBuffer.GetAddressOf(),	//バッファ
			&stride,						//1頂点のサイズ
			&offset							//先頭開始位置(0バイト目)
		);
	}

	/**
	 * @brief 動的頂点バッファの内容を更新する
	 * @param vertices バッファへ転送する頂点配列
	 */
	void Update(const std::vector<T>& vertices)
	{
		if (!mVertexBuffer || vertices.empty()) return;

		D3D11_MAPPED_SUBRESOURCE mapped{};
		ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
		const HRESULT result = deviceContext->Map(
			mVertexBuffer.Get(),
			0,
			D3D11_MAP_WRITE_DISCARD,
			0,
			&mapped
		);
		if (FAILED(result)) return;

		memcpy(mapped.pData, vertices.data(), sizeof(T) * vertices.size());
		deviceContext->Unmap(mVertexBuffer.Get(), 0);
	}
};
