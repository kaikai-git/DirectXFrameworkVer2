#include "SkeletalMesh.h"
#include "Asset/AssetRegistry.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief スケルタルメッシュ読み込み時にAssimpへ指定する後処理フラグ
	 *
	 * 座標系をDirectX向けへ変換し、面を三角形化する。
	 * 同一の属性を持つ重複頂点をまとめ、FBXの面ごとの分割によるCPUスキニング負荷を抑える。
	 * aiProcess_PreTransformVerticesはボーン階層を失うため使用しない。
	 */
	constexpr unsigned int ImportFlags =
		aiProcess_ConvertToLeftHanded |
		aiProcess_Triangulate |
		aiProcess_JoinIdenticalVertices |
		aiProcess_LimitBoneWeights;
}

/**
 * @brief Assimpの行列をSimpleMathの行列へ変換する
 * @param m 変換元のAssimp行列
 * @return DirectXの行ベクトル規約に合わせて転置した行列
 */
Matrix SkeletalMesh::ConvertMatrix(const aiMatrix4x4& m)
{
	// Convert Assimp's column-vector matrix to DirectX's row-vector matrix.
	return Matrix(
		m.a1, m.b1, m.c1, m.d1,
		m.a2, m.b2, m.c2, m.d2,
		m.a3, m.b3, m.c3, m.d3,
		m.a4, m.b4, m.c4, m.d4
	);
}

/**
 * @brief Assimpのノード階層を内部ノード配列へ再帰的に登録する
 * @param source 登録するAssimpノード
 * @param parent 親ノードの内部インデックス。ルートの場合は-1
 * @return 登録したノードの内部インデックス
 */
int SkeletalMesh::AddNodeRecursive(const aiNode* source, int parent)
{
	const int index = static_cast<int>(mNodes.size());
	Node node;
	node.name = source->mName.C_Str();
	node.bindLocal = ConvertMatrix(source->mTransformation);
	// バインド姿勢はモデル読込後に変わらないため、毎フレームの行列分解を省く。
	node.bindLocal.Decompose(node.bindScale, node.bindRotation, node.bindTranslation);
	node.parent = parent;
	mNodes.push_back(node);
	mNodeMap[node.name] = index;

	if (parent >= 0)
	{
		mNodes[parent].children.push_back(index);
	}

	for (unsigned int i = 0; i < source->mNumChildren; ++i)
	{
		AddNodeRecursive(source->mChildren[i], index);
	}
	return index;
}

/**
 * @brief 各メッシュを所有するノード名を収集する
 * @param node 探索を開始するノード
 * @param meshNodeNames メッシュ番号に対応するノード名の格納先
 *
 * ボーンを持たない剛体パーツも、FBX内の所有ノードへ追従させるために使用する。
 */
void SkeletalMesh::MapMeshNodes(const aiNode* node, std::vector<std::string>& meshNodeNames) const
{
	for (unsigned int i = 0; i < node->mNumMeshes; ++i)
	{
		const unsigned int meshIndex = node->mMeshes[i];
		if (meshIndex < meshNodeNames.size())
		{
			meshNodeNames[meshIndex] = node->mName.C_Str();
		}
	}

	for (unsigned int i = 0; i < node->mNumChildren; ++i)
	{
		MapMeshNodes(node->mChildren[i], meshNodeNames);
	}
}

/**
 * @brief 頂点へボーンの影響情報を追加する
 * @param vertex 追加対象の頂点
 * @param boneIndex ボーン番号
 * @param weight ボーンウェイト
 *
 * 最大数を超えた場合は、現在の最小ウェイトより大きい影響だけを残す。
 */
