#define NOMINMAX
#include "EnemyVision.h"
#include "Debugger.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include "Physics.h"
#include "PlayerColliderMarker.h"
#include "Collider.h"
#include "Light/LightManager.h"
#include "Player/PlayerLightExposure.h"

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

	GameObject* markerObject =
		SceneManager::GetInstance().GetCurrentScene()->FindGameObject("PlayerMarkerCollider");
	if (markerObject)
	{
		mPlayerColliderMarker = markerObject->GetComponent<PlayerColliderMarker>();
		mPlayerLightExposure = markerObject->GetComponent<PlayerLightExposure>();
	}


    mDebugShader.Create(
        "Shader/VertexShader.hlsl",
        "Shader/DebugLinePixelShader.hlsl",
        InputElementType::MODEL);

    CreateDebugMesh();
}

void EnemyVision::Update(float deltaTime)
{
	//照度計算はプレイヤー側で1度だけ行い、敵は計算済みの結果を参照する。
	mTargetIllumination = mPlayerLightExposure
		? mPlayerLightExposure->GetIllumination()
		: 0.0f;

    bool check1 = CanSee(mTarget);
    bool check2 = CanHitRayPlayert();

    mCanSeeTarget = check1 && check2;

    std::cout << mCanSeeTarget << std::endl;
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

    //近すぎる場合は、以降の方向ベクトルを正規化できないため除外する。
    if (distanceSquared <= 0.000001f)
    {
        return false;
    }

    DirectX::SimpleMath::Vector3 enemyForward = mTransform->GetForward();
    enemyForward.y = 0.0f;

    if (enemyForward.LengthSquared() <= 0.000001f)
    {
        return false;
    }

    enemyForward.Normalize();

    //ViewDistanceは、敵の正面軸に沿って届く最大距離として扱う。
    //これにより、ViewAngleを変更しても正面方向の到達距離は変化しない。
    const float forwardDistance = enemyForward.Dot(toTarget);
    if (forwardDistance <= 0.0f || forwardDistance > mViewDistance)
    {
        return false;
    }

    toTarget.Normalize();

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
    return actualDot >= viewAngleDotThreshold;
}

/**
 * @brief 敵の視点からプレイヤーの複数箇所　頭　右手　左手のマーカーに向かってレイを飛ばす
 *ヒットすれば見えている判定を取る
 * 一旦プレイヤーの中心二だけ飛ばす
 * 一旦ヒットしただけで見つかる判定にするが後から変える
 * @return 
 */
bool EnemyVision::CanHitRayPlayert()const
{
    if (!mPlayerColliderMarker)
    {
        std::cout << "null mPlayerColliderMarker" << std::endl;
        return false;
    }

    mPlayerColliderMarker->CollectCollider();
    std::vector<Collider*>childCols = mPlayerColliderMarker->GetMarkerColls();

    for (const auto& col : childCols)
    {
        Physics::Ray eyeRay;

        DirectX::SimpleMath::Vector3 eyePosition = mTransform->GetWorldPosition() + DirectX::SimpleMath::Vector3(0.0f, mEyeHeight, 0.0f);
        DirectX::SimpleMath::Vector3 reyDir = col->GetOwner()->GetComponent<Transform>()->GetWorldPosition() - eyePosition;

        eyeRay.origin = eyePosition;
        eyeRay.direction = reyDir;    //プレイヤーの指定のマーカー方向に飛ばす
        eyeRay.distance = mViewDistance;

        Physics::RaycastHit eyeRaycastHit = Physics::Raycast(eyeRay, mOwner);
        Physics::DrawRay(eyeRay, Vector3(1.0f, 0.0f, 0.0f));


        if (eyeRaycastHit.isHit)
        {
            std::cout << eyeRaycastHit.hitObject->GetName() << std::endl;

            if (eyeRaycastHit.hitObject->GetTag() == Tag::PLAYER_MARKER)
            {
                return true;

            }
        }
    }

    return false;

}

