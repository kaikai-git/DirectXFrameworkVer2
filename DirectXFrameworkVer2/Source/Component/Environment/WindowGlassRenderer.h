#pragma once
#include "Component.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "VertexTypes.h"
#include <vector>
#include <wrl/client.h>

/**
 * @brief ガラス風の板ポリゴンを描画
 *
 * Transformの位置と回転が板ポリゴンの中心と向き、X・Yスケールが板ポリゴンの幅と高さになる。
 * 板ポリゴンには当たり判定が無いので、窓を塞ぐには同じオブジェクトにBoxColliderを付ける。
 */
class WindowGlassRenderer : public Component
{
	DECLARE_COMPONENT(WindowGlassRenderer)

public:
	// b8のWindowGlassBufferと一致させ、窓ごとの設定が混ざらないよう描画ごとに更新する。
	// HLSLの定数は16バイト境界をまたげないので、Vector3とfloatを組にして配置をそろえる。
	struct GlassConstants
	{
		DirectX::SimpleMath::Vector3 viewPosition;		// カメラのワールド座標
		float transparency;								// 透過光と表面色の混合率。1で奥の景色だけ、0で表面色だけ
		DirectX::SimpleMath::Vector3 viewForward;		// カメラの前方向。距離に応じて、ぼかしの大きさを画面上の大きさへ換算するために使う
		float blurRadius;								// ぼかしの半径

		DirectX::SimpleMath::Vector3 tintColor;			// 透過光へ乗算する色。ガラスを通った光の色味を決める。
		float grain;									// 読み取り位置をピクセルごとに回転させる強さ。0で回転せず、大きいほど細かなパーティクルが目立つ。

		DirectX::SimpleMath::Vector3 surfaceColor;		// ガラス表面の濁りの色。ライトと環境光の明るさを掛けて使う。
		float padding;
		DirectX::SimpleMath::Vector2 viewportSize;		// 描画先のピクセル数。
		// 投影行列の_11と_22。視点からの距離1あたりの世界の長さをNDCへ変換する倍率になる。
		DirectX::SimpleMath::Vector2 projectionScale;
	};

	/**
	 * @brief 窓の調整項目を登録し、描画対象の一覧へ加える
	 * @param owner 窓の板ポリゴンの位置と大きさを持つGameObject
	 * @param updateOrder 更新順序
	 */
	WindowGlassRenderer(GameObject* owner, int updateOrder = 100);
	/** @brief 破棄された窓を描かないよう、描画対象の一覧から外す */
	~WindowGlassRenderer() override;

	/**
	 * @brief 不透明描画の直後に、有効な窓をすべて描く
	 * @param renderer 描画中ウィンドウのRenderer。BeginGlassPassの状態で呼ぶ
	 */
	static void DrawAll(Renderer* renderer);

	/** @brief シェーダーをシーン開始時にコンパイルし、窓を初めて見た瞬間に画面が止まらないようにする */
	void StartRuntime() override;
	/** @brief Play時と同じ理由で、編集開始時にもシェーダーを用意する */
	void StartEditor() override;

	/**
	 * @brief 板ポリゴンが視錐台の完全に外にあるか判定し、不要なシーンカラーのコピーを避ける
	 * @param paneWorld 板ポリゴンのワールド行列
	 * @param viewProjection ビュー行列と投影行列の積
	 * @return 視錐台と交差する可能性があればtrue
	 */
	static bool IsPaneInView(const DirectX::SimpleMath::Matrix& paneWorld,
		const DirectX::SimpleMath::Matrix& viewProjection);

private:
	/** @brief 窓が画面に入るときだけシーンカラーをコピーし、ぼかして描く @param renderer 描画中ウィンドウのRenderer */
	void DrawGlass(Renderer* renderer);
	/**
	 * @brief シェーダーと板ポリゴンの描画資源を一度だけ作る
	 * @return 描画資源がそろっていればtrue
	 */
	bool EnsureResources();

	// シーン破棄より後まで残るよう、関数内staticではなくクラスのstaticとして持つ。
	static std::vector<WindowGlassRenderer*> sInstances;

	float mTransparency = 0.78f;
	DirectX::SimpleMath::Vector3 mTintColor = DirectX::SimpleMath::Vector3(0.85f, 0.92f, 0.88f);
	DirectX::SimpleMath::Vector3 mSurfaceColor = DirectX::SimpleMath::Vector3(0.32f, 0.38f, 0.34f);
	float mBlurRadius = 0.8f;
	float mGrain = 0.35f;

	bool mTriedResources = false;
	Shader mShader;
	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mGlassBuffer;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> mSampler;
};
