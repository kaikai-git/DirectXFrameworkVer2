#include "LightComponent.h"
#include "Physics/MathUtility.h"
#include "Transform.h"
#include "Light/LightManager.h"
#include "DebugDraw.h"
#include "SceneBuilder.h"
#include <algorithm>
#include <cmath>

namespace
{
	constexpr float MaxLightRange = 200.0f;
}

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
LightComponent::LightComponent(GameObject* owner, int updateOrder)
    : Component(owner, updateOrder)
{
	// 初期色をEditとPlayで共通にし、保存された色をPlay開始時に上書きしない。
	mLightData.color = Vector3(1.0f, 0.85f, 0.65f);

	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterEnumProperty("LightType", "ライト種類", mLightData.type);
	RegisterFloatProperty("Range", "照射距離", mLightData.range, 0.1f, 0.0f, MaxLightRange);
	RegisterFloatProperty("Intensity", "強さ", mLightData.intensity, 0.1f, 0.0f, 100.0f);
	RegisterColor3Property("Color", "色", mLightData.color, 0.0f, 1.0f, PropertyFlags::Default, true);
	RegisterBoolProperty("CastShadow", "影を落とす", mCastShadow);
	RegisterBoolProperty("DrawRange", "範囲描画", mDrawRange);
	RegisterFloatProperty("InnerAngleDegrees", "内側の角度 (度)", mInnerAngleDegrees, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("OuterAngleDegrees", "外側の角度 (度)", mOuterAngleDegrees, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);

	// ロード画面の裏で生成中のシーンは、まだ描画されないうえ、LightManagerはロックを持たない。
	// ワーカーから登録すると描画中のメインスレッドとぶつかるため、その場合は有効化時のStartまで登録を遅らせる。
	if (!SceneBuilder::IsBuildingOnThisThread())
	{
		LightManager::GetInstance().RegisterLightComponent(this);
	}
}

LightComponent::~LightComponent()
{
    LightManager::GetInstance().UnregisterLightComponent(this);
}

/**
 * @brief 演出から変更する強度もInspectorと同じ範囲に収める
 * @param intensity 新しい強度。非有限値は0として扱う
 */
void LightComponent::SetIntensity(float intensity)
{
	mLightData.intensity = std::isfinite(intensity) ? std::clamp(intensity, 0.0f, 100.0f) : 0.0f;
}

void LightComponent::StartRuntime()
{
	// ワーカーで生成されたライトは、シーンが有効化されるここで初めて登録される。登録済みなら何もしない。
	LightManager::GetInstance().RegisterLightComponent(this);
    //mLightData.color = Vector3(0.0f, 1.0f, 0.0f);
	UpdateSpotConeCos();
}

void LightComponent::UpdateRuntime()
{
	UpdateLightTransform();
}

/**
 * @brief Edit中に読み込んだスポットライト角度を描画用の値へ変換する
 */
void LightComponent::StartEditor()
{
	// StartRuntimeと同じく、ワーカーで生成されたライトの登録を補う。登録済みなら何もしない。
	LightManager::GetInstance().RegisterLightComponent(this);
   // mLightData.color = Vector3(1.0f, 0.0f, 0.0f);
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

    mLightData.position = mTransform->GetWorldPosition();

    mLightData.direction = mTransform->GetForward();

    // ゼロ方向を正規化せず、スポットライトの方向として単位ベクトルをGPUへ渡す。
    if (mLightData.direction.LengthSquared() > MathUtility::ZeroEpsilon)
    {
        mLightData.direction.Normalize();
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
    if (mLightData.type == LightType::SpotLight)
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
		}
    }
}

void LightComponent::DrawDebug(Renderer* renderer)
{

    if (!mDrawRange)
    {
        return;
    }
    
    switch(mLightData.type)
    {
        //ポイントライトの描画
        case LightType::PointLight:
            DebugDraw::AddSphere(
                mLightData.position,
                mLightData.range,
                mLightData.color,
                mDebugSegmentCount);
            break;

		//スポットライトの外側角度を影響範囲として描画
		case LightType::SpotLight:
			DebugDraw::AddCone(
				mLightData.position,
				mLightData.direction,
				mLightData.range,
				mOuterAngleDegrees,
				mLightData.color,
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

	mLightData.innerConeCos = std::cos(DirectX::XMConvertToRadians(mInnerAngleDegrees * 0.5f));
	mLightData.outerConeCos = std::cos(DirectX::XMConvertToRadians(mOuterAngleDegrees * 0.5f));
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
