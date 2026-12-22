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

	/**
	 * @brief マテリアルの値を初期値にした定数バッファをGPUに確保する
	 *
	 * ロード画面の裏のワーカーがシーンを生成する際にも呼ばれるため、描画用コンテキストは使わない。
	 * パイプラインへの設定は、描画時に各RendererがSetGPUで行う。
	 * @param mtrl 設定するマテリアル
	 * @return 確保できた場合はtrue
	 */
	bool Create(MaterialData mtrl)
	{
		mMaterial.ambient = mtrl.ambient;
		mMaterial.diffuse = mtrl.diffuse;
		mMaterial.specular = mtrl.specular;
		mMaterial.emission = mtrl.emission;
		mMaterial.shiness = mtrl.shiness;
		mMaterial.textureEnable = mtrl.textureEnable;

		// UpdateSubresourceはメインスレッド専用の描画用コンテキストを使うため、値はバッファ生成時の初期データとして渡す。
		ConstantBufferMaterial cb{};
		cb.material = mMaterial;

		//コンスタントバッファ作成
		bool sts = Renderer::CreateConstantBuffer
		(
			sizeof(ConstantBufferMaterial),
			mConstantBufferMaterial.GetAddressOf(),
			&cb
		);

		if (!sts)
		{
			MessageBox(NULL, "CreateBuffer(constant buffer Material)error", "Error", MB_OK);
			return false;
		}

		return true;

	}

	//GPUへ送るデータの更新
	void Update()
	{
		SetMaterial(mMaterial);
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

		SetGPU();
	}

	bool IsTextureEnabled() {
		return mMaterial.textureEnable == TRUE;
	}
};