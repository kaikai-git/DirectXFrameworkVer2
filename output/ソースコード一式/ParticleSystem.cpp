#include "ParticleSystem.h"
#include "Asset/AssetRegistry.h"
#include "Physics/MathUtility.h"
#include "Physics/RandomUtility.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "Shader.h"
#include "Texture.h"
#include "VertexBuffer.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using DirectX::SimpleMath::Color;
using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector2;
using DirectX::SimpleMath::Vector3;

namespace
{
	// 読み込み直後などで経過時間が極端に長いフレームでも、パーティクルが一度に遠くまで飛んで軌道が崩れないよう、1回に進める時間の上限とする。
	constexpr float MaxSimulationStep = 0.1f;

	/** @brief 一度だけ作成を試み、失敗した場合は作り直さずに描画をあきらめるShader */
	struct LazyShader
	{
		Shader shader;
		bool hasFailed = false;	//作成に失敗したか

		/**
		 * @brief 初めて使うときに作成する
		 * @param pixelShaderPath ピクセルシェーダーのパス
		 * @return 使えるShader。作成に失敗した場合はnullptr
		 */
		Shader* Get(const char* pixelShaderPath)
		{
			if (hasFailed)
			{
				return nullptr;
			}
			// 作成に失敗した場合に毎フレーム作り直してエラーを出し続けないよう、一度だけ試す。
			if (!shader.IsValid() && FAILED(shader.Create("Shader/VertexShader.hlsl", pixelShaderPath, InputElementType::Sprite)))
			{
				hasFailed = true;
				return nullptr;
			}
			return &shader;
		}
	};

	/** @brief パーティクルの描画で全てのシステムが共有するGPU資源 */
	struct ParticleRenderResources
	{
		LazyShader streakShader;	//計算で描く、芯が明るく尾へ向けて消える線
		LazyShader softShader;		//計算で描く、中心ほど明るい丸
		LazyShader textureShader;	//スプライトの画像を貼る
		VertexBuffer<Vertex2D> vertexBuffer;
		std::size_t vertexCapacity = 0;	//頂点バッファへ格納できる頂点数
	};

	/**
	 * @brief パーティクルの共有GPU資源を取得する
	 * @return 発生元ごとにShaderをコンパイルし直さないよう、全てのシステムで共有する資源
	 */
	ParticleRenderResources& GetParticleRenderResources()
	{
		static ParticleRenderResources resources;
		return resources;
	}

	/**
	 * @brief 位置・色・UVから頂点を作る
	 * @param position 頂点のワールド座標
	 * @param color 乗算済みの頂点色
	 * @param uv 板ポリゴンの中での位置
	 * @return 板ポリゴンの頂点
	 */
	Vertex2D MakeVertex(const Vector3& position, const Color& color, const Vector2& uv)
	{
		Vertex2D vertex{};
		vertex.position = position;
		vertex.color = color;
		vertex.uv = uv;
		return vertex;
	}

	/**
	 * @brief 4隅を指定した板ポリゴンを三角形2枚として頂点列へ追加する
	 *
	 * 加算でも半透明でも裏面を描くパスなので、三角形の向きはそろえるだけで表裏は気にしない。
	 * @param corners 左上・右上・左下・右下の順のワールド座標
	 * @param uvs cornersと同じ順のUV
	 * @param color 乗算済みの頂点色
	 * @param outVertices 頂点の追加先
	 */
	void AppendQuad(const Vector3 (&corners)[4], const Vector2 (&uvs)[4], const Color& color, std::vector<Vertex2D>& outVertices)
	{
		constexpr int Order[] = { 0, 1, 2, 1, 3, 2 };
		for (int index : Order)
		{
			outVertices.push_back(MakeVertex(corners[index], color, uvs[index]));
		}
	}

