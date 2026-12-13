#pragma once
#include <d3d11.h>
#include <memory>

#include <wrl/client.h>	//ComPtrの定義を含むヘッダファイル

using Microsoft::WRL::ComPtr;

class Texture
{
	
private:
	ComPtr<ID3D11ShaderResourceView>mSRV{};		//テクスチャやバッファデータをシェーダーが読み取り可能な形式にラップする
	int mWidth = 0;	//幅
	int mHeight = 0;	//高さ
	int mBPP = 0;	//1ピクセルあたりのチャンネル数（色成分の数）

	/**
	 * @brief デコード済みのRGBAピクセルからテクスチャとSRVを生成する
	 * @param pixels mWidth×mHeight分のRGBAピクセル。生成後の解放は呼び出し側が行う
	 * @return 生成に成功した場合はtrue
	 */
	bool CreateFromPixels(const unsigned char* pixels);

public:
	/** @brief マテリアルが使用する画像を保持し、複数のモデルで同じテクスチャを共有する */
	struct TextureType
	{
		std::shared_ptr<Texture> diffuse;

	};
	Texture();
	~Texture();
	bool Load(const std::string& fileName);
	bool LoadFromMemory(const unsigned char* data, int len);
	void SetGPU();
};

