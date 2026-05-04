#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"

BoxCollider::BoxCollider(GameObject* owner, const int& updateOrder)
	: Collider(owner, updateOrder)
{
	componentName = "BoxCollider";

}

void BoxCollider::Start()
{
    Transform* transform = mOwner->GetComponent<Transform>();

    Vector3 pos = transform->GetLocalPosition();


    Vector3 half = GetSize() / 2;   //当たり判定各軸の半径

    Vector3 frontTopLeft = Vector3(-half.x, half.y, -half.z);
    Vector3 frontTopRight = Vector3(half.x, half.y, -half.z);
    Vector3 frontBottomLeft = Vector3(-half.x, -half.y, -half.z);
    Vector3 frontBottomRight = Vector3(half.x, -half.y, -half.z);

    Vector3 backTopLeft = Vector3(-half.x, half.y, half.z);
    Vector3 backTopRight = Vector3(half.x, half.y, half.z);
    Vector3 backBottomLeft = Vector3(-half.x, -half.y, half.z);
    Vector3 backBottomRight = Vector3(half.x, -half.y, half.z);



    m_Vertices.resize(8);

    // 上面(+y)
    m_Vertices[0].position = frontTopLeft;
    m_Vertices[1].position = frontTopRight;
    m_Vertices[2].position = frontBottomLeft;
    m_Vertices[3].position = frontBottomRight;

    // 下面(-y)
    m_Vertices[4].position = backTopLeft;
    m_Vertices[5].position = backTopRight;
    m_Vertices[6].position = backBottomLeft;
    m_Vertices[7].position = backBottomRight;

    //緑色
    m_Vertices[0].color = Color(0, 1, 0, 1);
    m_Vertices[1].color = Color(0, 1, 0, 1);
    m_Vertices[2].color = Color(0, 1, 0, 1);
    m_Vertices[3].color = Color(0, 1, 0, 1);
    m_Vertices[4].color = Color(0, 1, 0, 1);
    m_Vertices[5].color = Color(0, 1, 0, 1);
    m_Vertices[6].color = Color(0, 1, 0, 1);
    m_Vertices[7].color = Color(0, 1, 0, 1);

    // 頂点バッファ生成
    m_VertexBuffer.Create(m_Vertices);

    // インデックデータ
    m_Indices.resize(24);

    m_Indices =
    {
        // --- 前面 ---
        0, 1,
        1, 3,
        3, 2,
        2, 0,

        // --- 背面 ---
        4, 5,
        5, 7,
        7, 6,
        6, 4,

        // --- 前後をつなぐ ---
        0, 4,
        1, 5,
        2, 6,
        3, 7
    };

    // インデックスバッファ生成
    m_IndexBuffer.Create(m_Indices);

    // シェーダオブジェクト生成
    m_Shader.Create("VertexShader.hlsl", "PixelShader.hlsl", InputElementType::MODEL);

}

void BoxCollider::Update(float deltaTime)
{
}

void BoxCollider::Draw(Renderer* renderer)
{
   /* if (!isDrawDebug) return;
    if (!isEnabled)return;
    if (!Debugger::GetInstance().isDebug)return;*/

    // Transform コンポーネントを取得
    Transform* transform = mOwner->GetComponent<Transform>();

    // SRT情報作成
    Matrix world = transform->GetWolrdMatrix();


    //Renderer::SetWireframe(true);
    renderer->SetWorldMatrix(&world); // GPUにセット

    // 描画の処理
    ID3D11DeviceContext* devicecontext = Renderer::GetDeviceContext();

    // トポロジーをセット（プリミティブタイプ）
    devicecontext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

    m_Shader.SetGPU();
    m_VertexBuffer.SetGPU();
    m_IndexBuffer.SetGPU();

    devicecontext->DrawIndexed(
        (UINT)m_Indices.size(),	// 描画するインデックス数
        0,					// 最初のインデックスバッファの位置
        0);
    //Renderer::SetWireframe(false);
}

//bool BoxCollider::Intersects(Collider* other)
//{
//	return false;
//}
