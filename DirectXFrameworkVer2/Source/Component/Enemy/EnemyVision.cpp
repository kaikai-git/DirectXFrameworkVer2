#define NOMINMAX
#include "EnemyVision.h"

#include "Debugger.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>

EnemyVision::EnemyVision(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
    componentName = "EnemyVision";
}

void EnemyVision::Start()
{
    mTransform = mOwner->GetComponent<Transform>();

    // 明示的に対象が設定されていない場合は、現在のシーンからPlayerを探す。
    if (!mTarget && SceneManager::GetInstance().GetCurrentScene())
    {
        mTarget = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");
    }

    mDebugShader.Create(
        "Shader/VertexShader.hlsl",
        "Shader/DebugLinePixelShader.hlsl",
        InputElementType::MODEL);

    CreateDebugMesh();
}

void EnemyVision::Update(float deltaTime)
{
    mCanSeeTarget = CanSee(mTarget);
}

/**
 * @brief 敵からプレイヤーが見えているかを判定
 *
 * 現状は遮蔽物高さを考慮しない
 * @param target
 * @return 
 */
bool EnemyVision::CanSee(GameObject* target) const
{
    if (!mTransform || !target || target == mOwner)
    {
        return false;
    }

    Transform* targetTransform = target->GetComponent<Transform>();
    if (!targetTransform)
    {
        return false;
    }

     DirectX::SimpleMath::Vector3 eyePosition =
        mTransform->GetWorldPosition() + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
     eyePosition.y = 0.0f;

     DirectX::SimpleMath::Vector3 targetPosition =
        targetTransform->GetWorldPosition() +
        DirectX::SimpleMath::Vector3(0.0f, mTargetHeight, 0.0f);
    targetPosition.y = 0.0f;

    DirectX::SimpleMath::Vector3 toTarget = targetPosition - eyePosition;
    const float distanceSquared = toTarget.LengthSquared();

    //距離が近すぎる場合と視線範囲外の場合は除外 近すぎる場合は以降の方向ベクトルを正規化すると問題が起きる可能性があるため
    if (distanceSquared <= 0.000001f || distanceSquared > mViewDistance * mViewDistance)
    {
        return false;
    }

    toTarget.Normalize();

    DirectX::SimpleMath::Vector3 enemyForward = mTransform->GetForward();

    // 視野角の境界となる内積値を計算
    const float halfAngleRadians =DirectX::XMConvertToRadians(mViewAngle * 0.5f);
    const float viewAngleDotThreshold = std::cos(halfAngleRadians);

    // 実際の内積と境界値を比較
    const float actualDot = enemyForward.Dot(toTarget);   //対象が視野角内にいるか判定する
                                                         //enemyForward.Dot(toTarget)は、敵の前方と対象方向がどれくらい同じ方向を向いているかを表す
                                                        /* 内積 1.0  ：真正面
                                                           内積 0.707：正面から45度
                                                           内積 0.0  ：真横
                                                           内積 - 1.0 ：真後ろ*/
    std::cout << "actualDot : " << actualDot << " viewAngleDotThreshold : " << viewAngleDotThreshold << std::endl;
    return actualDot >= viewAngleDotThreshold;
}

