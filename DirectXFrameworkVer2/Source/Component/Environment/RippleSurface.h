#pragma once

#include "Component.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "VertexTypes.h"
#include <array>
#include <wrl/client.h>

class BoxCollider;

/** @brief BoxColliderの上面に液面を描き、着水による複数の波紋を光沢に反映する */
class RippleSurface : public Component
{
	DECLARE_COMPONENT(RippleSurface)

public:
	/**
	 * @brief 波紋と液面の設定をInspectorとシーン保存の対象に登録する
	 * @param owner 液面の寸法をBoxColliderで指定するGameObject
	 * @param updateOrder 更新順序
	 */
	explicit RippleSurface(GameObject* owner, int updateOrder = 50);

	void StartRuntime() override;
	void UpdateRuntime() override;
	void StartEditor() override;
	void Draw(Renderer* renderer) override;

	/**
	 * @brief 液面内の着水点に波紋を登録する
	 * @param position BoxCollider上面との交点（ワールド座標）
	 * @return 上面の描画範囲内で受理した場合はtrue
	 */
	bool AddImpact(const DirectX::SimpleMath::Vector3& position);
	std::size_t GetActiveRippleCount() const { return mRippleCount; }

private:
	// シェーダーのMAX_RIPPLESと同じ数を確保する。
	static constexpr std::size_t MaxRipples = 8;

	/** @brief 着水した場所を液面のUVで保持し、描画時にワールド単位の波へ変換する */
	struct Ripple
	{
		DirectX::SimpleMath::Vector2 uv;
		float age = 0.0f;
	};

	/**
	 * @brief 液面の描画と着水判定で共通の座標変換を取得する
	 * @param world 単位平面からワールド空間へ変換する行列の出力先
	 * @return 有効なBoxColliderと面積がある場合はtrue
	 */
	bool TryGetSurfaceWorld(DirectX::SimpleMath::Matrix& world) const;

	/** @brief 液面を描くためのシェーダー、平面、定数バッファを準備する */
	void InitResources();

	float mSpeed = 17.0f;
	float mAmplitude = 0.075f;
	float mWavelength = 1.4f;
	float mDecay = 1.6f;
	float mLifetime = 2.1f;
	DirectX::SimpleMath::Vector3 mColor{ 0.18f, 0.013f, 0.021f };
	float mGloss = 32.0f;
	float mSpecular = 0.75f;

	std::array<Ripple, MaxRipples> mRipples{};
	std::size_t mRippleCount = 0;
	bool mTriedResources = false;
	Shader mShader;
	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstants;
};
