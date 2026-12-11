#include "RippleSurface.h"

#include "Component/Common/Collider/BoxCollider.h"
#include "GameObject.h"
#include "Physics/MathUtility.h"
#include "Renderer.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace DirectX::SimpleMath;

/** @brief 液面シェーダーに渡す定数の配置を定義する */
namespace
{
	constexpr UINT RippleBufferSlot = 9;
	constexpr float MinSurfaceAxis = 0.01f;

	/** @brief RippleSurfacePixelShaderに液面の座標軸、材質、波紋の経過時間を渡す */
	template<std::size_t RippleCount>
	struct RippleConstants
	{
		Vector3 cameraPosition;
		float speed;
		Vector3 axisX;
		float wavelength;
		Vector3 axisZ;
		float amplitude;
		Vector3 color;
		float decay;
		Vector2 size;
		float gloss;
		float specular;
		float lifetime;
		int rippleCount;
		Vector2 padding;
		std::array<Vector4, RippleCount> ripples;
	};
}

RippleSurface::RippleSurface(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("WaveSpeed", "波紋の速度", mSpeed, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("Amplitude", "波紋の振幅", mAmplitude, 0.001f, 0.0f, 1.0f);
	RegisterFloatProperty("Wavelength", "波長", mWavelength, 0.05f, 0.1f, 20.0f);
	RegisterFloatProperty("Decay", "減衰率", mDecay, 0.05f, 0.0f, 20.0f);
	RegisterFloatProperty("Lifetime", "波紋の寿命 (秒)", mLifetime, 0.05f, 0.1f, 10.0f);
	RegisterColor3Property("Color", "液面の色", mColor);
	RegisterFloatProperty("Gloss", "光沢の鋭さ", mGloss, 1.0f, 1.0f, 128.0f);
	RegisterFloatProperty("Specular", "光沢の強さ", mSpecular, 0.01f, 0.0f, 4.0f);
}

/**
 * @details
 * - 前の実行で残った波紋を消す
 * - 液面の描画資源を準備する
 */
void RippleSurface::StartRuntime()
{
	mRippleCount = 0;
	InitResources();
}

void RippleSurface::StartEditor()
{
	InitResources();
}

/**
 * @details
 * - ゲーム時間で波紋の経過時間を進める
 * - 寿命を過ぎた波紋を除き、残りを発生順に詰める
 */
void RippleSurface::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	const float lifetime = std::clamp(MathUtility::FiniteOr(mLifetime, 2.1f), 0.1f, 10.0f);
	std::size_t remaining = 0;
	for (std::size_t index = 0; index < mRippleCount; ++index)
	{
		Ripple ripple = mRipples[index];
		ripple.age += deltaTime;
		if (ripple.age < lifetime)
		{
			mRipples[remaining++] = ripple;
		}
	}
	mRippleCount = remaining;
}

/**
 * @details
 * - 有効なBoxColliderの寸法とローカル上面を取得する
 * - 単位平面を上面の幅と奥行きへ拡大し、所有者のワールド変換を適用する
 */
bool RippleSurface::TryGetSurfaceWorld(Matrix& world) const
{
	const BoxCollider* box = mOwner->GetComponent<BoxCollider>();
	if (!box || !box->IsEnabled() || !mTransform) return false;
	const Vector3 size = box->GetSize();
	if (!MathUtility::IsFinite(size) || size.x < MinSurfaceAxis || size.y <= 0.0f || size.z < MinSurfaceAxis) return false;

	// XZ平面をBoxColliderの上面に合わせ、描画と衝突点の座標変換を共通にする。
	const Vector3 top = box->GetCenter() + Vector3::UnitY * (size.y * 0.5f);
	world = Matrix::CreateScale(size.x, 1.0f, size.z) * Matrix::CreateTranslation(top) * mTransform->GetWorldMatrix();
	const Vector3 axisX = Vector3::TransformNormal(Vector3::UnitX, world);
	const Vector3 axisY = Vector3::TransformNormal(Vector3::UnitY, world);
	const Vector3 axisZ = Vector3::TransformNormal(Vector3::UnitZ, world);
	return MathUtility::IsFinite(world.Translation()) &&
		axisX.LengthSquared() >= MinSurfaceAxis * MinSurfaceAxis &&
		axisY.LengthSquared() >= MinSurfaceAxis * MinSurfaceAxis &&
		axisZ.LengthSquared() >= MinSurfaceAxis * MinSurfaceAxis;
}

/**
 * @details
 * - 着水点を液面のローカル座標へ変換し、上面と楕円の内側にある点だけを受け付ける
 * - 配列が埋まっている場合は最も古い波紋を外し、新しい波紋を末尾へ加える
 */