	/**
	 * @brief 板ポリゴン全体を表す0～1のUVを、画像をタイルに分けたうちの1枚の範囲へ縮めて移す
	 *
	 * 列数×行数が1の設定や画像を使わない設定では、計算で描く形がUV全体を前提にしているため何もしない。
	 * @param uvs 板ポリゴンの4隅のUV。変換結果で上書きする
	 * @param effect タイルの分け方を持つ設定
	 * @param variant 使うタイルの番号。左上から右へ数え、行の端で次の行へ進む
	 */
	void MapUVsToTile(Vector2 (&uvs)[4], const ParticleEffect& effect, int variant)
	{
		const int tileCount = effect.GetTextureTileCount();
		if (tileCount <= 1)
		{
			return;
		}
		const int columns = (std::max)(effect.textureColumns, 1);
		const int rows = (std::max)(effect.textureRows, 1);
		// 設定を後から減らしても範囲外のタイルを読まないよう、番号をタイルの数で折り返す。
		const int tile = ((variant % tileCount) + tileCount) % tileCount;
		const Vector2 tileSize(1.0f / static_cast<float>(columns), 1.0f / static_cast<float>(rows));
		const Vector2 tileOrigin(static_cast<float>(tile % columns) * tileSize.x, static_cast<float>(tile / columns) * tileSize.y);
		for (Vector2& uv : uvs)
		{
			uv = tileOrigin + uv * tileSize;
		}
	}
}

ParticleSystem::ParticleSystem(std::size_t capacity)
{
	SetCapacity(capacity);
}

void ParticleSystem::SetCapacity(std::size_t capacity)
{
	mCapacity = capacity;
	if (mParticles.size() > mCapacity)
	{
		mParticles.resize(mCapacity);
	}
	// 上限まで先に確保し、パーティクルが増えるたびに配列を確保し直さないようにする。
	mParticles.reserve(mCapacity);
}

bool ParticleSystem::Emit(const Vector3& position, const Vector3& direction, float floorHeight, const Vector3& baseVelocity)
{
	if (!mEffect)
	{
		return false;
	}
	const ParticleEffect& effect = *mEffect;

	Vector3 axis = direction;
	// 向きの指定が無い場合もパーティクルを出せるよう、上向きを軸にする。
	if (!(axis.LengthSquared() > MathUtility::ZeroEpsilon))
	{
		axis = Vector3::Up;
	}
	axis.Normalize();

	Particle particle;
	particle.position = position;
	const Vector3 spreadDirection = CalculateConeDirection(
		axis, DirectX::XMConvertToRadians(effect.spreadAngle), RandomUtility::Float01(), RandomUtility::Float01());
	const Vector3 inherited(
		MathUtility::FiniteOr(baseVelocity.x, 0.0f),
		MathUtility::FiniteOr(baseVelocity.y, 0.0f),
		MathUtility::FiniteOr(baseVelocity.z, 0.0f));
	particle.velocity = spreadDirection * RandomUtility::Between(effect.minSpeed, effect.maxSpeed) + inherited;
	particle.lifetime = RandomUtility::Between(effect.minLifetime, effect.maxLifetime);
	particle.size = RandomUtility::Between(effect.minSize, effect.maxSize);
	particle.rotation = effect.randomRotation ? DirectX::XM_2PI * RandomUtility::Float01() : 0.0f;
	// 回転の向きをパーティクルごとに左右へ振り分け、全ての破片が同じ向きに回る不自然さを避ける。
	const float angularSign = RandomUtility::Float01() < 0.5f ? -1.0f : 1.0f;
	particle.angularSpeed = DirectX::XMConvertToRadians(RandomUtility::Between(effect.minAngularSpeed, effect.maxAngularSpeed)) * angularSign;
	particle.floorHeight = floorHeight;
	// 破片のように1枚の画像へ複数の形を並べた設定では、パーティクルごとに違うタイルを使い、同じ形が並んで見えないようにする。
	const int tileCount = effect.GetTextureTileCount();
	particle.variant = tileCount > 1 ? static_cast<int>(RandomUtility::Index(static_cast<std::size_t>(tileCount))) : 0;
	return EmitParticle(particle);
}

bool ParticleSystem::EmitParticle(const Particle& particle)
{
	if (mParticles.size() >= mCapacity || !(particle.lifetime > 0.0f))
	{
		return false;
	}
	mParticles.push_back(particle);
	return true;
}

