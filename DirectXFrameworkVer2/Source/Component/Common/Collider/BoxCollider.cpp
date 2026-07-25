#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"
#include "Debugger.h"

BoxCollider::BoxCollider(GameObject* owner, const int& updateOrder)
	: Collider(owner, updateOrder)
{
	componentName = "BoxCollider";

}

void BoxCollider::Start()
{
    //デバッグ用メッシュの作成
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



    vertices.resize(8);

    // 上面(+y)
    vertices[0].position = frontTopLeft;
    vertices[1].position = frontTopRight;
    vertices[2].position = frontBottomLeft;
    vertices[3].position = frontBottomRight;

    // 下面(-y)
    vertices[4].position = backTopLeft;
    vertices[5].position = backTopRight;
    vertices[6].position = backBottomLeft;
    vertices[7].position = backBottomRight;

    //緑色
    vertices[0].color = Color(0, 1, 0, 1);
    vertices[1].color = Color(0, 1, 0, 1);
    vertices[2].color = Color(0, 1, 0, 1);
    vertices[3].color = Color(0, 1, 0, 1);
    vertices[4].color = Color(0, 1, 0, 1);
    vertices[5].color = Color(0, 1, 0, 1);
    vertices[6].color = Color(0, 1, 0, 1);
    vertices[7].color = Color(0, 1, 0, 1);

    // 頂点バッファ生成
    vertexBuffer.Create(vertices);

    // インデックデータ
    indices.resize(24);

    indices =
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
    indexBuffer.Create(indices);

    // シェーダオブジェクト生成
    shader.Create("Shader/VertexShader.hlsl", "Shader/PixelShader.hlsl", InputElementType::MODEL);

}

void BoxCollider::Update(float deltaTime)
{
}

void BoxCollider::Draw(Renderer* renderer)
{
    if (!isDrawDebug) return;
    if (!isEnabled)return;
    if (!Debugger::GetInstance().isDebug)return;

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

    shader.SetGPU();
    vertexBuffer.SetGPU();
    indexBuffer.SetGPU();

    devicecontext->DrawIndexed(
        (UINT)indices.size(),	// 描画するインデックス数
        0,					// 最初のインデックスバッファの位置
        0);
    //Renderer::SetWireframe(false);
}

void BoxCollider::SetSize(float x, float y, float z)
{
    size.x = x;
    size.y = y;
    size.z = z;
    UpdateVertexData();
}

void BoxCollider::SetCenter(float x, float y, float z)
{
    center.x = x;
    center.y = y;
    center.z = z;
    UpdateVertexData();
}

/// <summary>
/// デバッグ用メッシュの頂点の更新（センターやサイズを変えたとき用）
/// </summary>
void BoxCollider::UpdateVertexData()
{
    Transform* transform = mOwner->GetComponent<Transform>();
    Vector3 half = GetSize() / 2;//当たり判定各軸の半径
    Vector3 center = GetCenter();

    vertices.resize(8);

    // ローカル空間で生成する（pos を使わない）
    vertices[0].position = Vector3(center.x - half.x, center.y + half.y, center.z - half.z);  //左上奥
    vertices[1].position = Vector3(center.x + half.x, center.y + half.y, center.z - half.z);  //右上奥
    vertices[2].position = Vector3(center.x - half.x, center.y - half.y, center.z - half.z);  //左下奥
    vertices[3].position = Vector3(center.x + half.x, center.y - half.y, center.z - half.z);  //右下奥
    vertices[4].position = Vector3(center.x - half.x, center.y + half.y, center.z + half.z);  //左上手前
    vertices[5].position = Vector3(center.x + half.x, center.y + half.y, center.z + half.z);  //右上手前
    vertices[6].position = Vector3(center.x - half.x, center.y - half.y, center.z + half.z);  //左下手前
    vertices[7].position = Vector3(center.x + half.x, center.y - half.y, center.z + half.z);  //右下手前

    vertexBuffer.Create(vertices);
}

