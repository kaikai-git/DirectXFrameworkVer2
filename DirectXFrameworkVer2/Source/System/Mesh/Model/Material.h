#pragma once
#include <Windows.h>
#include <wrl/client.h>
#include "Renderer.h"
#include "Mesh.h"
class Material
{
private:

	struct ConstantBufferMaterial
	{
		MATERIAL material;
	};

	MATERIAL mMaterial{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>constantBufferMaterial;

public:
	Material() {};
	Material(MATERIAL mtr)
	{
		Create(mtr);
	}

	//GPUにメモリを確保
	bool Create(MATERIAL mtrl)
	{
		ID3D11Device* device;
		device = Renderer::GetDevice();

		//コンスタントバッファ作成
		bool sts = Renderer::CreateConstantBuffer
		(
			sizeof(ConstantBufferMaterial),
			constantBufferMaterial.GetAddressOf()
		);

		if (!sts)
		{
			MessageBox(NULL, "CreateBuffer(constant buffer Material)error", "Error", MB_OK);
			return false;
		}

		mMaterial.ambient = mtrl.ambient;
		mMaterial.diffuse = mtrl.diffuse;
		mMaterial.specular = mtrl.specular;
		mMaterial.emission = mtrl.emission;
		mMaterial.shiness = mtrl.shiness;
		mMaterial.TextureEnable = mtrl.TextureEnable;

		Update();

		return true;

	}

	//GPUへ送るデータの更新
	void Update()
	{
		ConstantBufferMaterial cb{};
		cb.material = mMaterial;

		ID3D11DeviceContext* deviceContext;
		deviceContext = Renderer::GetDeviceContext();

		deviceContext->UpdateSubresource
		(
			constantBufferMaterial.Get(),
			0,
			nullptr,
			&cb,
			0,
			0
		);

		//コンスタントバッファ４をb4レジスタへセット（頂点シェーダー用）
		deviceContext->VSSetConstantBuffers(4, 1, constantBufferMaterial.GetAddressOf());

		//コンスタントバッファ4をb4レジスタへセット（ピクセルシェーダー用）
		deviceContext->PSSetConstantBuffers(4, 1, constantBufferMaterial.GetAddressOf());

	}

	//GPUへセット
	void SetGPU()
	{
		ID3D11DeviceContext* deviceContext;
		deviceContext = Renderer::GetDeviceContext();

		//コンスタントバッファ４をb4レジスタへセット（頂点シェーダー用）
		deviceContext->VSSetConstantBuffers(4, 1, constantBufferMaterial.GetAddressOf());

		//コンスタントバッファ4をb4レジスタへセット（ピクセルシェーダー用）
		deviceContext->PSSetConstantBuffers(4, 1, constantBufferMaterial.GetAddressOf());
	}

	void SetMaterial(const MATERIAL& mtrl)
	{
		ConstantBufferMaterial cb{};

		cb.material = mtrl;

		ID3D11DeviceContext* deviceContext;
		deviceContext = Renderer::GetDeviceContext();

		deviceContext->UpdateSubresource
		(
			constantBufferMaterial.Get(),
			0,
			nullptr,
			&cb,
			0,
			0
		);
		//コンスタントバッファ４をb4レジスタへセット（頂点シェーダー用）
		deviceContext->VSSetConstantBuffers(4, 1, constantBufferMaterial.GetAddressOf());

		//コンスタントバッファ4をb4レジスタへセット（ピクセルシェーダー用）
		deviceContext->PSSetConstantBuffers(4, 1, constantBufferMaterial.GetAddressOf());
	}

	bool isTextureEnable() {
		return mMaterial.TextureEnable == TRUE;
	}
};