bool EnemyVision::CreateDebugMesh()
{
    mHasDebugMesh = false;
    mDebugFillVertices.clear();
    mDebugFillIndices.clear();

    mDebugLineVertices.clear();
    mDebugLineIndices.clear();

    const int segmentCount =
        std::max(3, mDebugSegmentCount);

    const float halfAngleRadians =
        DirectX::XMConvertToRadians(
            mViewAngle * 0.5f
        );

    //ViewDistanceを円すいの正面軸方向の長さとして使用する。
    const float coneLength = mViewDistance;
    const float coneRadius =
        std::tan(halfAngleRadians) *
        coneLength;

    const DirectX::SimpleMath::Color fillColor(
        1.0f,
        1.0f,
        0.0f,
        0.2f
    );

    const DirectX::SimpleMath::Color lineColor(
        1.0f,
        1.0f,
        0.0f,
        1.0f
    );

    /*
     * 同じ位置を塗りつぶし用と枠線用の両方に追加する。
     * 色だけを変える。
     */
    auto addVertex =
        [this, &fillColor, &lineColor](
            const DirectX::SimpleMath::Vector3& position)
        {
            VERTEX_3D fillVertex{};
            fillVertex.position = position;
            fillVertex.color = fillColor;

            mDebugFillVertices.push_back(fillVertex);

            VERTEX_3D lineVertex{};
            lineVertex.position = position;
            lineVertex.color = lineColor;

            mDebugLineVertices.push_back(lineVertex);
        };

    /*
     * 頂点0：円すいの先端。
     *
     * 目の高さはDraw()側のワールド行列で適用するため、
     * ローカル座標では原点にする。
     */
    addVertex(
        DirectX::SimpleMath::Vector3::Zero
    );

    const unsigned int ringStartIndex = 1;

    /*
     * 敵のローカル前方を-Zとして、
     * 円すい終端の円周を作る。
     */
    for (int i = 0; i < segmentCount; ++i)
    {
        const float rate =
            static_cast<float>(i) /
            static_cast<float>(segmentCount);

        const float ringAngle =
            DirectX::XM_2PI * rate;

        const DirectX::SimpleMath::Vector3 position(
            std::cos(ringAngle) * coneRadius,
            std::sin(ringAngle) * coneRadius,
            -coneLength
        );

        addVertex(position);
    }

    /*
     * 底面中央の頂点。
     */
    const unsigned int baseCenterIndex =
        static_cast<unsigned int>(
            mDebugFillVertices.size()
            );

    addVertex(
        DirectX::SimpleMath::Vector3(
            0.0f,
            0.0f,
            -coneLength
        )
    );

    /*
     * 側面と底面の三角形を生成。
     */
    for (int i = 0; i < segmentCount; ++i)
    {
        const unsigned int current =
            ringStartIndex +
            static_cast<unsigned int>(i);

        const unsigned int next =
            ringStartIndex +
            static_cast<unsigned int>(
                (i + 1) % segmentCount
                );

        // 円すいの側面
        mDebugFillIndices.push_back(0);
        mDebugFillIndices.push_back(current);
        mDebugFillIndices.push_back(next);

        // 円すいの底面
        mDebugFillIndices.push_back(baseCenterIndex);
        mDebugFillIndices.push_back(next);
        mDebugFillIndices.push_back(current);

        // 円周の枠線
        mDebugLineIndices.push_back(current);
        mDebugLineIndices.push_back(next);
    }

    /*
     * 先端から円周へ伸びる枠線。
     *
     * すべての頂点へ線を引くと多すぎるので、
     * およそ8本だけ表示する。
     */
    constexpr int desiredSpokeCount = 8;

    const int spokeStep =
        std::max(
            1,
            segmentCount / desiredSpokeCount
        );

    for (int i = 0;
        i < segmentCount;
        i += spokeStep)
    {
        const unsigned int ringIndex =
            ringStartIndex +
            static_cast<unsigned int>(i);

        mDebugLineIndices.push_back(0);
        mDebugLineIndices.push_back(ringIndex);
    }

    if (mDebugFillVertices.empty() ||
        mDebugFillIndices.empty() ||
        mDebugLineVertices.empty() ||
        mDebugLineIndices.empty())
    {
        return false;
    }

    mDebugFillVertexBuffer.Create(
        mDebugFillVertices
    );

    mDebugFillIndexBuffer.Create(
        mDebugFillIndices
    );

    mDebugLineVertexBuffer.Create(
        mDebugLineVertices
    );

    mDebugLineIndexBuffer.Create(
        mDebugLineIndices
    );

    mHasDebugMesh = true;
    return true;
}

