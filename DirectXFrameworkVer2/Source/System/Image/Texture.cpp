#include	<iostream>
#include	"Texture.h"
#include	"stb_image.h"
#include	"Renderer.h"
//コンストラクタ
Texture::Texture()
{

}

//デストラクタ
Texture::~Texture()
{
	mSRV.Reset(); // 明示的にSRVを解放
}

//テクスチャをロード
bool Texture::Load(const std::string& fileName)
{
	bool sts = true;
	unsigned char* pixels = nullptr;

	//画像読み込み
	pixels = stbi_load(fileName.c_str(), &mWidth, &mHeight, &mBPP, 4);
	if (pixels == nullptr)
	{
		std::cout << fileName.c_str() << " Load error " << std::endl;
		return false;
	}

	//テクスチャ2Dリソース生成
	ComPtr<ID3D11Texture2D>pTexture;

	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = mWidth;		
	desc.Height = mHeight;
	desc.MipLevels = 1;							//みっぷマップの数縮小版を作らない
	desc.ArraySize = 1;							//単体のテクスチャ
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;	//RGBA
	desc.SampleDesc.Count = 1;					//アンチエイリアス無効
	desc.Usage = D3D11_USAGE_DEFAULT;			//メモリの読み書き権限GPUメイン
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;//用途の宣言
	desc.CPUAccessFlags = 0;					//CPUからは触らない

	//GPUに転送したいデータがCPUがワンおメモリのどこにどのような形でおかれているか指定
	D3D11_SUBRESOURCE_DATA subResource{};
	subResource.pSysMem = pixels;				//データの読み取り元アドレス
	subResource.SysMemPitch = desc.Width * 4;	//画像の横一行が何バイトか。今回は1ピクセル4バイト（RGBA)
	subResource.SysMemSlicePitch = 0;			//画像の一枚分が何バイトか。２Dテクスチャなら0らしい

	ID3D11Device* device = Renderer::GetDevice();

	HRESULT hr = device->CreateTexture2D(&desc, &subResource, pTexture.GetAddressOf());

	if (FAILED(hr))
	{
		stbi_image_free(pixels);
		return false;
	}

	//SRV生成
	hr = device->CreateShaderResourceView(pTexture.Get(), nullptr, mSRV.GetAddressOf());

	if (FAILED(hr))
	{
		stbi_image_free(pixels);
		return false;
	}

	//ピクセルイメージ解放
	stbi_image_free(pixels);

	return true;
}

bool Texture::LoadFromMemory(const unsigned char* data, int len)
{
	bool sts = true;
	unsigned char* pixels;

	//画像読み込み
	pixels = stbi_load_from_memory
	(
		data,			//画像データの先頭アドレス
		len,			//画像データの全バイト数
		&mWidth,			//画像の幅（ピクセル）
		&mHeight,		//画像の高さ（ピクセル）
		&mBPP,			//元ファイルに含まれるチャンネル数
		STBI_rgb_alpha	//取得したいチャンネル数
	);

	//テクスチャの2Dリソース生成
	ComPtr<ID3D11Texture2D>pTexture;

	//GPUに対しての画像の情報を作成
	D3D11_TEXTURE2D_DESC desc;

	//0で初期化
	ZeroMemory(&desc, sizeof(desc));

	desc.Width = mWidth;
	desc.Height = mHeight;
	desc.MipLevels = 1;							//みっぷマップの数縮小版を作らない
	desc.ArraySize = 1;							//単体のテクスチャ
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;	//RGBA
	desc.SampleDesc.Count = 1;					//アンチエイリアス無効
	desc.Usage = D3D11_USAGE_DEFAULT;			//メモリの読み書き権限GPUメイン
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;//用途の宣言
	desc.CPUAccessFlags = 0;					//CPUからは触らない

	//GPUにコピーするデータをCOUのどこに保存されているかの構造体
	D3D11_SUBRESOURCE_DATA	subResource{};
	subResource.pSysMem = pixels;				//初期データへのポインタ
	subResource.SysMemPitch = desc.Width * 4;	//テクスチャの１行目の先頭から次の行までの距離 *4はRGBAの1バイト* 4だから
	subResource.SysMemSlicePitch = 0;			//1つの深度レベルの先頭から次の深さレベルまでの距離　2D画像では0でいい

	ID3D11Device* device = Renderer::GetDevice();

	HRESULT hr = device->CreateTexture2D(&desc, &subResource, pTexture.GetAddressOf());		//2次元画像を生成

	if (FAILED(hr))
	{
		//HRESULTが16進数で表記されているためhexで16進数に直す
		std::cout << "LoadFromMemory ERROR : CreateTexture2D failed:" << std::hex << hr << std::endl;
		stbi_image_free(pixels);
		return false;
	}

	//SRV生成
	hr = device->CreateShaderResourceView(pTexture.Get(), nullptr, mSRV.GetAddressOf());
	if (FAILED(hr))
	{
		std::cout << "LoadFromMemory ERROR: CreateShaderResourceView failed: " << std::hex << hr << std::endl;
		stbi_image_free(pixels);
		return false;
	}

	//ピクセルイメージ解放
	stbi_image_free(pixels);

	return true;
}

//テクスチャをGPUにセット
void Texture::SetGPU()
{
	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
	deviceContext->PSSetShaderResources(0,1,mSRV.GetAddressOf());
}
