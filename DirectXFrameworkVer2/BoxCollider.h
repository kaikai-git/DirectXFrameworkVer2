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
	std::vector<VERTEX_3D> m_Vertices;

	//インデックスデータ
	std::vector<unsigned int> m_Indices;

	// 描画の為の情報（メッシュに関わる情報）
	IndexBuffer	 m_IndexBuffer; // インデックスバッファ
	VertexBuffer<VERTEX_3D>	m_VertexBuffer; // 頂点バッファ

	// 描画の為の情報（見た目に関わる部分）
	Shader m_Shader; // シェーダー

	Vector3 m_size = Vector3(1.0f, 1.0f, 1.0f);	//コライダーの大きさ (x軸方向、y軸方向）

public:
	BoxCollider(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;
	void Draw(Renderer* renderer)override;

	//bool Intersects(Collider* other) override;
	//ColliderShape GetShape() const override { return ColliderShape::Box; }
	Vector3 GetSize()const { return m_size; }

};