void SkeletalMesh::AddWeight(SkinnedVertex& vertex, unsigned int boneIndex, float weight)
{
	for (size_t i = 0; i < MaxBoneInfluences; ++i)
	{
		if (vertex.boneWeights[i] == 0.0f)
		{
			vertex.boneIndices[i] = boneIndex;
			vertex.boneWeights[i] = weight;
			return;
		}
	}

	// 追加の影響度が最小の影響度より大きい場合置き換える
	size_t smallest = 0;
	for (size_t i = 1; i < MaxBoneInfluences; ++i)
	{
		if (vertex.boneWeights[i] < vertex.boneWeights[smallest])
		{
			smallest = i;
		}
	}
	if (weight > vertex.boneWeights[smallest])
	{
		vertex.boneIndices[smallest] = boneIndex;
		vertex.boneWeights[smallest] = weight;
	}
}

/**
 * @brief FBXモデル、マテリアル、ボーン階層を読み込む
 * @param fileName 読み込むモデルファイル
 * @param textureDirectory 外部テクスチャの検索先
 * @return 描画可能な頂点を読み込めた場合はtrue
 *
 * 頂点はバインドポーズのまま保持し、描画時にCPUスキニングする。
 * ボーンを持たないパーツには所有ノードを仮想ボーンとして割り当てる。
 */
