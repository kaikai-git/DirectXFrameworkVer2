#include "RippleSurface.h"

#include "Physics/MathUtility.h"
#include "Renderer.h"
#include "StaticMesh.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

/** @brief RippleSurfaceが液面シェーダーへ渡す定数の配置と、液面の大きさの下限をまとめる */
namespace
{
	// RippleSurfacePixelShader.hlslのregister(b9)と同じ番号にする。
	// b8は炎などのシェーダーが使っているため、重ならない番号を選んでいる。
	constexpr UINT RippleBufferSlot = 9;
	// 液面の幅・奥行き・ワールド変換後の各軸がこれより短い場合は、逆行列や軸の正規化が不安定になるため描画も着水も受け付けない。
	constexpr float MinSurfaceAxis = 0.01f;

	/**
	 * @brief RippleSurfacePixelShaderに液面の座標軸、材質、波紋の経過時間を渡す
	 * @details
	 * HLSLのcbufferは16バイト単位で詰めるため、float3の直後にfloatを1つ置いて16バイトの行をそろえる。
	 * 並び順を変えるときは、HLSL側のRippleSurfaceBufferも同じ順に変える。
	 * 波紋の数はRippleSurfaceの非公開定数なので、テンプレート引数で受け取る。
	 */
	template<std::size_t RippleCount>
	struct RippleConstants
	{
		Vector3 cameraPosition;		///< 鏡面ハイライトの視線方向を求めるカメラのワールド座標
		float speed;				///< 波紋の先端が広がる速さ
		Vector3 axisX;				///< 液面UVのU方向に対応するワールド空間の単位ベクトル
		float wavelength;			///< 波1つ分の長さ
		Vector3 axisZ;				///< 液面UVのV方向に対応するワールド空間の単位ベクトル
		float amplitude;			///< 波の高さ
		Vector3 color;				///< 液面のベースカラー
		float decay;				///< 振幅を経過時間で弱める割合
		Vector2 size;				///< 液面の幅と奥行き（ワールド単位）。UVの差を実際の距離へ戻すのに使う
		float gloss;				///< 鏡面ハイライトの鋭さ
		float specular;				///< 鏡面ハイライトの強さ
		float lifetime;				///< 波紋の寿命。寿命の手前で振幅を0へ近づけるのに使う
		int rippleCount;			///< ripplesの先頭から何個が有効か
		Vector2 padding;			///< ripplesを16バイト境界から始めるためのパディング
		Vector4 surfaceU;		///< ワールド座標を液面UVのUへ変換する係数
		Vector4 surfaceV;		///< ワールド座標を液面UVのVへ変換する係数
		std::array<Vector4, RippleCount> ripples;	///< xyが着水点のUV、zが経過時間。wは未使用
	};
}