void ParticleSystem::Update(float deltaTime)
{
	const float step = std::clamp(MathUtility::FiniteOr(deltaTime, 0.0f), 0.0f, MaxSimulationStep);
	if (step <= 0.0f || !mEffect)
	{
		return;
	}
	const ParticleEffect& effect = *mEffect;

	// 毎フレーム一定の割合を掛けるとフレームレートで減り方が変わるため、経過時間の指数で減衰させて同じ時間なら同じだけ遅くする。
	const float dragScale = std::exp(-(std::max)(effect.airDrag, 0.0f) * step);
	const float restitution = std::clamp(effect.bounceRestitution, 0.0f, 1.0f);
	const float friction = std::clamp(effect.bounceFriction, 0.0f, 1.0f);

	std::size_t index = 0;
	while (index < mParticles.size())
	{
		Particle& particle = mParticles[index];
		particle.age += step;
		if (particle.age >= particle.lifetime)
		{
			// 描画時にAlphaBlendなら並べ替え、Additiveなら順番に依存しないため、末尾と入れ替えて詰めれば要素をずらすコピーが要らない。
			// 入れ替えてきた末尾のパーティクルもまだ更新していないため、添字を進めずに同じ位置をもう一度処理する。
			particle = mParticles.back();
			mParticles.pop_back();
			continue;
		}

		particle.velocity.y -= effect.gravity * step;
		particle.velocity *= dragScale;
		particle.position += particle.velocity * step;
		particle.rotation += particle.angularSpeed * step;

		// 床より下へ落ちたときだけ跳ね返す。床から離れる向きに動いている間は、跳ねた直後の上昇を打ち消さないよう何もしない。
		if (effect.collideWithFloor && particle.position.y < particle.floorHeight && particle.velocity.y < 0.0f)
		{
			particle.position.y = particle.floorHeight;
			// 床へ向かう成分は反転して弱め、床に沿った成分は摩擦で弱めて、跳ねるたびに低く短く転がるようにする。
			particle.velocity.y = -particle.velocity.y * restitution;
			particle.velocity.x *= friction;
			particle.velocity.z *= friction;
			// 床をこすって転がりが弱まるのと同じだけ回転も弱め、着地した破片がいつまでもその場で回り続けないようにする。
			particle.angularSpeed *= friction;
		}
		++index;
	}
}

