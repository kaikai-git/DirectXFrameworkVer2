#pragma once
#include	<vector>
#include	<wrl/client.h>
#include	"Renderer.h"

using Microsoft::WRL::ComPtr;	//COMオブジェクトの参照カウントを自動管理するスマートポインタ


//-----------------------------------------------------------------------------
//IndexBufferクラス 頂点の結び方を指定
//-----------------------------------------------------------------------------
class IndexBuffer
{
private:
	ComPtr<ID3D11Buffer> mIndexBuffer;
	DXGI_FORMAT mFormat;
public:
	template<typename T>
	void Create(const std::vector<T>&indices)
	{
		mIndexBuffer.Reset();

		//型のサイズをチェックしてフォーマットを決める。
		//intなら32
		if (sizeof(T) == sizeof(unsigned int))
		{
			mFormat = DXGI_FORMAT_R32_UINT;
		}
		//unsined shortなら16
		else
		{
			mFormat = DXGI_FORMAT_R16_UINT;
		}


		//デバイスを取得
		ID3D11Device* device = nullptr;
		device = Renderer::GetDevice();
		assert(device);	//deviceが存在することを確認

		//インデックスバッファを作成
		bool sts = Renderer::CreateIndexBuffer(
			sizeof(T),							//1つ当たりのサイズ
			(unsigned int)indices.size(),		//インデックス数
			(void*)indices.data(),				//インデックスデータ先頭アドレス
			&mIndexBuffer						//インデックスバッファ
		);

		assert(sts == true); //結果を確認
	}

	void SetGPU()
	{
		//デバイスコンテキスト取得
		ID3D11DeviceContext* deivceContext = nullptr;
		deivceContext = Renderer::GetDeviceContext();

		//インデックスバッファをセット									
		deivceContext->IASetIndexBuffer(
			mIndexBuffer.Get(),			//GetでComptrからポインタを取り出す
			mFormat,		//頂点数は現状4なのでR16 ただしindicesが unsigned short16bitである必要がある
			0							//開始位置通常0
		);
	}


};
