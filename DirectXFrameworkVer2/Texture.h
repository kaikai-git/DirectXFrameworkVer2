#pragma once
#include <d3d11.h>

#include <wrl/client.h>	//ComPtrの定義を含むヘッダファイル

using Microsoft::WRL::ComPtr;

class Texture
{
	
private:
	ComPtr<ID3D11ShaderResourceView>srv{};		//テクスチャやバッファデータをシェーダーが読み取り可能な形式にラップする
	int width = 0;	//幅
	int height = 0;	//高さ
	int bpp = 0;	//bpp


public:
	enum TextureType
	{
		Diffuse,

	};
	Texture();
	~Texture();
	bool Load(const std::string& fileName);
	void SetGPU();
};

