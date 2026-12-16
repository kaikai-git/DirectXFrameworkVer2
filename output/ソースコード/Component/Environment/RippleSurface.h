#pragma once

#include "Component/Common/MeshRenderer.h"
#include <array>
#include <wrl/client.h>

/** @brief MeshRendererで液面モデルを描き、着水による複数の波紋を光沢に反映する */
class RippleSurface : public MeshRenderer
{
	DECLARE_COMPONENT(RippleSurface)

public:
	/**
	 * @brief 波紋と液面の設定をInspectorとシーン保存の対象に登録する
	 * @param owner Transformで液面の位置と大きさを指定するGameObject
	 * @param updateOrder 更新順序
	 */
	explicit RippleSurface(GameObject* owner, int updateOrder = 50);

	void StartRuntime() override;
	void UpdateRuntime() override;
	void Draw(Renderer* renderer) override;

	/**
	 * @brief 滴の移動区間と液面の交点を求め、着水点に波紋を登録する
	 * @param ray 滴がこのステップで移動する区間を表すワールド空間のレイ
	 * @param outPosition 着水時に交点のワールド座標を書き込む出力先
	 * @return 描画する液面に着水した場合はtrue
	 */
	bool TryImpact(const Physics::Ray& ray, DirectX::SimpleMath::Vector3& outPosition);
	std::size_t GetActiveRippleCount() const { return mRippleCount; }

protected:
	bool BindDrawShader() override;

private:
	// シェーダーのMAX_RIPPLESと同じ数を確保する。
	// 枠が埋まった状態で着水すると、TryImpactは最も古い波紋を捨てて新しい波紋を入れる。
	static constexpr std::size_t MaxRipples = 8;

	/** @brief 着水した場所を液面のUVで保持し、描画時にワールド単位の波へ変換する */
	struct Ripple
	{
		DirectX::SimpleMath::Vector2 uv;	///< 着水点の液面UV。モデルBoundsの中心が(0.5, 0.5)
		float age = 0.0f;					///< 着水してからの経過時間（秒）。シェーダーは波の先端までの距離に使う
	};

	/**
	 * @brief 液面上の座標を波紋の計算に使うUVと対応させる
	 * @param world UVが0～1のXZ平面からワールド空間へ変換する行列の出力先
	 * @return 有効な液面に対して逆変換可能な行列が得られた場合はtrue
	 */
	bool TryGetSurfaceWorld(DirectX::SimpleMath::Matrix& world);

	/** @brief 液面を描くためのシェーダーと定数バッファを準備する */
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
	Shader mRippleShader;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstants;	//RippleSurfacePixelShaderのb9へ渡す定数バッファ
};