bool SkeletalMesh::Load(const std::string& fileName, const std::string& textureDirectory)
{
	mVertices.clear();
	mIndices.clear();
	mSkinnedVertices.clear();
	mSubsets.clear();
	mMaterials.clear();
	mTextures.clear();
	mBones.clear();
	mBoneMap.clear();
	mNodes.clear();
	mNodeMap.clear();

	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(fileName, ImportFlags);
	if (!scene || !scene->mRootNode)
	{
		std::cerr << "SkeletalMesh load error: " << fileName << " " << importer.GetErrorString() << std::endl;
		return false;
	}

	AddNodeRecursive(scene->mRootNode, -1);
	mGlobalInverse = ConvertMatrix(scene->mRootNode->mTransformation).Invert();

	std::vector<std::string> meshNodeNames(scene->mNumMeshes);
	MapMeshNodes(scene->mRootNode, meshNodeNames);

	mMaterials.resize(scene->mNumMaterials);
	mTextures.resize(scene->mNumMaterials);
	for (unsigned int materialIndex = 0; materialIndex < scene->mNumMaterials; ++materialIndex)
	{
		aiMaterial* source = scene->mMaterials[materialIndex];
		MaterialData material{};
		aiColor4D color;

		material.ambient = Color(0, 0, 0, 1);
		material.diffuse = Color(1, 1, 1, 1);
		material.specular = Color(0, 0, 0, 1);
		material.emission = Color(0, 0, 0, 1);
		material.shiness = 0.0f;
		material.textureEnable = FALSE;

		if (aiGetMaterialColor(source, AI_MATKEY_COLOR_AMBIENT, &color) == AI_SUCCESS)
			material.ambient = Color(color.r, color.g, color.b, color.a);
		if (aiGetMaterialColor(source, AI_MATKEY_COLOR_DIFFUSE, &color) == AI_SUCCESS)
			material.diffuse = Color(color.r, color.g, color.b, color.a);
		if (aiGetMaterialColor(source, AI_MATKEY_COLOR_SPECULAR, &color) == AI_SUCCESS)
			material.specular = Color(color.r, color.g, color.b, color.a);
		if (aiGetMaterialColor(source, AI_MATKEY_COLOR_EMISSIVE, &color) == AI_SUCCESS)
			material.emission = Color(color.r, color.g, color.b, color.a);
		aiGetMaterialFloat(source, AI_MATKEY_SHININESS, &material.shiness);

		aiString texturePath;
		if (source->GetTexture(aiTextureType_DIFFUSE, 0, &texturePath) == AI_SUCCESS)
		{
			auto texture = std::make_unique<Texture>();
			bool loaded = false;
			if (const aiTexture* embedded = scene->GetEmbeddedTexture(texturePath.C_Str()))
			{
				loaded = texture->LoadFromMemory(
					reinterpret_cast<const unsigned char*>(embedded->pcData),
					static_cast<int>(embedded->mWidth)
				);
			}
			else
			{
				const std::filesystem::path relativePath(texturePath.C_Str());
				const std::filesystem::path fullPath =
					std::filesystem::path(textureDirectory) / relativePath.filename();
				loaded = texture->Load(fullPath.generic_string());
			}

			if (!loaded)
			{
				loaded = texture->Load(AssetRegistry::GetInstance().GetSpritePath("error"));
			}
			if (loaded)
			{
				mTextures[materialIndex] = std::make_shared<Texture::TextureType>();
				mTextures[materialIndex]->diffuse = std::move(texture);
				material.textureEnable = TRUE;
			}
		}
		mMaterials[materialIndex] = material;
	}

	unsigned int vertexBase = 0;
	unsigned int indexBase = 0;
	for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
	{
		const aiMesh* mesh = scene->mMeshes[meshIndex];
		std::vector<SkinnedVertex> localVertices(mesh->mNumVertices);

		for (unsigned int vertexIndex = 0; vertexIndex < mesh->mNumVertices; ++vertexIndex)
		{
			SkinnedVertex& vertex = localVertices[vertexIndex];
			vertex.bindVertex.position = Vector3(
				mesh->mVertices[vertexIndex].x,
				mesh->mVertices[vertexIndex].y,
				mesh->mVertices[vertexIndex].z
			);
			vertex.bindVertex.normal = mesh->HasNormals()
				? Vector3(mesh->mNormals[vertexIndex].x, mesh->mNormals[vertexIndex].y, mesh->mNormals[vertexIndex].z)
				: Vector3::Zero;
			vertex.bindVertex.color = mesh->HasVertexColors(0)
				? Color(
					mesh->mColors[0][vertexIndex].r,
					mesh->mColors[0][vertexIndex].g,
					mesh->mColors[0][vertexIndex].b,
					mesh->mColors[0][vertexIndex].a
				)
				: Color(1, 1, 1, 1);
			vertex.bindVertex.uv = mesh->HasTextureCoords(0)
				? Vector2(mesh->mTextureCoords[0][vertexIndex].x, mesh->mTextureCoords[0][vertexIndex].y)
				: Vector2::Zero;
		}

		for (unsigned int meshBoneIndex = 0; meshBoneIndex < mesh->mNumBones; ++meshBoneIndex)
		{
			const aiBone* sourceBone = mesh->mBones[meshBoneIndex];
			const std::string boneName = sourceBone->mName.C_Str();
			unsigned int boneIndex;
			auto found = mBoneMap.find(boneName);
			if (found == mBoneMap.end())
			{
				boneIndex = static_cast<unsigned int>(mBones.size());
				mBoneMap[boneName] = boneIndex;
				mBones.push_back({ boneName, ConvertMatrix(sourceBone->mOffsetMatrix) });
			}
			else
			{
				boneIndex = found->second;
			}

			for (unsigned int weightIndex = 0; weightIndex < sourceBone->mNumWeights; ++weightIndex)
			{
				const aiVertexWeight& weight = sourceBone->mWeights[weightIndex];
				if (weight.mVertexId < localVertices.size())
				{
					AddWeight(localVertices[weight.mVertexId], boneIndex, weight.mWeight);
				}
			}
		}

		// Attach an unskinned rigid mesh to the node that owns it.
		unsigned int rigidBoneIndex = 0;
		bool rigidBoneCreated = false;
		for (SkinnedVertex& vertex : localVertices)
		{
			float totalWeight = 0.0f;
			for (float weight : vertex.boneWeights) totalWeight += weight;

			if (totalWeight <= 0.0f)
			{
				if (!rigidBoneCreated)
				{
					rigidBoneIndex = static_cast<unsigned int>(mBones.size());
					const std::string nodeName = meshNodeNames[meshIndex].empty()
						? scene->mRootNode->mName.C_Str()
						: meshNodeNames[meshIndex];
					mBones.push_back({ nodeName, Matrix::Identity });
					rigidBoneCreated = true;
				}
				vertex.boneIndices[0] = rigidBoneIndex;
				vertex.boneWeights[0] = 1.0f;
			}
			else
			{
				for (float& weight : vertex.boneWeights) weight /= totalWeight;
			}
			mSkinnedVertices.push_back(vertex);
			mVertices.push_back(vertex.bindVertex);
		}

		for (unsigned int faceIndex = 0; faceIndex < mesh->mNumFaces; ++faceIndex)
		{
			const aiFace& face = mesh->mFaces[faceIndex];
			for (unsigned int i = 0; i < face.mNumIndices; ++i)
			{
				mIndices.push_back(face.mIndices[i]);
			}
		}

		Subset subset{};
		subset.vertexBase = vertexBase;
		subset.vertexNum = mesh->mNumVertices;
		subset.indexBase = indexBase;
		subset.indexNum = mesh->mNumFaces * 3;
		subset.materialIdx = mesh->mMaterialIndex;
		subset.materialName = scene->mMaterials[mesh->mMaterialIndex]->GetName().C_Str();
		mSubsets.push_back(subset);

		vertexBase += mesh->mNumVertices;
		indexBase += subset.indexNum;
	}

	// ボーン名から階層ノードへの対応は固定なので、フレームごとの文字列検索を避ける。
	for (Bone& bone : mBones)
	{
		const auto found = mNodeMap.find(bone.nodeName);
		bone.nodeIndex = found != mNodeMap.end() ? found->second : -1;
	}
	return !mSkinnedVertices.empty();
}