void ParticleSystem::AppendParticleVertices(
	const Particle& particle,
	const ParticleEffect& effect,
	const Vector3& cameraPosition,
	const Vector3& cameraRight,
	const Vector3& cameraUp,
	std::vector<Vertex2D>& outVertices)
{
	if (!(particle.lifetime > 0.0f))
	{
		return;
	}
	const float lifeRatio = std::clamp(particle.age / particle.lifetime, 0.0f, 1.0f);
	// 発生時の1倍から、寿命の終わりのEnd Size Scale倍へ寿命に比例して近づける。
	const float sizeScale = 1.0f + ((std::max)(effect.endSizeScale, 0.0f) - 1.0f) * lifeRatio;
	const float size = (std::max)(MathUtility::FiniteOr(particle.size, 0.0f), 0.0f) * sizeScale;
	const Color baseColor = Color::Lerp(effect.startColor, effect.endColor, lifeRatio);
	const float opacity = (std::max)(baseColor.A(), 0.0f) * effect.CalculateFade(lifeRatio);
	if (size <= 0.0f || opacity <= 0.0f)
	{
		return;
	}

	// 乗算済みアルファの合成で、加算と半透明を同じ式で描けるよう頂点色を作る。
	// 色へ不透明度を先に掛けておき、alphaは背景を隠す割合にする。加算では背景を隠さないため0にする。
	const float colorScale = (std::max)(effect.brightness, 0.0f) * opacity;
	const float coverage = effect.blendMode == ParticleBlendMode::AlphaBlend ? (std::min)(opacity, 1.0f) : 0.0f;
	const Color color(baseColor.R() * colorScale, baseColor.G() * colorScale, baseColor.B() * colorScale, coverage);

	Vector3 toCamera = cameraPosition - particle.position;
	// カメラと重なったパーティクルは向きを決められず、画面いっぱいに広がって見えるだけなので描かない。
	if (toCamera.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return;
	}
	toCamera.Normalize();
	const float halfSize = size * 0.5f;

	if (effect.renderMode == ParticleRenderMode::Billboard)
	{
		// 画面の右と上を回転角だけ回した軸で板ポリゴンを張り、画面と平行なままパーティクルごとに傾ける。
		const float cosine = std::cos(particle.rotation);
		const float sine = std::sin(particle.rotation);
		const Vector3 right = (cameraRight * cosine + cameraUp * sine) * halfSize;
		const Vector3 up = (cameraUp * cosine - cameraRight * sine) * halfSize;
		const Vector3 corners[4] =
		{
			particle.position - right + up,
			particle.position + right + up,
			particle.position - right - up,
			particle.position + right - up,
		};
		Vector2 uvs[4] = { Vector2(0.0f, 0.0f), Vector2(1.0f, 0.0f), Vector2(0.0f, 1.0f), Vector2(1.0f, 1.0f) };
		MapUVsToTile(uvs, effect, particle.variant);
		AppendQuad(corners, uvs, color, outVertices);
		return;
	}

	// 尾は速度と逆向きに伸ばし、直前にいた位置をなぞる線にして、速く飛ぶパーティクルの軌跡に見せる。
	const Vector3 streak = particle.velocity * effect.streakSeconds;
	float length = streak.Length();
	Vector3 direction;
	if (length > MathUtility::ZeroEpsilon)
	{
		direction = streak / length;
	}
	else
	{
		// 止まりかけたパーティクルは進行方向が無いため、画面の上方向へ伸ばして点として見せる。
		direction = cameraUp;
	}
	// 遅いパーティクルでも線の太さより短くならないようにし、潰れた板ポリゴンではなく点に見せる。
	length = (std::max)(length, size);

	// 進行方向と視線の両方に垂直な向きへ幅を取ると、どの角度から見ても板ポリゴンの面がカメラの方を向く。
	Vector3 side = direction.Cross(toCamera);
	if (side.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		// カメラへ向かって真っすぐ飛ぶパーティクルは外積が消えるため、画面の横方向へ幅を取る。長さは視線方向に潰れて点に見える。
		side = cameraRight;
	}
	side.Normalize();
	side *= halfSize;

	const Vector3 head = particle.position;
	const Vector3 tail = particle.position - direction * length;
	const Vector3 corners[4] = { head - side, head + side, tail - side, tail + side };
	Vector2 uvs[4] = { Vector2(0.0f, 0.0f), Vector2(1.0f, 0.0f), Vector2(0.0f, 1.0f), Vector2(1.0f, 1.0f) };
	MapUVsToTile(uvs, effect, particle.variant);
	AppendQuad(corners, uvs, color, outVertices);
}

Vector3 ParticleSystem::CalculateConeDirection(const Vector3& axis, float spreadAngle, float randomHeight, float randomAngle)
{
	const float angle = std::clamp(MathUtility::FiniteOr(spreadAngle, 0.0f), 0.0f, DirectX::XM_PI);
	// 傾きの角度を一様に選ぶと軸の付近に向きが集まるため、軸方向の成分（cos）を一様に選び、球面上で一様に散らす。
	const float cosine = 1.0f - std::clamp(randomHeight, 0.0f, 1.0f) * (1.0f - std::cos(angle));
	const float sine = std::sqrt((std::max)(1.0f - cosine * cosine, 0.0f));
	const float around = DirectX::XM_2PI * std::clamp(randomAngle, 0.0f, 1.0f);

	// 軸と平行にならない補助ベクトルとの外積で、軸に垂直な2方向を作る。軸が真上に近いときは右を補助に使う。
	const Vector3 helper = std::fabs(axis.y) < 0.99f ? Vector3::Up : Vector3::Right;
	Vector3 tangent = helper.Cross(axis);
	tangent.Normalize();
	const Vector3 bitangent = axis.Cross(tangent);

	Vector3 direction = axis * cosine + (tangent * std::cos(around) + bitangent * std::sin(around)) * sine;
	direction.Normalize();
	return direction;
}

Texture* ParticleSystem::EnsureTexture(const std::string& textureKey)
{
	if (textureKey != mLoadedTextureKey)
	{
		mLoadedTextureKey = textureKey;
		mTexture.reset();
		if (!textureKey.empty())
		{
			const std::string path = AssetRegistry::GetInstance().GetSpritePath(textureKey);
			mTexture = path.empty() ? nullptr : ResourceManager::LoadTexture(path);
			// 見つからない場合も名前を変えるまで同じ結果になるため、警告は名前が変わったときだけ出す。
			if (!mTexture)
			{
				std::cerr << "ParticleSystem: sprite '" << textureKey << "' was not found. Drawing the soft shape instead." << std::endl;
			}
		}
	}
	return mTexture.get();
}

