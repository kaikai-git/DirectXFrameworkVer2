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
	ComPtr<ID3D11Buffer> m_IndexBuffer;

public:
	void Create(const std::vector<unsigned int>&indices)
	{
		//デバイスを取得
		ID3D11Device* device = nullptr;
		device = Renderer::GetDevice();
		assert(device);	//deviceが存在することを確認

		//インデックスバッファを作成
		//bool sts = renderer::Create
	}
};