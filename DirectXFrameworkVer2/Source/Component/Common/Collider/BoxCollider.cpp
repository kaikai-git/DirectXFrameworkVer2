#include "BoxCollider.h"
#include "Transform.h"
#include "GameObject.h"
#include "Debugger.h"
#include "DebugDraw.h"

BoxCollider::BoxCollider(GameObject* owner, const int& updateOrder)
	: Collider(owner, updateOrder)
{
	componentName = "BoxCollider";

}

void BoxCollider::Start()
{
}

void BoxCollider::Update(float deltaTime)
{
}

void BoxCollider::DrawDebug(Renderer* renderer)
{
    if (!renderer || !isDrawDebug || !isEnabled || !Debugger::GetInstance().isDebug)
    {
        return;
    }

    Transform* transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
    if (!transform)
    {
        return;
    }

    DebugDraw::AddBox(
        center,
        size,
        transform->GetWolrdMatrix(),
        Vector3(0.0f, 1.0f, 0.0f));
}

void BoxCollider::SetSize(float x, float y, float z)
{
    size.x = x;
    size.y = y;
    size.z = z;
}

void BoxCollider::SetCenter(float x, float y, float z)
{
    center.x = x;
    center.y = y;
    center.z = z;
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

