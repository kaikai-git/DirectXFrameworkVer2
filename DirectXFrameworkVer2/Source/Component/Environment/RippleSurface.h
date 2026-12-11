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
	// 枠が埋まった状態で着水すると、AddImpactは最も古い波紋を捨てて新しい波紋を入れる。
	static constexpr std::size_t MaxRipples = 8;

	/** @brief 着水した場所を液面のUVで保持し、描画時にワールド単位の波へ変換する */
	struct Ripple
	{
		DirectX::SimpleMath::Vector2 uv;	///< 着水点の液面UV。上面の中心が(0.5, 0.5)
		float age = 0.0f;					///< 着水してからの経過時間（秒）。シェーダーは波の先端までの距離に使う
	};

	/**
	 * @brief 液面の描画と着水判定で共通の座標変換を取得する
	 * @param world 単位平面からワールド空間へ変換する行列の出力先
	 * @return 有効なBoxColliderと面積がある場合はtrue
	 */
	bool TryGetSurfaceWorld(DirectX::SimpleMath::Matrix& world) const;

	/** @brief 液面を描くためのシェーダー、平面、定数バッファを準備する */
	void InitResources();

	float mSpeed = 17.0f;			//波紋の先端が広がる速さ（ワールド単位/秒）
	float mAmplitude = 0.075f;		//波の高さ。法線の傾きの強さとして効く
	float mWavelength = 1.4f;		//波1つ分の長さ（ワールド単位）
	float mDecay = 1.6f;			//経過時間に対して振幅を指数関数的に弱める割合
	float mLifetime = 2.1f;			//波紋を消すまでの時間（秒）。最後の25%で振幅を0へ近づける
	DirectX::SimpleMath::Vector3 mColor{ 0.18f, 0.013f, 0.021f };	//液面のベースカラー
	float mGloss = 32.0f;			//鏡面ハイライトの鋭さ（指数）。大きいほど小さく鋭い光になる
	float mSpecular = 0.75f;		//鏡面ハイライトの強さ

	std::array<Ripple, MaxRipples> mRipples{};	//生きている波紋。先頭ほど古い順に詰めて並べる
	std::size_t mRippleCount = 0;				//mRipplesの先頭から何個が有効か
	bool mTriedResources = false;				//描画リソースの作成を試したか。失敗したときに毎フレーム作り直さないために使う
	Shader mShader;
	VertexBuffer<Vertex3D> mVertexBuffer;		//中心が原点、1辺が1のXZ平面
	IndexBuffer mIndexBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstants;	//RippleSurfacePixelShaderのb9へ渡す定数バッファ
};