void EnemyVision::DrawDebug(Renderer* renderer)
{
    if (!renderer ||
        !mDrawVision ||
        !mHasDebugMesh ||
        !mTransform ||
        !Debugger::GetInstance().isDebug)
    {
        return;
    }

    /*
     * 元のワールド行列からワールド回転だけを取得する。
     *
     * 敵のスケールを円すいへ適用すると、
     * 視野範囲が変形してしまうためスケールは使用しない。
     */
    DirectX::SimpleMath::Matrix objectWorld =
        mTransform->GetWorldMatrix();

    DirectX::SimpleMath::Vector3 objectScale;
    DirectX::SimpleMath::Quaternion objectRotation;
    DirectX::SimpleMath::Vector3 objectPosition;

    if (!objectWorld.Decompose(
        objectScale,
        objectRotation,
        objectPosition))
    {
        return;
    }

    /*
     * 円すいの先端を敵の目の位置へ移動する。
     *
     * CanSee()と同じ目の位置にする。
     */
    const DirectX::SimpleMath::Vector3 eyePosition =
        mTransform->GetWorldPosition() +
        DirectX::SimpleMath::Vector3(
            0.0f,
            mEyeHeight,
            0.0f
        );

     DirectX::SimpleMath::Matrix world =
        DirectX::SimpleMath::Matrix::CreateFromQuaternion(
            objectRotation
        ) *
        DirectX::SimpleMath::Matrix::CreateTranslation(
            eyePosition
        );

    renderer->SetWorldMatrix(&world);

    ID3D11DeviceContext* deviceContext =
        Renderer::GetDeviceContext();

    if (!deviceContext)
    {
        return;
    }

    D3D11_PRIMITIVE_TOPOLOGY previousTopology{};

    deviceContext->IAGetPrimitiveTopology(
        &previousTopology
    );

    // 他の描画処理が設定したブレンド状態を、視野描画後に復元するため保存する。
    ID3D11BlendState* previousBlendState = nullptr;
    float previousBlendFactor[4]{};
    UINT previousSampleMask = 0xffffffff;

    deviceContext->OMGetBlendState(
        &previousBlendState,
        previousBlendFactor,
        &previousSampleMask
    );

    // 半透明形状が後続のステージ描画を隠さないよう、元の深度状態を保存する。
    ID3D11DepthStencilState* previousDepthState = nullptr;
    UINT previousStencilReference = 0;

    deviceContext->OMGetDepthStencilState(
        &previousDepthState,
        &previousStencilReference
    );

    mDebugShader.SetGPU();

    /*
     * 先に塗りつぶし部分を描画する。
     */
    Renderer::SetBlendState(BS_ALPHABLEND);
    Renderer::SetDepthEnable(false);

    deviceContext->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    );

    mDebugFillVertexBuffer.SetGPU();
    mDebugFillIndexBuffer.SetGPU();

    deviceContext->DrawIndexed(
        static_cast<UINT>(
            mDebugFillIndices.size()
            ),
        0,
        0
    );

    /*
     * 塗りつぶしの上から枠線を描画する。
     */
    Renderer::SetBlendState(BS_NONE);

    deviceContext->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_LINELIST
    );

    mDebugLineVertexBuffer.SetGPU();
    mDebugLineIndexBuffer.SetGPU();

    deviceContext->DrawIndexed(
        static_cast<UINT>(
            mDebugLineIndices.size()
            ),
        0,
        0
    );

    deviceContext->IASetPrimitiveTopology(
        previousTopology
    );

    deviceContext->OMSetBlendState(
        previousBlendState,
        previousBlendFactor,
        previousSampleMask
    );

    deviceContext->OMSetDepthStencilState(
        previousDepthState,
        previousStencilReference
    );

    SAFE_RELEASE(previousBlendState);
    SAFE_RELEASE(previousDepthState);
}

void EnemyVision::DebugComponent()
{
    bool rebuild = false;
    rebuild |= ImGui::DragFloat("View Distance", &mViewDistance, 0.1f, 0.1f, 100.0f);
    rebuild |= ImGui::DragFloat("View Angle", &mViewAngle, 1.0f, 1.0f, 179.0f);
    rebuild |= ImGui::DragFloat("Eye Height", &mEyeHeight, 0.05f, 0.0f, 20.0f);
    ImGui::DragFloat("Target Height", &mTargetHeight, 0.05f, 0.0f, 20.0f);
    ImGui::Checkbox("Draw Vision", &mDrawVision);
    ImGui::Text("Can See Target: %s", mCanSeeTarget ? "true" : "false");

    //プレイヤーがどれくらいライトで照らされているかをデバッグ表示
	ImGui::Text("Target Illumination: %.3f", mTargetIllumination);
	ImGui::ProgressBar(mTargetIllumination,ImVec2(-1.0f, 0.0f),"Illumination");

    // 距離または角度が変更されたら円すいを作り直す
    if (rebuild)
    {
        CreateDebugMesh();
    }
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