RippleSurface::RippleSurface(GameObject* owner, int updateOrder)
	: MeshRenderer(owner, updateOrder, "GEO_BloodPool")
{
	SetIncludedInNavMeshBake(false);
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

/**
 * @details
 * - ゲーム時間で波紋の経過時間を進める
 * - 寿命を過ぎた波紋を除き、残りを発生順に詰める
 */
void RippleSurface::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	// JSONやInspectorから範囲外や不正な値が入っても、Propertyの範囲と同じ値で扱う。
	const float lifetime = std::clamp(MathUtility::FiniteOr(mLifetime, 2.1f), 0.1f, 10.0f);
	// 寿命が残っている波紋だけを先頭から詰め直す。
	// 書き込み位置remainingは読み出し位置indexを追い越さないため、同じ配列の中で詰めても未処理の波紋を上書きしない。
	// 並び順を保つのは、AddImpactが先頭を最も古い波紋として捨てるため。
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
 * - MeshRendererのモデルBoundsから液面のローカル寸法を得る
 * - モデルの平面を0～1のUVと対応させ、Transformを適用する
 * - ゼロに近い拡大率などで逆変換できない液面を除く
 */
bool RippleSurface::TryGetSurfaceWorld(Matrix& world)
{
	const std::shared_ptr<StaticMesh> mesh = GetStaticMesh();
	if (!mTransform || !mesh || !mesh->GetBounds().IsValid()) return false;

	const MeshBounds& bounds = mesh->GetBounds();
	const Vector3 size = bounds.GetSize();
	constexpr float PlaneTolerance = 0.001f;
	// 液面はモデルのXZ平面に置く。FBXの軸変換で生じる微小な厚さは許容する。
	if (!MathUtility::IsFinite(size) || size.x < MinSurfaceAxis || size.z < MinSurfaceAxis || size.y > PlaneTolerance)
	{
		return false;
	}

	// XZの0～1をモデルの幅と奥行きに広げ、Boundsの端をUVの原点にしてからワールド空間へ移す。
	const Vector3 origin(bounds.min.x, bounds.GetCenter().y, bounds.min.z);
	world = Matrix::CreateScale(size.x, 1.0f, size.z) * Matrix::CreateTranslation(origin) * mTransform->GetWorldMatrix();
	const Vector3 axisX = Vector3::TransformNormal(Vector3::UnitX, world);
	const Vector3 axisZ = Vector3::TransformNormal(Vector3::UnitZ, world);
	const float determinant = world.Determinant();
	// 逆変換で波紋のUVを求めるため、つぶれた配置を除く。軸の長さはシェーダーの法線計算でも使う。
	return MathUtility::IsFinite(world.Translation()) && std::isfinite(determinant) &&
		determinant != 0.0f &&
		axisX.LengthSquared() >= MinSurfaceAxis * MinSurfaceAxis &&
		axisZ.LengthSquared() >= MinSurfaceAxis * MinSurfaceAxis;
}

/**
 * @details
 * - MeshRendererのレイ判定で滴の移動区間と描画面の交点を求める
 * - 交点を描画と共通の液面UVへ変換する
 * - 波紋の配列に着水点を追加し、飛沫に使うワールド座標を返す
 */
bool RippleSurface::TryImpact(const Physics::Ray& ray, Vector3& outPosition)
{
	float distance = 0.0f;
	if (!IsEnabled() || !RaycastMesh(ray, distance)) return false;

	Matrix world;
	if (!TryGetSurfaceWorld(world)) return false;

	// レイ判定が返す距離はワールド単位なので、方向を単位ベクトルにそろえて着水点を得る。
	Vector3 direction = ray.direction;
	direction.Normalize();
	const Vector3 position = ray.origin + direction * distance;
	// UVへの逆変換は描画時のシェーダーにも渡す。
	const Vector3 local = Vector3::Transform(position, world.Invert());
	if (!MathUtility::IsFinite(local)) return false;

	if (mRippleCount == MaxRipples)
	{
		// 枠が埋まっている場合は、新しい着水を表示しないよりも、ほぼ消えかけている最も古い波紋を消す方が目立たない。
		// 2番目以降を1つずつ前へずらして先頭の波紋を上書きし、空いた末尾の枠を次の行で使う。
		std::move(mRipples.begin() + 1, mRipples.end(), mRipples.begin());
		--mRippleCount;
	}
	mRipples[mRippleCount++] = { Vector2(local.x, local.z), 0.0f };
	outPosition = position;
	return true;
}

/**
 * @details
 * - デバイスを取得できたとき、シェーダーと定数バッファを一度だけ作る
 */
void RippleSurface::InitResources()
{
	// デバイスがまだ無いときは作成を試したことにせず、次の呼び出しでもう一度試す。
	if (mTriedResources || !Renderer::GetDevice()) return;
	// シェーダーのコンパイルなどに失敗した場合も、毎フレーム作り直さないよう先に試した印を付ける。
	mTriedResources = true;
	using Constants = RippleConstants<MaxRipples>;
	// HLSLのRippleSurfaceBufferは、波紋以外の値が16バイト×8行（128バイト）、波紋がfloat4×MAX_RIPPLES。
	// C++側の大きさが食い違うと値がずれて渡るため、コンパイル時に確かめる。
	static_assert(sizeof(Constants) == 128 + 16 * MaxRipples);
	// 頂点シェーダーはモデルと共通のものを使い、ワールド座標と法線を液面のピクセルシェーダーへ渡す。
	if (SUCCEEDED(mRippleShader.Create("Shader/ModelVertexShader.hlsl", "Shader/RippleSurfacePixelShader.hlsl", InputElementType::Model)))
	{
		Renderer::CreateConstantBuffer(sizeof(Constants), mConstants.GetAddressOf());
	}
}

/**
 * @details
 * - 有効な液面のワールド行列を取得し、波紋と材質の定数を作る
 * - 液面用の定数バッファを設定し、MeshRendererにモデルの描画を任せる
 * - 定数バッファの割り当てを元に戻す
 */
void RippleSurface::Draw(Renderer* renderer)
{
	InitResources();
	Matrix world;
	if (!mRippleShader.IsValid() || !mConstants || !TryGetSurfaceWorld(world)) return;

	RippleConstants<MaxRipples> constants{};
	// ビュー行列はワールドからカメラ空間への変換なので、その逆行列の平行移動成分がカメラのワールド座標になる。
	constants.cameraPosition = renderer->GetViewMatrix().Invert().Translation();
	// 単位平面のX・Z軸をワールドへ変換すると、長さが上面の実際の幅と奥行き、向きが液面上の軸になる。
	const Vector3 axisX = Vector3::TransformNormal(Vector3::UnitX, world);
	const Vector3 axisZ = Vector3::TransformNormal(Vector3::UnitZ, world);
	constants.size = Vector2(axisX.Length(), axisZ.Length());
	// 波の勾配をワールド法線へ反映する軸には、面の幅と奥行きを重ねて掛けない。
	// シェーダーは勾配をワールド単位で求めるため、軸は長さで割って単位ベクトルにする。
	constants.axisX = axisX / constants.size.x;
	constants.axisZ = axisZ / constants.size.y;
	// 着水点と同じ逆変換で各ピクセルのUVを求める。必要なXとZの列だけをシェーダーへ渡す。
	const Matrix worldToSurface = world.Invert();
	constants.surfaceU = Vector4(worldToSurface._11, worldToSurface._21, worldToSurface._31, worldToSurface._41);
	constants.surfaceV = Vector4(worldToSurface._13, worldToSurface._23, worldToSurface._33, worldToSurface._43);
	// JSONやInspectorから範囲外や不正な値が入っても、Propertyの範囲と同じ値でシェーダーへ渡す。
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

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->UpdateSubresource(mConstants.Get(), 0, nullptr, &constants, 0, 0);
	// b9に別のバッファが割り当てられていた場合に備え、描画後に元へ戻せるよう取っておく。
	// 戻さないと、後に描く物のシェーダーが液面の定数を読んでしまうおそれがある。
	Microsoft::WRL::ComPtr<ID3D11Buffer> previousBuffer;
	context->PSGetConstantBuffers(RippleBufferSlot, 1, previousBuffer.GetAddressOf());
	context->PSSetConstantBuffers(RippleBufferSlot, 1, mConstants.GetAddressOf());
	MeshRenderer::Draw(renderer);
	context->PSSetConstantBuffers(RippleBufferSlot, 1, previousBuffer.GetAddressOf());
}

bool RippleSurface::BindDrawShader()
{
	mRippleShader.SetGPU();
	return true;
}
