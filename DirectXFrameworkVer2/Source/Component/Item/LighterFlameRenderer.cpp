#include "LighterFlameRenderer.h"
#include "LighterItem.h"
#include "LightComponent.h"
#include "GameObject.h"
#include "Transform.h"
#include "SpriteQuadRenderer.h"
#include "ResourceManager.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "Physics/MathUtility.h"

using namespace DirectX::SimpleMath;

namespace
{
	// b8のFlameBufferと一致させ、異なる個体の描画設定が混ざらないよう描画ごとに更新する。
	struct FlameConstants
	{
		Vector2 uvScale, uvA, uvB;
		float frameBlend, brightness;
		Vector3 tint;
		float padding;
	};
	static_assert(sizeof(FlameConstants) == 48);
}

LighterFlameRenderer::LighterFlameRenderer(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterCustomProperty(PropertyFlags::Default,
		[this]() { AssetSelectorGUI::Draw("SpriteKey", mSpriteKey, AssetRegistry::GetInstance().GetSpriteMap()); },
		[this](const nlohmann::json& json) { if (json.contains("SpriteKey")) mSpriteKey = json.at("SpriteKey").get<std::string>(); },
		[this](nlohmann::json& json) { json["SpriteKey"] = mSpriteKey; });
	RegisterIntProperty("Columns", "Columns", mColumns, 1, 1, 256);
	RegisterIntProperty("Rows", "Rows", mRows, 1, 1, 256);
	RegisterIntProperty("FrameCount", "Frame Count", mFrameCount, 1, 1, 65536);
	RegisterFloatProperty("FramesPerSecond", "Frames / Second", mFramesPerSecond, 0.1f, 0.0f, 120.0f);
	RegisterFloatProperty("Brightness", "Brightness", mBrightness, 0.01f, 0.0f, 4.0f);
	RegisterColor3Property("Tint", "Tint", mTint);
	RegisterFloatProperty("BaseAnchorV", "Base Anchor V", mBaseAnchorV, 0.001f, 0.0f, 1.0f);
	RegisterFloatProperty("MinViewHeightRatio", "Min View Height Ratio", mMinViewHeightRatio, 0.01f, 0.01f, 1.0f);
	RegisterFloatProperty("IgnitionDuration", "Ignition Duration", mIgnitionDuration, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("FlickerAmount", "Flicker Amount", mFlickerAmount, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("LightFlickerAmount", "Light Flicker Amount", mLightFlickerAmount, 0.01f, 0.0f, 1.0f);
	const auto readOnly = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	RegisterFloatProperty("IgnitionProgress", "Ignition Progress", mDebugIgnition, 0.01f, 0.0f, 1.0f, readOnly);
	RegisterIntProperty("CurrentFrame", "Current Frame", mDebugFrame, 1, 0, 65535, readOnly);
}

LighterItem* LighterFlameRenderer::FindLighter() const
{
	auto* parent = mOwner ? mOwner->GetParent() : nullptr;
	return parent ? parent->GetComponent<LighterItem>() : nullptr;
}

bool LighterFlameRenderer::ShouldDraw() const
{
	const auto* lighter = FindLighter();
	return IsEnabled() && mOwner && mOwner->IsActive() && lighter && lighter->IsLit();
}

float LighterFlameRenderer::GetIgnitionProgress() const
{
	const auto* lighter = FindLighter();
	const bool lit = lighter && lighter->IsLit();
	// Edit・Pauseは配置確認のため点火済みの形を示し、消火は更新を待たず即座に反映する。
	return mPreview ? (lit ? 1.0f : 0.0f) : CalculateIgnition(lit, mIgnitionTime, mIgnitionDuration);
}

LighterFlameRenderer::FrameSample LighterFlameRenderer::GetFrameSample() const
{
	// 停止中は前後コマの混合も止め、必ず最初のコマだけを確認できるようにする。
	const int capacity = std::clamp(mColumns, 1, 256) * std::clamp(mRows, 1, 256);
	const float fps = std::clamp(MathUtility::FiniteOr(mFramesPerSecond, 18.0f), 0.0f, 120.0f);
	// 形の揺れも個体ごとにずれるよう、UUID由来の位相をアニメーション周期内の秒数へ換算する。
	const float phaseTime = fps > 0.0f ? (mPhase / DirectX::XM_2PI) * std::clamp(mFrameCount, 1, capacity) / fps : 0.0f;
	return CalculateFrames(mPreview ? 0.0f : mAnimationTime + phaseTime, fps, mColumns, mRows, mFrameCount);
}

void LighterFlameRenderer::StartRuntime()
{
	mAnimationTime = mFlickerTime = mIgnitionTime = 0.0f;
	mPreview = false;
	mPhase = CalculatePhase(mOwner->GetUUID());
	auto* lighter = FindLighter();
	auto* light = lighter ? lighter->FindFlameLight() : nullptr;
	mHasBaseLight = light != nullptr;
	mBaseLightIntensity = light ? light->GetIntensity() : 0.0f;
	mWasLit = lighter && lighter->IsLit();
}

/** @brief Play中だけ時間と点火状態を進め、基準強度へ揺れを掛ける @param deltaTime シミュレーションの経過秒 */
void LighterFlameRenderer::UpdateRuntime(float deltaTime)
{
	mPreview = false;
	auto* lighter = FindLighter();
	auto* light = lighter ? lighter->FindFlameLight() : nullptr;
	const bool lit = lighter && lighter->IsLit();
	const float dt = (std::max)(MathUtility::FiniteOr(deltaTime, 0.0f), 0.0f);
	if (lit != mWasLit)
	{
		// 新しい点火はゼロから始め、消火の残像や前回の大きさを引き継がない。
		mIgnitionTime = mAnimationTime = 0.0f;
		mWasLit = lit;
	}
	else if (lit)
	{
		mIgnitionTime = (std::min)(mIgnitionTime + dt, (std::max)(MathUtility::FiniteOr(mIgnitionDuration, 0.12f), 0.0f));
	}
	if (lit)
	{
		const int capacity = std::clamp(mColumns, 1, 256) * std::clamp(mRows, 1, 256);
		const float fps = std::clamp(MathUtility::FiniteOr(mFramesPerSecond, 18.0f), 0.0f, 120.0f);
		// アニメーション自身の周期で折り返し、長時間の実行でもコマ境界の精度を保つ。
		const float period = fps > 0.0f ? std::clamp(mFrameCount, 1, capacity) / fps : 1.0f;
		mAnimationTime = std::fmod(mAnimationTime + std::fmod(dt, period), period);
		// 揺れの全周波数を60秒の整数周期にし、折り返し時の不連続を避ける。
		mFlickerTime = std::fmod(mFlickerTime + std::fmod(dt, 60.0f), 60.0f);
	}
	if (light && mHasBaseLight)
	{
		const float amount = std::clamp(MathUtility::FiniteOr(mLightFlickerAmount, 0.15f), 0.0f, 1.0f);
		// 現在の強度へ乗算し続けると減衰・増幅が蓄積するため、開始時の基準値から毎回計算する。
		const float flicker = lit ? CalculateFlicker(mFlickerTime, mPhase) : 0.0f;
		light->SetIntensity(mBaseLightIntensity * (1.0f + amount * flicker));
	}
	mDebugIgnition = GetIgnitionProgress();
	mDebugFrame = GetFrameSample().frameA;
}

void LighterFlameRenderer::UpdateEditor(float)
{
	// Pauseでも時間とライトの強度は保持し、配置確認用の表示だけを最初のコマへ切り替える。
	mPreview = true;
	mDebugIgnition = GetIgnitionProgress();
	mDebugFrame = 0;
}

LighterFlameRenderer::FrameSample LighterFlameRenderer::CalculateFrames(
	float time, float fps, int columns, int rows, int count)
{
	columns = std::clamp(columns, 1, 256);
	rows = std::clamp(rows, 1, 256);
	count = std::clamp(count, 1, columns * rows);
	const double frame = std::fmod(static_cast<double>((std::max)(MathUtility::FiniteOr(time, 0.0f), 0.0f)) *
		std::clamp(MathUtility::FiniteOr(fps, 18.0f), 0.0f, 120.0f), static_cast<double>(count));
	FrameSample sample;
	sample.frameA = static_cast<int>(frame);
	sample.frameB = (sample.frameA + 1) % count;
	sample.blend = static_cast<float>(frame - sample.frameA);
	// 行優先のシートを一コマのUV幅へ縮め、左上位置を加えることで隣のコマへ移す。
	sample.uvScale = Vector2(1.0f / columns, 1.0f / rows);
	sample.uvA = Vector2(static_cast<float>(sample.frameA % columns) / columns, static_cast<float>(sample.frameA / columns) / rows);
	sample.uvB = Vector2(static_cast<float>(sample.frameB % columns) / columns, static_cast<float>(sample.frameB / columns) / rows);
	return sample;
}

Matrix LighterFlameRenderer::CalculateWorld(const Vector3& anchor, const Vector2& size,
	const Matrix& cameraWorld, float baseAnchorV, float minRatio)
{
	Vector3 normal = cameraWorld.Translation() - anchor;
	// カメラと根元が重なった場合は視線の逆向きを使い、ゼロ長の正規化によるNaNを防ぐ。
	constexpr float EpsilonSquared = 0.00000001f;
	if (normal.LengthSquared() < EpsilonSquared)
		normal = -Vector3(cameraWorld._31, cameraWorld._32, cameraWorld._33);
	if (normal.LengthSquared() < EpsilonSquared) normal = Vector3::UnitZ;
	normal.Normalize();
	// 単位視線へのDotで真上の視線方向成分を取り除き、板の面内で最も上向きになる軸を得る。
	Vector3 up = Vector3::UnitY - normal * Vector3::UnitY.Dot(normal);
	const float projectionLength = up.Length();
	if (up.LengthSquared() < EpsilonSquared)
	{
		// 真上・真下では真上の投影が消えるため、カメラの上を同じ面へ投影して向きを安定させる。
		const Vector3 cameraUp(cameraWorld._21, cameraWorld._22, cameraWorld._23);
		up = cameraUp - normal * cameraUp.Dot(normal);
		if (up.LengthSquared() < EpsilonSquared)
		{
			// 不正なカメラ上軸にも備え、真上視線と平行にならないワールドZを代わりに使う。
			up = Vector3::UnitZ - normal * Vector3::UnitZ.Dot(normal);
		}
	}
	up.Normalize();
	// 上×面法線の順で右軸を作ると、右×上がカメラ向きの法線となりUVの左右がそろう。
	Vector3 right = up.Cross(normal);
	right.Normalize();
	up = normal.Cross(right);
	// 投影の長さだけ縦を縮めるが、真上からも小さな炎の塊が残るよう下限を設ける。
	const float ratio = std::clamp(projectionLength, std::clamp(MathUtility::FiniteOr(minRatio, 0.35f), 0.01f, 1.0f), 1.0f);
	const Vector3 vertical = up * (size.y * ratio);
	Matrix world(right * size.x, vertical, normal);
	// 元の板は中心原点なので、画像の根元Vの位置が芯へ一致するよう縮小後の縦軸で中心をずらす。
	world.Translation(anchor + vertical * (std::clamp(MathUtility::FiniteOr(baseAnchorV, 0.9f), 0.0f, 1.0f) - 0.5f));
	return world;
}

float LighterFlameRenderer::CalculateIgnition(bool lit, float elapsed, float duration)
{
	if (!lit) return 0.0f;
	duration = (std::max)(MathUtility::FiniteOr(duration, 0.12f), 0.0f);
	// 期間ゼロは即点火とし、ゼロ除算を避ける。
	if (duration == 0.0f) return 1.0f;
	const float t = std::clamp(MathUtility::FiniteOr(elapsed, 0.0f) / duration, 0.0f, 1.0f);
	return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

float LighterFlameRenderer::CalculateFlicker(float time, float phase)
{
	const float t = std::fmod(MathUtility::FiniteOr(time, 0.0f), 60.0f) * DirectX::XM_2PI / 60.0f;
	phase = MathUtility::FiniteOr(phase, 0.0f);
	// 重みの合計を1にし、周期が異なる三波を重ねても必ず±1以内に収める。
	return 0.5f * std::sin(t * 73.0f + phase) + 0.3f * std::sin(t * 131.0f + phase * 2.0f)
		+ 0.2f * std::sin(t * 211.0f + phase * 3.0f);
}

float LighterFlameRenderer::CalculatePhase(const std::string& uuid)
{
	// 実装ごとに変わり得るstd::hashを使わず、固定のFNV-1aで再現可能な個体差を作る。
	std::uint32_t hash = 2166136261u;
	for (unsigned char character : uuid) hash = (hash ^ character) * 16777619u;
	return static_cast<float>(hash % 65536u) * (DirectX::XM_2PI / 65536.0f);
}

bool LighterFlameRenderer::EnsureResources()
{
	if (mLoadedSpriteKey != mSpriteKey || !mTexture)
	{
		mLoadedSpriteKey = mSpriteKey;
		const auto path = AssetRegistry::GetInstance().GetSpritePath(mSpriteKey);
		mTexture = path.empty() ? nullptr : ResourceManager::LoadTexture(path);
	}
	if (!mTriedShader)
	{
		// 失敗を毎フレーム再試行してエラーを連続表示しないよう、一度だけ生成する。
		mTriedShader = true;
		if (FAILED(mShader.Create("Shader/VertexShader.hlsl", "Shader/FlamePixelShader.hlsl", InputElementType::Sprite)) ||
			!Renderer::CreateConstantBuffer(sizeof(FlameConstants), mFlameBuffer.GetAddressOf())) return false;
	}
	return mTexture && mShader.IsValid() && mFlameBuffer;
}

void LighterFlameRenderer::DrawTransparent(Renderer* renderer)
{
	// 消火はUpdateとDrawの間に起きても残さず、非表示の所持品も描画しない。
	if (!renderer || !mTransform || !ShouldDraw() || !EnsureResources()) return;
	const float ignition = GetIgnitionProgress();
	if (ignition <= 0.0f) return;
	const float flicker = mPreview ? 0.0f : CalculateFlicker(mFlickerTime, mPhase);
	const float amount = std::clamp(MathUtility::FiniteOr(mFlickerAmount, 0.12f), 0.0f, 1.0f);
	const Matrix& transform = mTransform->GetWorldMatrix();
	// 親子行列の軸長から実寸を取り、所持時・床置き時のスケールと回転の両方へ追従する。
	const float width = Vector3(transform._11, transform._12, transform._13).Length();
	const float height = Vector3(transform._21, transform._22, transform._23).Length();
	const Matrix world = CalculateWorld(transform.Translation(),
		Vector2(width * ignition, height * ignition * (1.0f + amount * 0.5f * flicker)),
		renderer->GetViewMatrix().Invert(), mBaseAnchorV, mMinViewHeightRatio);
	const auto frame = GetFrameSample();
	const FlameConstants constants{ frame.uvScale, frame.uvA, frame.uvB, frame.blend,
		std::clamp(MathUtility::FiniteOr(mBrightness, 1.0f), 0.0f, 4.0f) * ignition * (1.0f + amount * flicker), mTint, 0.0f };
	auto* context = Renderer::GetDeviceContext();
	context->UpdateSubresource(mFlameBuffer.Get(), 0, nullptr, &constants, 0, 0);
	Microsoft::WRL::ComPtr<ID3D11Buffer> previousBuffer;
	context->PSGetConstantBuffers(8, 1, previousBuffer.GetAddressOf());
	context->PSSetConstantBuffers(8, 1, mFlameBuffer.GetAddressOf());
	Microsoft::WRL::ComPtr<ID3D11BlendState> previousBlend;
	float blendFactor[4];
	UINT sampleMask;
	context->OMGetBlendState(previousBlend.GetAddressOf(), blendFactor, &sampleMask);
	// 黒背景を透過相当として扱い、深度を書かない加算なので炎同士を並べ替える必要はない。
	Renderer::SetBlendState(BlendState::Additive);
	SpriteQuadRenderer::DrawWithShader(renderer, mTexture.get(), world, mShader);
	context->OMSetBlendState(previousBlend.Get(), blendFactor, sampleMask);
	context->PSSetConstantBuffers(8, 1, previousBuffer.GetAddressOf());
}
