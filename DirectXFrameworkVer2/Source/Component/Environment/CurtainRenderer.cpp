#include "CurtainRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "Shader.h"
#include "StaticMesh.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

namespace
{
	// Play開始時に布が重力で垂れて落ち着くまでの時間。
	constexpr float SettleSeconds = 2.0f;
	// 裏面を法線の反対側へずらす距離（ローカル単位）。表と裏が同じ位置にあると、
	// 光に対して裏向きの面だけを描く影のパスで布が自分自身を遮り、表面に黒い点が出る。
	constexpr float BackSideOffset = 0.02f;

	/** @brief JSONやInspectorからの非有限値を計算へ流さない @param value 設定値 @param fallback 代替値 @return 有限の設定値 */
	float Finite(float value, float fallback)
	{
		return std::isfinite(value) ? value : fallback;
	}

	/**
	 * @brief 全カーテンで共有するモデル用シェーダーを返す
	 * @return 作成済みのシェーダー
	 *
	 * ModelPixelShaderの実行時コンパイルはDebugビルドで数百ミリ秒かかるので、枚数分コンパイルしない。
	 */
	Shader& GetSharedShader()
	{
		static Shader shader;
		static bool hasTried = false;
		if (!hasTried)
		{
			// 失敗を毎フレーム再試行してエラーを連続表示しないよう、一度だけ生成する。
			hasTried = true;
			if (FAILED(shader.Create("Shader/ModelVertexShader.hlsl", "Shader/ModelPixelShader.hlsl", InputElementType::Model)))
			{
				std::cerr << "Curtain shader creation failed" << std::endl;
			}
		}
		return shader;
	}

	/** @brief 同じ個体は常に同じ揺れとなる位相をUUIDから作る @param uuid 個体の識別子 @return ラジアン単位の位相 */
	float CalculatePhase(const std::string& uuid)
	{
		// 実装ごとに変わり得るstd::hashを使わず、固定のFNV-1aで再現可能な個体差を作る。
		std::uint32_t hash = 2166136261u;
		for (unsigned char character : uuid) hash = (hash ^ character) * 16777619u;
		return static_cast<float>(hash % 65536u) * (DirectX::XM_2PI / 65536.0f);
	}
}