/// <summary>
/// AABBの当たり判定
/// </summary>
/// <param name="targetBC">相手のBoxCollider</param>
void BoxCollider::HitCheckAABB(BoxCollider* targetBC)
{
    //判定チェックに使う自分側の値取得
    float minThisX = GetCenter().x - GetSize().x;
    float minThisY = GetCenter().y - GetSize().y;
    float minThisZ = GetCenter().z - GetSize().z;
    float maxThisX = GetCenter().x + GetSize().x;
    float maxThisY = GetCenter().y + GetSize().y;
    float maxThisZ = GetCenter().z + GetSize().z;

    //判定チェックに使う相手側の値取得
    float minTargetX = targetBC->GetCenter().x - targetBC->GetSize().x;
    float minTargetY = targetBC->GetCenter().y - targetBC->GetSize().y;
    float minTargetZ = targetBC->GetCenter().z - targetBC->GetSize().z;
    float maxTargetX = targetBC->GetCenter().x + targetBC->GetSize().x;
    float maxTargetY = targetBC->GetCenter().y + targetBC->GetSize().y;
    float maxTargetZ = targetBC->GetCenter().z + targetBC->GetSize().z;

    bool hitXAxis = ((minThisX <= maxTargetX) && (maxThisX >= minTargetX));
    bool hitYAxis = ((minThisY <= maxTargetY) && (maxThisY >= minTargetY));
    bool hitZAxis = ((minThisZ <= maxTargetZ) && (maxThisZ >= minTargetZ));

    if (hitXAxis && hitYAxis && hitZAxis)
    {
        std::cout << "Hit" << std::endl;
    }

}

/**
 * @brief JSONからBoxColliderの設定を読み込む
 *
 * JSON内の「Size」「Center」「DrawCollider」を読み込み、
 * コライダーの大きさ、中心位置、デバッグ描画の有効状態に反映する。
 *
 * @param[in] compJson BoxColliderの設定情報が格納されたJSON
 */
void BoxCollider::LoadComponent(const nlohmann::json& compJson)
{
    //コライダーサイズ
    if (compJson.contains("Size"))
    {
        auto& sizeJson = compJson["Size"];
        size.x = sizeJson.value("x", 1.0f);
        size.y = sizeJson.value("y", 1.0f);
        size.z = sizeJson.value("z", 1.0f);
    }
    //コライダーセンター
    if (compJson.contains("Center"))
    {
        auto& centerJson = compJson["Center"];
        center.x = centerJson.value("x", 0.0f);
        center.y = centerJson.value("y", 0.0f);
        center.z = centerJson.value("z", 0.0f);
    }

    //コライダーの描画
    if (compJson.contains("DrawCollider"))
    {
        this->SetDrawCollider(compJson["DrawCollider"].get<bool>());
    }
}



nlohmann::json BoxCollider::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため

    // コライダーのサイズ
    compJson["Size"] = { {"x", size.x}, {"y", size.y}, {"z", size.z} };

    // コライダーのセンターオフセット
    compJson["Center"] = { {"x", center.x}, {"y", center.y}, {"z", center.z} };

    // コライダーを描画するか
    compJson["DrawCollider"] = this->GetDrawCollider();


    return compJson;
}

void BoxCollider::DebugComponent()
{

    //コライダーサイズの変更
    {
        float size[3] = { this->GetSize().x, this->GetSize().y, this->GetSize().z };

        if (ImGui::DragFloat3("Size##", size, 0.1f))
        {
            this->SetSize(size[0], size[1], size[2]);

        }
    }
   

    //センター位置の変更
    {
        float center[3] = { this->GetCenter().x, this->GetCenter().y, this->GetCenter().z };

        if (ImGui::DragFloat3("Center##", center, 0.1f))
        {
            this->SetCenter(center[0], center[1], center[2]);

        }
    }

    std::string checkboxLabel = "Draw Collider##";
    bool isDrawDebug = this->GetDrawCollider();
    if (ImGui::Checkbox(checkboxLabel.c_str(), &isDrawDebug))
    {
        this->SetDrawCollider(isDrawDebug);
    }

    
}

