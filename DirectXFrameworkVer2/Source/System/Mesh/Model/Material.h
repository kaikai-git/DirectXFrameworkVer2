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
		MaterialData material;
	};

	MaterialData mMaterial{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>mConstantBufferMaterial;

public:
	Material() {};
	Material(MaterialData mtr)
	{
		Create(mtr);
	}

	//GPUにメモリを確保
	bool Create(MaterialData mtrl)
	{
		ID3D11Device* device;
		device = Renderer::GetDevice();

		//コンスタントバッファ作成
		bool sts = Renderer::CreateConstantBuffer
		(
			sizeof(ConstantBufferMaterial),
			mConstantBufferMaterial.GetAddressOf()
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
		mMaterial.textureEnable = mtrl.textureEnable;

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
			mConstantBufferMaterial.Get(),
			0,
			nullptr,
			&cb,
			0,
			0
		);

		//コンスタントバッファ４をb4レジスタへセット（頂点シェーダー用）
		deviceContext->VSSetConstantBuffers(4, 1, mConstantBufferMaterial.GetAddressOf());

		//コンスタントバッファ4をb4レジスタへセット（ピクセルシェーダー用）
		deviceContext->PSSetConstantBuffers(4, 1, mConstantBufferMaterial.GetAddressOf());

	}

	//GPUへセット
	void SetGPU()
	{
		ID3D11DeviceContext* deviceContext;
		deviceContext = Renderer::GetDeviceContext();

		//コンスタントバッファ４をb4レジスタへセット（頂点シェーダー用）
		deviceContext->VSSetConstantBuffers(4, 1, mConstantBufferMaterial.GetAddressOf());

		//コンスタントバッファ4をb4レジスタへセット（ピクセルシェーダー用）
		deviceContext->PSSetConstantBuffers(4, 1, mConstantBufferMaterial.GetAddressOf());
	}

	void SetMaterial(const MaterialData& mtrl)
	{
		ConstantBufferMaterial cb{};

		cb.material = mtrl;

		ID3D11DeviceContext* deviceContext;
		deviceContext = Renderer::GetDeviceContext();

		deviceContext->UpdateSubresource
		(
			mConstantBufferMaterial.Get(),
			0,
			nullptr,
			&cb,
			0,
			0
		);
		//コンスタントバッファ４をb4レジスタへセット（頂点シェーダー用）
		deviceContext->VSSetConstantBuffers(4, 1, mConstantBufferMaterial.GetAddressOf());

		//コンスタントバッファ4をb4レジスタへセット（ピクセルシェーダー用）
		deviceContext->PSSetConstantBuffers(4, 1, mConstantBufferMaterial.GetAddressOf());
	}

	bool IsTextureEnabled() {
		return mMaterial.textureEnable == TRUE;
	}
};