bool RippleSurface::AddImpact(const Vector3& position)
{
	Matrix world;
	if (!TryGetSurfaceWorld(world)) return false;

	// レイの交点には丸め誤差があるため、厚さ方向にわずかな誤差を許容する。
	const Vector3 local = Vector3::Transform(position, world.Invert());
	constexpr float TopTolerance = 0.01f;
	if (!MathUtility::IsFinite(local) || std::abs(local.y) > TopTolerance) return false;

	// シェーダーもUVの中心から半径0.5の円で切り抜く。ワールド空間では面の縦横比に沿った楕円になる。
	const Vector2 offset(local.x, local.z);
	if (offset.LengthSquared() >= 0.25f) return false;
	if (mRippleCount == MaxRipples)
	{
		std::move(mRipples.begin() + 1, mRipples.end(), mRipples.begin());
		--mRippleCount;
	}
	mRipples[mRippleCount++] = { offset + Vector2(0.5f, 0.5f), 0.0f };
	return true;
}

/**
 * @details
 * - デバイスを取得できたとき、シェーダーと定数バッファを一度だけ作る
 * - 上向きのXZ平面を構成する頂点とインデックスをGPUへ送る
 */
void RippleSurface::InitResources()
{
	if (mTriedResources || !Renderer::GetDevice()) return;
	mTriedResources = true;
	using Constants = RippleConstants<MaxRipples>;
	static_assert(sizeof(Constants) == 96 + 16 * MaxRipples);
	if (FAILED(mShader.Create("Shader/ModelVertexShader.hlsl", "Shader/RippleSurfacePixelShader.hlsl", InputElementType::Model)) ||
		!Renderer::CreateConstantBuffer(sizeof(Constants), mConstants.GetAddressOf())) return;

	std::vector<Vertex3D> vertices(4);
	const Vector2 coords[] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } };
	for (std::size_t index = 0; index < vertices.size(); ++index)
	{
		const Vector2 uv = coords[index];
		vertices[index].position = Vector3(uv.x - 0.5f, 0.0f, uv.y - 0.5f);
		vertices[index].normal = Vector3::UnitY;
		vertices[index].uv = uv;
	}
	mVertexBuffer.Create(vertices);
	mIndexBuffer.Create(std::vector<unsigned short>{ 0, 1, 2, 2, 1, 3 });
}

/**
 * @details
 * - 有効な液面のワールド行列を取得し、波紋と材質の定数を作る
 * - 不透明パスで楕円を描き、その後に描く滴と飛沫が液面の深度を読めるようにする
 * - 定数バッファの割り当てを元に戻す
 */
void RippleSurface::Draw(Renderer* renderer)
{
	InitResources();
	Matrix world;
	if (!mShader.IsValid() || !mConstants || !TryGetSurfaceWorld(world)) return;

	RippleConstants<MaxRipples> constants{};
	constants.cameraPosition = renderer->GetViewMatrix().Invert().Translation();
	const Vector3 axisX = Vector3::TransformNormal(Vector3::UnitX, world);
	const Vector3 axisZ = Vector3::TransformNormal(Vector3::UnitZ, world);
	constants.size = Vector2(axisX.Length(), axisZ.Length());
	// 波の勾配をワールド法線へ反映する軸には、面の幅と奥行きを重ねて掛けない。
	constants.axisX = axisX / constants.size.x;
	constants.axisZ = axisZ / constants.size.y;
	constants.speed = std::clamp(MathUtility::FiniteOr(mSpeed, 17.0f), 0.1f, 100.0f);
	constants.wavelength = std::clamp(MathUtility::FiniteOr(mWavelength, 1.4f), 0.1f, 20.0f);
	constants.amplitude = std::clamp(MathUtility::FiniteOr(mAmplitude, 0.075f), 0.0f, 1.0f);
	constants.color = mColor;
	constants.decay = std::clamp(MathUtility::FiniteOr(mDecay, 1.6f), 0.0f, 20.0f);
	constants.gloss = std::clamp(MathUtility::FiniteOr(mGloss, 32.0f), 1.0f, 128.0f);
	constants.specular = std::clamp(MathUtility::FiniteOr(mSpecular, 0.75f), 0.0f, 4.0f);
	constants.lifetime = std::clamp(MathUtility::FiniteOr(mLifetime, 2.1f), 0.1f, 10.0f);
	constants.rippleCount = static_cast<int>(mRippleCount);
	for (std::size_t index = 0; index < mRippleCount; ++index)
	{
		const Ripple& ripple = mRipples[index];
		constants.ripples[index] = Vector4(ripple.uv.x, ripple.uv.y, ripple.age, 0.0f);
	}

	auto* context = Renderer::GetDeviceContext();
	context->UpdateSubresource(mConstants.Get(), 0, nullptr, &constants, 0, 0);
	Microsoft::WRL::ComPtr<ID3D11Buffer> previousBuffer;
	context->PSGetConstantBuffers(RippleBufferSlot, 1, previousBuffer.GetAddressOf());
	context->PSSetConstantBuffers(RippleBufferSlot, 1, mConstants.GetAddressOf());
	renderer->SetWorldMatrix(&world);
	mShader.SetGPU();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();
	context->DrawIndexed(6, 0, 0);
	context->PSSetConstantBuffers(RippleBufferSlot, 1, previousBuffer.GetAddressOf());
}