/**
 * @brief FBXファイルから先頭のアニメーションクリップを読み込む
 * @param fileName アニメーションを含むFBXファイル
 * @return ノード名別の移動、回転、拡縮キーを保持するクリップ
 */
SkeletalMesh::AnimationClip SkeletalMesh::LoadAnimation(const std::string& fileName)
{
	AnimationClip clip;
	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(fileName, ImportFlags);
	if (!scene || scene->mNumAnimations == 0)
	{
		std::cerr << "Animation load error: " << fileName << " " << importer.GetErrorString() << std::endl;
		return clip;
	}

	const aiAnimation* animation = scene->mAnimations[0];
	clip.name = animation->mName.length > 0
		? animation->mName.C_Str()
		: std::filesystem::path(fileName).stem().string();
	clip.durationTicks = animation->mDuration;
	clip.ticksPerSecond = animation->mTicksPerSecond > 0.0 ? animation->mTicksPerSecond : 25.0;

	for (unsigned int channelIndex = 0; channelIndex < animation->mNumChannels; ++channelIndex)
	{
		const aiNodeAnim* source = animation->mChannels[channelIndex];
		AnimationChannel channel;
		channel.positions.reserve(source->mNumPositionKeys);
		channel.rotations.reserve(source->mNumRotationKeys);
		channel.scales.reserve(source->mNumScalingKeys);

		for (unsigned int i = 0; i < source->mNumPositionKeys; ++i)
		{
			const aiVectorKey& key = source->mPositionKeys[i];
			channel.positions.push_back({
				key.mTime,
				Vector3(key.mValue.x, key.mValue.y, key.mValue.z)
			});
		}
		for (unsigned int i = 0; i < source->mNumRotationKeys; ++i)
		{
			const aiQuatKey& key = source->mRotationKeys[i];
			channel.rotations.push_back({
				key.mTime,
				Quaternion(key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w)
			});
		}
		for (unsigned int i = 0; i < source->mNumScalingKeys; ++i)
		{
			const aiVectorKey& key = source->mScalingKeys[i];
			channel.scales.push_back({
				key.mTime,
				Vector3(key.mValue.x, key.mValue.y, key.mValue.z)
			});
		}
		clip.channels[source->mNodeName.C_Str()] = std::move(channel);
	}
	return clip;
}