bool EnemyVision::CreateDebugMesh()
{
    //mHasDebugMesh = false;
    //mDebugVertices.clear();
    //mDebugIndices.clear();

    //const int segmentCount = std::max(3, mDebugSegmentCount);
    //const float halfAngle = DirectX::XMConvertToRadians(mViewAngle * 0.5f);

    //// 頂点0をコーンの先端（敵の目の位置）にする。
    //VERTEX_3D apex{};
    //apex.position = DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
    //apex.color = DirectX::SimpleMath::Color(1.0f, 1.0f, 0.0f, 1.0f);
    //mDebugVertices.push_back(apex);

    //// CanSee()は対象までの直線距離をmViewDistanceと比較する。
    //// その判定境界と一致させるため、円の中心までの距離と半径を
    //// cos・sinを使って求める。
    //const float coneLength = std::cos(halfAngle) * mViewDistance;
    //const float coneRadius = std::sin(halfAngle) * mViewDistance;
    //constexpr float twoPi = DirectX::XM_2PI;

    //// 敵のローカル-Z方向を軸として、終端の円を作る。
    //for (int i = 0; i < segmentCount; ++i)
    //{
    //    const float rate = static_cast<float>(i) / static_cast<float>(segmentCount);
    //    const float ringAngle = twoPi * rate;

    //    VERTEX_3D vertex{};
    //    vertex.position = DirectX::SimpleMath::Vector3(
    //        std::cos(ringAngle) * coneRadius,
    //        mEyeHeight + std::sin(ringAngle) * coneRadius,
    //        -coneLength);
    //    vertex.color = DirectX::SimpleMath::Color(1.0f, 1.0f, 0.0f, 1.0f);
    //    mDebugVertices.push_back(vertex);
    //}

    //for (int i = 0; i < segmentCount; ++i)
    //{
    //    const unsigned int current = static_cast<unsigned int>(i + 1);
    //    const unsigned int next = static_cast<unsigned int>(((i + 1) % segmentCount) + 1);

    //    // 終端の円周を構成する線。
    //    mDebugIndices.push_back(current);
    //    mDebugIndices.push_back(next);

    //    // 先端と円周を結び、立体的なコーンとして表示する。
    //    mDebugIndices.push_back(0);
    //    mDebugIndices.push_back(current);
    //}

    //mDebugVertexBuffer.Create(mDebugVertices);
    //mDebugIndexBuffer.Create(mDebugIndices);
    //mHasDebugMesh = true;
    return true;
}

void EnemyVision::Draw(Renderer* renderer)
{
  /*  if (!mDrawVision || !mHasDebugMesh || !mTransform ||
        !Debugger::GetInstance().isDebug)
    {
        return;
    }

    DirectX::SimpleMath::Matrix world = mTransform->GetWorldMatrix();
    renderer->SetWorldMatrix(&world);

    ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
    deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

    mDebugShader.SetGPU();
    mDebugVertexBuffer.SetGPU();
    mDebugIndexBuffer.SetGPU();
    deviceContext->DrawIndexed(static_cast<UINT>(mDebugIndices.size()), 0, 0);*/
}

void EnemyVision::DebugComponent()
{
    bool rebuild = false;
    rebuild |= ImGui::DragFloat("View Distance", &mViewDistance, 0.1f, 0.1f, 100.0f);
    rebuild |= ImGui::DragFloat("View Angle", &mViewAngle, 1.0f, 1.0f, 179.0f);
    rebuild |= ImGui::DragFloat("Eye Height", &mEyeHeight, 0.05f, 0.0f, 20.0f);
    ImGui::DragFloat("Target Height", &mTargetHeight, 0.05f, 0.0f, 20.0f);
    ImGui::Checkbox("Draw Vision", &mDrawVision);

    if (rebuild)
    {
        CreateDebugMesh();
    }

    ImGui::Text("Can See Target: %s", mCanSeeTarget ? "true" : "false");
}

void EnemyVision::LoadComponent(const nlohmann::json& compJson)
{
    mViewDistance = compJson.value("ViewDistance", mViewDistance);
    mViewAngle = compJson.value("ViewAngle", mViewAngle);
    mEyeHeight = compJson.value("EyeHeight", mEyeHeight);
    mTargetHeight = compJson.value("TargetHeight", mTargetHeight);
    mDrawVision = compJson.value("DrawVision", mDrawVision);
}

nlohmann::json EnemyVision::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["ViewDistance"] = mViewDistance;
    compJson["ViewAngle"] = mViewAngle;
    compJson["EyeHeight"] = mEyeHeight;
    compJson["TargetHeight"] = mTargetHeight;
    compJson["DrawVision"] = mDrawVision;
    return compJson;
}