void ParticleSystem::Draw(Renderer* renderer)
{
	if (!renderer || mParticles.empty() || !mEffect)
	{
		return;
	}
	const ParticleEffect& effect = *mEffect;

	// ビュー行列の逆行列はカメラのワールド行列で、1行目が右、2行目が上、4行目がカメラの位置を表す。
	const Matrix cameraWorld = renderer->GetViewMatrix().Invert();
	const Vector3 cameraPosition = cameraWorld.Translation();
	Vector3 cameraRight(cameraWorld._11, cameraWorld._12, cameraWorld._13);
	Vector3 cameraUp(cameraWorld._21, cameraWorld._22, cameraWorld._23);
	// 板ポリゴンの大きさを軸の長さで決めるため、カメラに拡大縮小が入っていてもパーティクルの大きさが変わらないよう単位ベクトルにそろえる。
	cameraRight.Normalize();
	cameraUp.Normalize();

	mDrawOrder.resize(mParticles.size());
	for (std::size_t index = 0; index < mDrawOrder.size(); ++index)
	{
		mDrawOrder[index] = index;
	}
	if (effect.blendMode == ParticleBlendMode::AlphaBlend)
	{
		// 半透明は手前のパーティクルが奥のパーティクルを隠すため、カメラから遠い順に描く。加算は足す順番で結果が変わらないので並べ替えない。
		std::sort(mDrawOrder.begin(), mDrawOrder.end(), [&](std::size_t left, std::size_t right)
		{
			return (mParticles[left].position - cameraPosition).LengthSquared() >
				(mParticles[right].position - cameraPosition).LengthSquared();
		});
	}

	mVertices.clear();
	for (std::size_t index : mDrawOrder)
	{
		AppendParticleVertices(mParticles[index], effect, cameraPosition, cameraRight, cameraUp, mVertices);
	}
	if (mVertices.empty())
	{
		return;
	}

	ParticleRenderResources& resources = GetParticleRenderResources();
	Texture* texture = EnsureTexture(effect.textureKey);
	Shader* shader = nullptr;
	if (texture)
	{
		shader = resources.textureShader.Get("Shader/ParticleTexturePixelShader.hlsl");
	}
	else if (effect.renderMode == ParticleRenderMode::Streak)
	{
		shader = resources.streakShader.Get("Shader/ParticleStreakPixelShader.hlsl");
	}
	else
	{
		shader = resources.softShader.Get("Shader/ParticleSoftPixelShader.hlsl");
	}
	if (!shader)
	{
		return;
	}

	if (mVertices.size() > resources.vertexCapacity)
	{
		// パーティクルの数は毎フレーム変わるため、作り直しが続かないよう余裕を持って確保する。
		const std::vector<Vertex2D> initialVertices(mVertices.size() * 2);
		resources.vertexBuffer.Create(initialVertices);
		resources.vertexCapacity = initialVertices.size();
	}
	resources.vertexBuffer.Update(mVertices);

	// 頂点はすでにワールド座標なので、描画時のワールド行列には単位行列を使う。
	Matrix identity = Matrix::Identity;
	renderer->SetWorldMatrix(&identity);

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	Microsoft::WRL::ComPtr<ID3D11BlendState> previousBlend;
	float blendFactor[4];
	UINT sampleMask;
	context->OMGetBlendState(previousBlend.GetAddressOf(), blendFactor, &sampleMask);
	// 頂点色を乗算済みにしてあるため、加算と半透明のどちらも乗算済みアルファの合成1つで描ける。
	Renderer::SetBlendState(BlendState::PremultipliedAlpha);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	shader->SetGPU();
	if (texture)
	{
		texture->SetGPU();
	}
	resources.vertexBuffer.SetGPU();
	context->Draw(static_cast<UINT>(mVertices.size()), 0);
	context->OMSetBlendState(previousBlend.Get(), blendFactor, sampleMask);
}