namespace
{
	/**
	 * @brief 指定時刻を挟む2つのキーを探し、補間した値を返す
	 * @param keys 補間対象のキー配列。時刻の昇順に並んでいること
	 * @param time 評価時刻（tick）
	 * @param fallback キーがない場合の既定値
	 * @param interpolate 前後のキーの値と補間係数から結果を求める関数
	 * @return 補間済みの値。キーの範囲外では端のキーの値
	 */
	template <typename KeyType, typename ValueType, typename Interpolate>
	ValueType SampleKeys(
		const std::vector<KeyType>& keys,
		double time,
		const ValueType& fallback,
		Interpolate interpolate)
	{
		if (keys.empty()) return fallback;
		if (keys.size() == 1 || time <= keys.front().time) return keys.front().value;

		// ベイク済みの長いクリップでも、終盤ほどキー探索が重くならないよう二分探索する。
		// 同時刻のキーがある場合は、従来と同じくその時刻の最後のキーから補間する。
		const KeyType* end = keys.data() + keys.size();
		const KeyType* next = std::upper_bound(keys.data(), end, time,
			[](double value, const KeyType& key) { return value < key.time; });
		if (next == end) return keys.back().value;
		const KeyType* previous = next - 1;
		const double span = next->time - previous->time;
		// 同じ時刻のキーに対してはゼロ除算せず、前の値を使う。
		const float factor = span > 0.0 ? static_cast<float>((time - previous->time) / span) : 0.0f;
		return interpolate(previous->value, next->value, factor);
	}
}

/**
 * @brief 指定時刻に対応するベクトルキーを線形補間する
 * @param keys 補間対象のキー配列
 * @param time 評価時刻（tick）
 * @param fallback キーがない場合の既定値
 * @return 補間済みのベクトル
 */
Vector3 SkeletalMesh::SampleVector(
	const std::vector<VectorKey>& keys,
	double time,
	const Vector3& fallback
)
{
	return SampleKeys(keys, time, fallback, [](const Vector3& from, const Vector3& to, float factor)
		{
			return Vector3::Lerp(from, to, factor);
		});
}

/**
 * @brief 指定時刻に対応する回転キーを球面線形補間する
 * @param keys 補間対象の回転キー配列
 * @param time 評価時刻（tick）
 * @param fallback キーがない場合の既定値
 * @return 正規化された補間済みクォータニオン
 */
Quaternion SkeletalMesh::SampleQuaternion(
	const std::vector<QuaternionKey>& keys,
	double time,
	const Quaternion& fallback
)
{
	return SampleKeys(keys, time, fallback, [](const Quaternion& from, const Quaternion& to, float factor)
		{
			Quaternion result = Quaternion::Slerp(from, to, factor);
			result.Normalize();
			return result;
		});
}

/**
 * @brief 現在のアニメーション姿勢から全ノードのグローバル行列を計算する
 * @param clip 評価するクリップ。nullptrの場合はバインドポーズ
 * @param animationTime 評価時刻（tick）
 * @param globalMatrices 計算結果の格納先
 *
 * チャンネルが存在しないノードには、FBXから読み込んだバインド姿勢を使用する。
 */
void SkeletalMesh::EvaluateNodeMatrices(
	const AnimationClip* clip,
	double animationTime,
	std::vector<Matrix>& globalMatrices
) const
{
	globalMatrices.resize(mNodes.size(), Matrix::Identity);
	for (size_t nodeIndex = 0; nodeIndex < mNodes.size(); ++nodeIndex)
	{
		const Node& node = mNodes[nodeIndex];
		Matrix local = node.bindLocal;

		if (clip)
		{
			auto channelIt = clip->channels.find(node.name);
			if (channelIt != clip->channels.end())
			{

				const AnimationChannel& channel = channelIt->second;
				const Vector3 scale = SampleVector(channel.scales, animationTime, node.bindScale);
				const Quaternion rotation = SampleQuaternion(channel.rotations, animationTime, node.bindRotation);
				const Vector3 translation = SampleVector(channel.positions, animationTime, node.bindTranslation);
				local =
					Matrix::CreateScale(scale) *
					Matrix::CreateFromQuaternion(rotation) *
					Matrix::CreateTranslation(translation);
			}
		}

		globalMatrices[nodeIndex] = node.parent >= 0
			? local * globalMatrices[node.parent]
			: local;
	}
}

