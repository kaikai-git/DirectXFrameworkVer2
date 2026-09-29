#include "LightComponent.h"
#include "Transform.h"
#include "Light/LightManager.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
LightComponent::LightComponent(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
	// 初期色をEditとPlayで共通にし、保存された色をPlay開始時に上書きしない。
	lightData.color = Vector3(1.0f, 0.85f, 0.65f);

	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	const char* lightTypes[] = { "Point", "Spot" };
	RegisterEnumProperty("LightType", "Light Type", lightData.type, lightTypes, 2);
	RegisterFloatProperty("Range", "Range", lightData.range, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("Intensity", "Intensity", lightData.intensity, 0.1f, 0.0f, 100.0f);
	RegisterColor3Property("Color", "Color", lightData.color, 0.0f, 1.0f, PropertyFlags::Default, true);
	RegisterBoolProperty("DrawRange", "Draw Range", mDrawRange);
	RegisterFloatProperty("InnerAngleDegrees", "InnerAngleDegrees", mInnerAngleDegrees, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("OuterAngleDegrees", "OuterAngleDegrees", mOuterAngleDegrees, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);

    LightManager::GetInstance().RegisterLightComponent(this);
}

LightComponent::~LightComponent()
{
    LightManager::GetInstance().UnRegisterLightComponent(this);
}

void LightComponent::StartRuntime()
{
    //lightData.color = Vector3(0.0f, 1.0f, 0.0f);
	UpdateSpotConeCos();
}

void LightComponent::UpdateRuntime(float deltaTime)
{
	UpdateLightTransform();
}

/**
 * @brief Edit中に読み込んだスポットライト角度を描画用の値へ変換する
 */
void LightComponent::StartEditor()
{
   // lightData.color = Vector3(1.0f, 0.0f, 0.0f);
	UpdateSpotConeCos();
}

/**
 * @brief Transformの編集結果からライトの位置と向きを更新する
 */
void LightComponent::UpdateLightTransform()
{
	if (!mTransform)
    {
        return;
    }

    lightData.position = mTransform->GetWorldPosition();

    lightData.direction = mTransform->GetForward();

    // ゼロ方向を正規化せず、スポットライトの方向として単位ベクトルをGPUへ渡す。
    if (lightData.direction.LengthSquared() > 0.000001f)
    {
        lightData.direction.Normalize();
    }
}

/**
 * @brief Edit中もライトの位置と向きをTransformの編集結果へ追従させる
 * @param deltaTime 前フレームからの経過時間
 */
void LightComponent::UpdateEditor(float deltaTime)
{
	UpdateLightTransform();
}

void LightComponent::DebugComponent()
{
	Component::DebugComponent();
    // スポットライト方向（ローカル or ワールド）
    if (lightData.type == LightType::SPOT_LIGHT)
    {
        const bool innerChanged = ImGui::DragFloat(
            "Inner Angle",
            &mInnerAngleDegrees,
            1.0f,
            0.0f,
            mOuterAngleDegrees
        );

        const bool outerChanged = ImGui::DragFloat(
            "Outer Angle",
            &mOuterAngleDegrees,
            1.0f,
            mInnerAngleDegrees,
            179.0f
        );

		if (innerChanged || outerChanged)
		{
            UpdateSpotConeCos();
            if (innerChanged) GetProperties().NotifyUserEdited("InnerAngleDegrees");
            if (outerChanged) GetProperties().NotifyUserEdited("OuterAngleDegrees");
        }
    }
}

void LightComponent::DrawDebug(Renderer* renderer)
{

    if (!mDrawRange)
    {
        return;
    }
    
    switch(lightData.type)
    {
        //ポイントライトの描画
        case LightType::POINT_LIGHT:
            DebugDraw::AddSphere(
                lightData.position,
                lightData.range,
                lightData.color,
                mDebugSegmentCount);
            break;

		//スポットライトの外側角度を影響範囲として描画
		case LightType::SPOT_LIGHT:
			DebugDraw::AddCone(
				lightData.position,
				lightData.direction,
				lightData.range,
				mOuterAngleDegrees,
				lightData.color,
				0.2f,
				mDebugSegmentCount);
			break;

		default:
			break;
    }
       
    
}

void LightComponent::UpdateSpotConeCos()
{
	mOuterAngleDegrees = std::clamp(mOuterAngleDegrees, 0.1f, 179.0f);
	mInnerAngleDegrees = std::clamp(mInnerAngleDegrees, 0.0f, mOuterAngleDegrees);

	lightData.innerConeCos = std::cos(DirectX::XMConvertToRadians(mInnerAngleDegrees * 0.5f));
	lightData.outerConeCos = std::cos(DirectX::XMConvertToRadians(mOuterAngleDegrees * 0.5f));
}

/**
 * @brief 角度の読込後に相互制約とGPU用cos値を更新する
 * @param compJson 読込元のComponent設定
 */
void LightComponent::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 角度同士の制約と、GPUへ渡すcos値の更新はライト側でまとめて解決する。
	UpdateSpotConeCos();
}

/** @brief スポットライトの最終角度集合を検証し適用順によるClampを不要にする */
bool LightComponent::ValidateProperties(const nlohmann::json& values, std::string& error) const
{
    const float inner = values.value("InnerAngleDegrees", mInnerAngleDegrees);
    const float outer = values.value("OuterAngleDegrees", mOuterAngleDegrees);
    if (outer < 0.1f || outer > 179.0f || inner < 0.0f || inner > outer)
    {
        error = "ライト角度は0 <= Inner <= Outerかつ0.1 <= Outer <= 179が必要です";
        return false;
    }
    return true;
}

/** @brief Batch確定後の検証済み角度から描画用cos値を更新する */
void LightComponent::OnPropertiesApplied(const std::vector<std::string>& changedKeys, PropertyUpdateSource source)
{
    // 相互制約は事前検証済みなので、確定後は入力値をClampせず派生値だけを更新する。
    lightData.innerConeCos = std::cos(DirectX::XMConvertToRadians(mInnerAngleDegrees * 0.5f));
    lightData.outerConeCos = std::cos(DirectX::XMConvertToRadians(mOuterAngleDegrees * 0.5f));
}