CurtainRenderer::CurtainRenderer(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterCustomProperty(PropertyFlags::Default,
		[this]() { AssetSelectorGUI::Draw("ModelKey", mModelKey, AssetRegistry::GetInstance().GetModelMap()); },
		[this](const nlohmann::json& json) { if (json.contains("ModelKey")) mModelKey = json.at("ModelKey").get<std::string>(); },
		[this](nlohmann::json& json) { json["ModelKey"] = mModelKey; });
	RegisterFloatProperty("Stiffness", "Stiffness", mStiffness, 10.0f, 50.0f, 3000.0f);
	RegisterFloatProperty("BendStiffness", "Bend Stiffness", mBendStiffness, 5.0f, 0.0f, 1000.0f);
	RegisterFloatProperty("Damping", "Damping", mDamping, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("Mass", "Mass", mMass, 0.01f, 0.5f, 10.0f);
	RegisterFloatProperty("Gravity", "Gravity", mGravity, 0.1f, 0.0f, 40.0f);
	RegisterVector3Property("WindDirection", "Wind Direction (local)", mWindDirection, 0.01f, -1.0f, 1.0f);
	RegisterFloatProperty("WindStrength", "Wind Strength", mWindStrength, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("GustStrength", "Gust Strength", mGustStrength, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("GustFrequency", "Gust Frequency", mGustFrequency, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("Turbulence", "Turbulence", mTurbulence, 0.01f, 0.0f, 1.0f);
	RegisterBoolProperty("UseWall", "Use Wall", mUseWall);
	RegisterFloatProperty("WallDistance", "Wall Distance (local)", mWallDistance, 0.01f, 0.0f, 10.0f);
	RegisterBoolProperty("PreviewInEditor", "Preview In Editor", mPreviewInEditor);
	RegisterBoolProperty("CastShadow", "Cast Shadow", mCastShadow);
}

void CurtainRenderer::StartRuntime()
{
	if (!EnsureResources() || !mSimulation.IsBuilt())
	{
		return;
	}
	mSimulation.Reset();
	mSimulation.Settle(BuildSettings(), SettleSeconds);
	WriteVertices();
}

void CurtainRenderer::UpdateRuntime(float deltaTime)
{
	if (!EnsureResources())
	{
		return;
	}
	mSimulation.Step(deltaTime, BuildSettings());
	WriteVertices();
}

void CurtainRenderer::StartEditor()
{
	EnsureResources();
}

void CurtainRenderer::UpdateEditor(float deltaTime)
{
	if (!EnsureResources() || !mSimulation.IsBuilt() || SceneManager::GetInstance().IsPaused())
	{
		return;
	}
	if (mPreviewInEditor)
	{
		mSimulation.Step(deltaTime, BuildSettings());
		mIsPreviewing = true;
		WriteVertices();
	}
	else if (mIsPreviewing)
	{
		// プレビューを止めたら、配置を確認しやすいようモデルの形へ戻す。
		mSimulation.Reset();
		mIsPreviewing = false;
		WriteVertices();
	}
}

bool CurtainRenderer::EnsureResources()
{
	if (!Renderer::GetDevice())
	{
		return false;
	}
	if (mHasTriedLoad && mLoadedModelKey == mModelKey)
	{
		return mMesh != nullptr;
	}
	// モデルが見つからない場合も毎フレーム読み直してエラーを連続表示しないよう、キーごとに一度だけ試す。
	mHasTriedLoad = true;
	mLoadedModelKey = mModelKey;
	mMesh.reset();
	mDrawVertices.clear();
	mDrawIndexCount = 0;
	mSubsets.clear();
	mMaterials.clear();
	mTextures.clear();

	const std::string modelPath = AssetRegistry::GetInstance().GetModelPath(mModelKey);
	if (modelPath.empty())
	{
		std::cerr << "Curtain model not found: " << mModelKey << std::endl;
		return false;
	}
	const std::string textureDirectory = std::filesystem::path(modelPath).parent_path().generic_string();
	mMesh = ResourceManager::LoadStaticMesh(modelPath, textureDirectory);
	if (!mMesh)
	{
		std::cerr << "Curtain model load failed: " << modelPath << std::endl;
		return false;
	}

	mBaseVertices = mMesh->GetVertices();
	std::vector<Vector3> positions;
	positions.reserve(mBaseVertices.size());
	for (const Vertex3D& vertex : mBaseVertices)
	{
		positions.push_back(vertex.position);
	}
	if (!mSimulation.Build(positions, mVertexToParticle))
	{
		// 布の計算ができないモデルでも、形だけは確認できるよう動かさずに描く。
		std::cerr << "Curtain model is not a grid, so it will not move: " << mModelKey << std::endl;
		mVertexToParticle.clear();
	}
	if (!mOwner || mOwner->GetUUID().empty())
	{
		mPhase = 0.0f;
	}
	else
	{
		mPhase = CalculatePhase(mOwner->GetUUID());
	}

	// モデルは片面しか持たないので、法線と面の向きを反転した裏面を複製する。
	// こうするとシェーダーや裏面カリングの設定を変えずに、裏から見ても正しく照らされる。
	// 光に対して裏向きの面だけを描く影のパスでも、表裏のどちらかが必ず描かれて影が欠けない。
	const unsigned int baseVertexCount = static_cast<unsigned int>(mBaseVertices.size());
	const auto& baseIndices = mMesh->GetIndices();
	std::vector<unsigned int> indices;
	indices.reserve(baseIndices.size() * 2);
	for (const Subset& source : mMesh->GetSubsets())
	{
		Subset subset = source;
		subset.indexBase = static_cast<unsigned int>(indices.size());
		subset.vertexBase = 0;
		for (unsigned int index = 0; index < source.indexNum; ++index)
		{
			indices.push_back(source.vertexBase + baseIndices[source.indexBase + index]);
		}
		// 三角形の2番目と3番目を入れ替えると表裏が逆になる。
		for (unsigned int index = 0; index + 2 < source.indexNum; index += 3)
		{
			const unsigned int first = source.vertexBase + baseIndices[source.indexBase + index];
			const unsigned int second = source.vertexBase + baseIndices[source.indexBase + index + 1];
			const unsigned int third = source.vertexBase + baseIndices[source.indexBase + index + 2];
			indices.push_back(baseVertexCount + first);
			indices.push_back(baseVertexCount + third);
			indices.push_back(baseVertexCount + second);
		}
		subset.indexNum = static_cast<unsigned int>(indices.size()) - subset.indexBase;
		mSubsets.push_back(subset);
	}
	mDrawIndexCount = static_cast<unsigned int>(indices.size());

	mDrawVertices.resize(mBaseVertices.size() * 2);
	mVertexBuffer.Create(mDrawVertices);
	mIndexBuffer.Create(indices);

	for (const MaterialData& data : mMesh->GetMaterials())
	{
		auto material = std::make_unique<Material>();
		material->Create(data);
		mMaterials.push_back(std::move(material));
	}
	mTextures = mMesh->GetTextures();

	GetSharedShader();
	WriteVertices();
	return true;
}

ClothSimulation::Settings CurtainRenderer::BuildSettings() const
{
	ClothSimulation::Settings settings;
	settings.stiffness = std::clamp(Finite(mStiffness, settings.stiffness), 0.0f, 3000.0f);
	settings.bendStiffness = std::clamp(Finite(mBendStiffness, settings.bendStiffness), 0.0f, 1000.0f);
	settings.damping = std::clamp(Finite(mDamping, settings.damping), 0.0f, 10.0f);
	settings.mass = std::clamp(Finite(mMass, settings.mass), 0.5f, 10.0f);
	settings.gravity = std::clamp(Finite(mGravity, settings.gravity), 0.0f, 40.0f);
	settings.windDirection = Vector3(Finite(mWindDirection.x, 0.0f), Finite(mWindDirection.y, 0.0f), Finite(mWindDirection.z, 0.0f));
	settings.windStrength = std::clamp(Finite(mWindStrength, settings.windStrength), 0.0f, 100.0f);
	settings.gustStrength = std::clamp(Finite(mGustStrength, settings.gustStrength), 0.0f, 1.0f);
	settings.gustFrequency = std::clamp(Finite(mGustFrequency, settings.gustFrequency), 0.0f, 2.0f);
	settings.turbulence = std::clamp(Finite(mTurbulence, settings.turbulence), 0.0f, 1.0f);
	settings.useWall = mUseWall;
	settings.wallDistance = (std::max)(Finite(mWallDistance, settings.wallDistance), 0.0f);
	settings.phase = mPhase;
	return settings;
}

void CurtainRenderer::WriteVertices()
{
	if (mBaseVertices.empty() || mDrawVertices.empty())
	{
		return;
	}
	const std::size_t vertexCount = mBaseVertices.size();
	const auto& particles = mSimulation.GetParticles();
	const bool canMove = !mVertexToParticle.empty();

	// 粒子ごとに一度だけ布の向きの変化を求め、同じ粒子を共有する頂点で使い回す。
	std::vector<Vector3> normalChanges;
	if (canMove)
	{
		normalChanges.resize(particles.size());
		for (int index = 0; index < static_cast<int>(particles.size()); ++index)
		{
			normalChanges[index] = mSimulation.CalculateNormal(index) - mSimulation.GetRestNormal(index);
		}
	}

	for (std::size_t vertex = 0; vertex < vertexCount; ++vertex)
	{
		Vertex3D front = mBaseVertices[vertex];
		if (canMove)
		{
			const int particle = mVertexToParticle[vertex];
			front.position = particles[particle].position;
			// モデルの法線はひだの山と谷で傾いて陰影を作っている。布全体の傾きの差だけを足し、
			// 形から法線を計算し直して粗い格子の折れ目が目立ったり、ひだの陰影が消えたりしないようにする。
			front.normal += normalChanges[particle];
			if (front.normal.LengthSquared() > 0.0f)
			{
				front.normal.Normalize();
			}
		}
		mDrawVertices[vertex] = front;
		// 裏面は光の計算が裏側を向くよう法線を反転し、薄い厚みの分だけ裏側へずらす。
		Vertex3D back = front;
		back.normal = -front.normal;
		back.position += back.normal * BackSideOffset;
		mDrawVertices[vertexCount + vertex] = back;
	}
	mVertexBuffer.Update(mDrawVertices);
}

void CurtainRenderer::Draw(Renderer* renderer)
{
	if (!renderer || !mTransform || !EnsureResources() || !GetSharedShader().IsValid())
	{
		return;
	}
	Matrix world = mTransform->GetMutableWorldMatrix();
	renderer->SetWorldMatrix(&world);
	GetSharedShader().SetGPU();
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	for (const Subset& subset : mSubsets)
	{
		if (subset.materialIdx >= mMaterials.size())
		{
			continue;
		}
		mMaterials[subset.materialIdx]->SetGPU();
		if (subset.materialIdx < mTextures.size() && mTextures[subset.materialIdx] && mTextures[subset.materialIdx]->diffuse)
		{
			mTextures[subset.materialIdx]->diffuse->SetGPU();
		}
		else
		{
			// 前に描いた物のテクスチャが布に貼られないようにする。
			ID3D11ShaderResourceView* nullTexture = nullptr;
			context->PSSetShaderResources(0, 1, &nullTexture);
		}
		context->DrawIndexed(subset.indexNum, subset.indexBase, subset.vertexBase);
	}
}

void CurtainRenderer::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!mCastShadow || !mTransform || mSubsets.empty())
	{
		return;
	}
	// 計算済みの頂点をそのまま使い、通常描画と影で布の形がずれないようにする。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();
	shadowRenderer.DrawMesh(mTransform->GetMutableWorldMatrix(), mSubsets);
}