/**
 * @brief 指定時刻のCPUスキニング結果を生成する
 * @param clip 評価するクリップ。nullptrの場合はバインドポーズ
 * @param timeSeconds 評価時刻（秒）
 * @param output 描画用頂点の格納先
 *
 * 各ボーンのオフセット行列、現在のノード行列、ルート逆行列から
 * スキニング行列を作成し、頂点位置と法線へウェイト付きで適用する。
 */
void SkeletalMesh::BuildSkinnedVertices(
	const AnimationClip* clip,
	float timeSeconds,
	std::vector<Vertex3D>& output
) const
{
	double animationTime = 0.0;
	if (clip && clip->IsValid())
	{
		const double ticks = static_cast<double>(timeSeconds) * clip->ticksPerSecond;
		animationTime = std::fmod(ticks, clip->durationTicks);
	}

	std::vector<Matrix> nodeGlobals;
	EvaluateNodeMatrices(clip, animationTime, nodeGlobals);

	std::vector<Matrix> boneMatrices(mBones.size(), Matrix::Identity);
	for (size_t boneIndex = 0; boneIndex < mBones.size(); ++boneIndex)
	{
		const int nodeIndex = mBones[boneIndex].nodeIndex;
		if (nodeIndex >= 0)
		{
			boneMatrices[boneIndex] =
				mBones[boneIndex].offset *
				nodeGlobals[nodeIndex] *
				mGlobalInverse;
		}
	}

	output.resize(mSkinnedVertices.size());
	const SkinnedVertex* sourceVertices = mSkinnedVertices.data();
	const Matrix* matrices = boneMatrices.data();
	Vertex3D* outputVertices = output.data();
	for (size_t vertexIndex = 0; vertexIndex < mSkinnedVertices.size(); ++vertexIndex)
	{
		const SkinnedVertex& source = sourceVertices[vertexIndex];
		Vertex3D vertex = source.bindVertex;
		// 同じバインド頂点を各ボーンで変形するため、位置と法線を一度だけSIMDレジスタへ読み込む。
		const auto bindPosition = DirectX::XMLoadFloat3(&source.bindVertex.position);
		const auto bindNormal = DirectX::XMLoadFloat3(&source.bindVertex.normal);
		const float* weights = source.boneWeights.data();
		const unsigned int* indices = source.boneIndices.data();
		auto position = DirectX::XMVectorZero();
		auto normal = DirectX::XMVectorZero();

		for (size_t influence = 0; influence < MaxBoneInfluences; ++influence)
		{
			const float weight = weights[influence];
			if (weight <= 0.0f) continue;
			const auto boneMatrix = DirectX::XMLoadFloat4x4(&matrices[indices[influence]]);
			const auto weightVector = DirectX::XMVectorReplicate(weight);
			position = DirectX::XMVectorMultiplyAdd(
				DirectX::XMVector3TransformCoord(bindPosition, boneMatrix), weightVector, position);
			normal = DirectX::XMVectorMultiplyAdd(
				DirectX::XMVector3TransformNormal(bindNormal, boneMatrix), weightVector, normal);
		}

		DirectX::XMStoreFloat3(&vertex.position, position);
		// ボーンの拡大縮小や混合で法線の長さが変わるため、照明へ渡す前に単位長へ戻す。
		if (DirectX::XMVector3Greater(DirectX::XMVector3LengthSq(normal), DirectX::XMVectorZero()))
		{
			normal = DirectX::XMVector3Normalize(normal);
		}
		DirectX::XMStoreFloat3(&vertex.normal, normal);
		outputVertices[vertexIndex] = vertex;
	}
}
