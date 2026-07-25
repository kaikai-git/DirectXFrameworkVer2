#pragma once
#include "Collider.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "Mesh.h"

using namespace DirectX::SimpleMath;
/// <summary>
/// Boxコライダークラス
/// </summary>
class BoxCollider : public Collider
{

private:
	////// =====描画用データ===
	std::vector<VERTEX_3D> vertices;

	//インデックスデータ
	std::vector<unsigned int> indices;

	// 描画の為の情報（メッシュに関わる情報）
	IndexBuffer	 indexBuffer; // インデックスバッファ
	VertexBuffer<VERTEX_3D>	vertexBuffer; // 頂点バッファ

	// 描画の為の情報（見た目に関わる部分）
	Shader shader; // シェーダー

	Vector3 size = Vector3(1.0f, 1.0f, 1.0f);	//コライダーの大きさ
	Vector3 center = Vector3(0.0f,0.0f,0.0f);	//コライダーの中心位置

public:
	BoxCollider(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;
	void Draw(Renderer* renderer)override;

	void SetSize(float x, float y, float z);

	//bool Intersects(Collider* other) override;
	//ColliderShape GetShape() const override { return ColliderShape::Box; }
	void SetCenter(float x, float y,float z);

	Vector3 GetSize()const { return size; }
	Vector3 GetCenter()const { return center; }

	void UpdateVertexData();

	void HitCheckAABB(BoxCollider* targetBC);

	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存
	void DebugComponent()override;

};

