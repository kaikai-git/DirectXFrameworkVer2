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

/** @brief RippleSurfaceが液面シェーダーへ渡す定数の配置と、液面の大きさの下限をまとめる */
namespace
{
	// RippleSurfacePixelShader.hlslのregister(b9)と同じ番号にする。
	// b7・b8はテレビや炎などのシェーダーが使っているため、重ならない番号を選んでいる。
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
		std::array<Vector4, RippleCount> ripples;	///< xyが着水点のUV、zが経過時間。wは未使用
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
	// 行ベクトルの行列なので左から順に掛かる。1辺が1の平面を上面の幅と奥行きへ拡大し、
	// BoxColliderのローカルな上面の高さへ移動してから、所有者のワールド変換を掛ける。
	// 平面には厚さが無いため、Yは拡大せず1のままにする。こうすると逆変換後のYは所有者のローカル単位で上面からの高さを表す。
	const Vector3 top = box->GetCenter() + Vector3::UnitY * (size.y * 0.5f);
	world = Matrix::CreateScale(size.x, 1.0f, size.z) * Matrix::CreateTranslation(top) * mTransform->GetWorldMatrix();
	// 各軸の長さが0に近いと、AddImpactの逆行列やDrawの軸の正規化が成り立たないため、ここで無効として扱う。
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

	// 描画と同じ行列の逆行列で、着水点を単位平面の座標へ戻す。
	// 戻した座標のXZは平面の中心を原点に-0.5～0.5の範囲、Yは上面からの高さになる。
	// レイの交点には丸め誤差があるため、厚さ方向にわずかな誤差を許容する。
	const Vector3 local = Vector3::Transform(position, world.Invert());
	constexpr float TopTolerance = 0.01f;
	// 側面や底面に当たった点は上面の波紋にならないため、上面から離れていれば受け付けない。
	if (!MathUtility::IsFinite(local) || std::abs(local.y) > TopTolerance) return false;

	// シェーダーもUVの中心から半径0.5の円で切り抜く。ワールド空間では面の縦横比に沿った楕円になる。
	// 長さの2乗を半径0.5の2乗（0.25）と比べ、平方根を取らずに円の外側を除く。
	const Vector2 offset(local.x, local.z);
	if (offset.LengthSquared() >= 0.25f) return false;
	if (mRippleCount == MaxRipples)
	{
		// 枠が埋まっている場合は、新しい着水を表示しないよりも、ほぼ消えかけている最も古い波紋を消す方が目立たない。
		// 2番目以降を1つずつ前へずらして先頭の波紋を上書きし、空いた末尾の枠を次の行で使う。
		std::move(mRipples.begin() + 1, mRipples.end(), mRipples.begin());
		--mRippleCount;
	}
	// 中心原点の座標に0.5を足し、頂点のUVと同じ0～1の範囲にそろえる。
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
	// デバイスがまだ無いときは作成を試したことにせず、次の呼び出しでもう一度試す。
	if (mTriedResources || !Renderer::GetDevice()) return;
	// シェーダーのコンパイルなどに失敗した場合も、毎フレーム作り直さないよう先に試した印を付ける。
	mTriedResources = true;
	using Constants = RippleConstants<MaxRipples>;
	// HLSLのRippleSurfaceBufferは、波紋以外の値が16バイト×6行（96バイト）、波紋がfloat4×MAX_RIPPLES。
	// C++側の大きさが食い違うと値がずれて渡るため、コンパイル時に確かめる。
	static_assert(sizeof(Constants) == 96 + 16 * MaxRipples);
	// 頂点シェーダーはモデルと共通のものを使い、ワールド座標・法線・UVをピクセルシェーダーへ渡す。
	if (FAILED(mShader.Create("Shader/ModelVertexShader.hlsl", "Shader/RippleSurfacePixelShader.hlsl", InputElementType::Model)) ||
		!Renderer::CreateConstantBuffer(sizeof(Constants), mConstants.GetAddressOf())) return;

	// 中心が原点で1辺が1のXZ平面を作る。TryGetSurfaceWorldの行列で上面の大きさへ拡大する。
	// UVは0～1で、AddImpactが波紋の位置を記録するUVと同じ範囲にする。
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
	// 上から見て時計回りになる順に並べ、裏面カリングで上面だけが表として描かれるようにする。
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

	auto* context = Renderer::GetDeviceContext();
	context->UpdateSubresource(mConstants.Get(), 0, nullptr, &constants, 0, 0);
	// b9に別のバッファが割り当てられていた場合に備え、描画後に元へ戻せるよう取っておく。
	// 戻さないと、後に描く物のシェーダーが液面の定数を読んでしまうおそれがある。
	Microsoft::WRL::ComPtr<ID3D11Buffer> previousBuffer;
	context->PSGetConstantBuffers(RippleBufferSlot, 1, previousBuffer.GetAddressOf());
	context->PSSetConstantBuffers(RippleBufferSlot, 1, mConstants.GetAddressOf());
	renderer->SetWorldMatrix(&world);
	mShader.SetGPU();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();
	// 三角形2枚（インデックス6個）で平面全体を描き、楕円の外側はピクセルシェーダーで捨てる。
	context->DrawIndexed(6, 0, 0);
	context->PSSetConstantBuffers(RippleBufferSlot, 1, previousBuffer.GetAddressOf());
}
