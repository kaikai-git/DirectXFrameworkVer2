#include "SkeletalMesh.h"
#include "Asset/AssetRegistry.h"
#include "ResourceManager.h"
#include "Physics/MathUtility.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

/** @brief スケルタルメッシュの読み込みとポーズ計算に使う座標変換や補間処理をまとめる */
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

	/**
	 * @brief Assimpの行列をSimpleMathの行列へ変換する
	 * @param m 変換元のAssimp行列
	 * @return DirectXの行ベクトル規約に合わせて転置した行列
	 */
	Matrix ConvertMatrix(const aiMatrix4x4& m)
	{
		// Assimpは「行列×列ベクトル」、DirectXは「行ベクトル×行列」の順で掛けるため、
		// 転置して同じ変換になるよう並びをそろえる。
		return Matrix(
			m.a1, m.b1, m.c1, m.d1,
			m.a2, m.b2, m.c2, m.d2,
			m.a3, m.b3, m.c3, m.d3,
			m.a4, m.b4, m.c4, m.d4
		);
	}

	/**
	 * @brief 各メッシュを所有するノード名を収集する
	 * @param node 探索を開始するノード
	 * @param meshNodeNames メッシュ番号に対応するノード名の格納先
	 *
	 * ボーンを持たない剛体パーツも、FBX内の所有ノードへ追従させるために使用する。
	 */
	void MapMeshNodes(const aiNode* node, std::vector<std::string>& meshNodeNames)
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
}

/**
 * @brief Assimpのノード階層を内部ノード配列へ再帰的に登録する
 * @param source 登録するAssimpノード
 * @param parent 親ノードの内部インデックス。ルートの場合は-1
 * @return 登録したノードの内部インデックス
 *
 * 自分を登録してから子を登録する（行きがけ順）。そのため親の番号は必ず子より小さく、
 * あるノードの子孫は、そのノードの直後に連続した番号で並ぶ。
 */
int SkeletalMesh::AddNodeRecursive(const aiNode* source, int parent)
{
	const int index = static_cast<int>(mNodes.size());
	Node node;
	node.name = source->mName.C_Str();
	node.bindLocal = ConvertMatrix(source->mTransformation);
	// バインドポーズはモデル読込後に変わらないため、毎フレームの行列分解を省く。
	node.bindLocal.Decompose(node.bindScale, node.bindRotation, node.bindTranslation);
	node.parent = parent;
	mNodes.push_back(node);
	mNodeMap[node.name] = index;

	for (unsigned int i = 0; i < source->mNumChildren; ++i)
	{
		AddNodeRecursive(source->mChildren[i], index);
	}
	// 子孫をすべて登録し終えた時点の末尾が、自分の子孫の範囲の終わりになる。
	// 子孫へまとめて変換を掛けるとき、子の一覧をたどらず範囲のループで済ませるために記録する。
	mNodes[index].subtreeEnd = static_cast<int>(mNodes.size());
	return index;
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

bool SkeletalMesh::Load(const std::string& fileName, const std::string& textureDirectory)
{
	return LoadWithStatus(fileName, textureDirectory) == SkeletalModelLoadStatus::Loaded;
}

/**
 * @details
 * - 以前のモデルのデータを消してからファイルを解析し、解析失敗とメッシュが無い場合を区別する
 * - ノード階層とバインドポーズ、マテリアルとテクスチャを取り込む
 * - メッシュごとに頂点へボーンの影響を対応付け、同じマテリアルが続く部分を1つのサブセットにまとめる
 * - ボーン名からポーズ計算に使うノード番号を求め、描画できる頂点があるか確認する
 *
 * 頂点はバインドポーズのまま保持し、描画時にCPUスキニングする。
 * ボーンを持たないパーツには所有ノードを仮想ボーンとして割り当てる。
 */
SkeletalModelLoadStatus SkeletalMesh::LoadWithStatus(const std::string& fileName, const std::string& textureDirectory)
{
	// モデルを読み直すと、以前のノード名のボーンマッピングは新しいモデルには使えない。
	mHumanoidRigAsset.store(nullptr);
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
	mBindNodeMatrices.clear();

	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(fileName, ImportFlags);
	if (!scene || !scene->mRootNode)
	{
		std::cerr << "SkeletalMesh load error: " << fileName << " " << importer.GetErrorString() << std::endl;
		return SkeletalModelLoadStatus::ParseFailed;
	}
	// クリップ専用のFBXは、ノード階層を解析できても頂点を持たない。
	if (!scene->HasMeshes())
	{
		return SkeletalModelLoadStatus::NoMesh;
	}

	AddNodeRecursive(scene->mRootNode, -1);
	mGlobalInverse = ConvertMatrix(scene->mRootNode->mTransformation).Invert();
	// 首を目標へ向けるとき、頭の正面がどの軸かをバインドポーズとの差から求めるため保持しておく。
	std::vector<NodeTransform> bindLocalPose;
	SampleLocalPoseAtTicks(nullptr, 0.0, bindLocalPose);
	BuildModelPose(bindLocalPose, mBindNodeMatrices);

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
			std::shared_ptr<Texture> texture;
			if (const aiTexture* embedded = scene->GetEmbeddedTexture(texturePath.C_Str()))
			{
				// 内蔵画像の参照名は別のモデルと重複するため、キャッシュのキーには使わない。
				texture = std::make_shared<Texture>();
				if (!texture->LoadFromMemory(reinterpret_cast<const unsigned char*>(embedded->pcData),
					static_cast<int>(embedded->mWidth)))
				{
					texture.reset();
				}
			}
			else
			{
				const std::filesystem::path relativePath(texturePath.C_Str());
				const std::filesystem::path fullPath = std::filesystem::path(textureDirectory) / relativePath.filename();
				texture = ResourceManager::LoadTexture(fullPath.generic_string());
			}

			if (!texture)
			{
				texture = ResourceManager::LoadTexture(AssetRegistry::GetInstance().GetSpritePath("error"));
			}
			if (texture)
			{
				mTextures[materialIndex] = std::make_shared<Texture::TextureType>();
				mTextures[materialIndex]->diffuse = std::move(texture);
				material.textureEnable = TRUE;
			}
		}
		mMaterials[materialIndex] = material;
	}

	for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
	{
		const aiMesh* mesh = scene->mMeshes[meshIndex];
		// 描画順と影専用マテリアルの判定を保つため、同じマテリアルが連続する場合だけ描画をまとめる。
		if (mSubsets.empty() || mSubsets.back().materialIdx != mesh->mMaterialIndex)
		{
			Subset& subset = mSubsets.emplace_back();
			subset.vertexBase = static_cast<unsigned int>(mVertices.size());
			subset.indexBase = static_cast<unsigned int>(mIndices.size());
			subset.materialIdx = mesh->mMaterialIndex;
			subset.materialName = scene->mMaterials[mesh->mMaterialIndex]->GetName().C_Str();
		}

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

		// ボーンの影響を持たない剛体パーツは、そのままではポーズに追従せず取り残されるため、
		// メッシュを所有するノードを仮想ボーンとして追加し、ウェイト1で結び付ける。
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

		// Assimp の頂点番号は各メッシュで0から始まる。先行する頂点数を足し、
		// 描画とレイ判定が共通で使うサブセット先頭からの相対番号に変換する。
		Subset& subset = mSubsets.back();
		for (unsigned int faceIndex = 0; faceIndex < mesh->mNumFaces; ++faceIndex)
		{
			const aiFace& face = mesh->mFaces[faceIndex];
			for (unsigned int i = 0; i < face.mNumIndices; ++i)
			{
				mIndices.push_back(subset.vertexNum + face.mIndices[i]);
			}
		}

		subset.vertexNum += mesh->mNumVertices;
		subset.indexNum = static_cast<unsigned int>(mIndices.size()) - subset.indexBase;
	}

	// ボーン名から階層ノードへの対応は固定なので、フレームごとの文字列検索を避ける。
	for (Bone& bone : mBones)
	{
		const auto found = mNodeMap.find(bone.nodeName);
		bone.nodeIndex = found != mNodeMap.end() ? found->second : -1;
	}
	if (mSkinnedVertices.empty())
	{
		return SkeletalModelLoadStatus::NoMesh;
	}
	return SkeletalModelLoadStatus::Loaded;
}

/**
 * @brief FBXファイルから先頭のアニメーションクリップを読み込む
 * @param fileName アニメーションを含むFBXファイル
 * @return ノード名別の移動、回転、拡縮キーを保持するクリップ
 */
AnimationClip SkeletalMesh::LoadAnimation(const std::string& fileName)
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
	clip.key = std::filesystem::path(fileName).stem().string();
	clip.name = animation->mName.length > 0
		? animation->mName.C_Str()
		: clip.key;
	clip.durationTicks = animation->mDuration;
	clip.ticksPerSecond = animation->mTicksPerSecond > 0.0 ? animation->mTicksPerSecond : 25.0;

	for (unsigned int channelIndex = 0; channelIndex < animation->mNumChannels; ++channelIndex)
	{
		const aiNodeAnim* source = animation->mChannels[channelIndex];
		AnimationClip::Channel channel;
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
	 * @param time サンプリング時刻（tick）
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
 * @param time サンプリング時刻（tick）
 * @param fallback キーがない場合の既定値
 * @return 補間済みのベクトル
 */
Vector3 SkeletalMesh::SampleVector(
	const std::vector<AnimationClip::VectorKey>& keys,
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
 * @param time サンプリング時刻（tick）
 * @param fallback キーがない場合の既定値
 * @return 正規化された補間済みクォータニオン
 */
Quaternion SkeletalMesh::SampleQuaternion(
	const std::vector<AnimationClip::QuaternionKey>& keys,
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
 * @brief 指定時刻における全ノードのローカルポーズを求める
 * @param clip サンプリングするクリップ。nullptrの場合はバインドポーズ
 * @param animationTime サンプリング時刻（tick）
 * @param localPose 計算結果の格納先
 *
 * チャンネルが存在しないノードには、FBXから読み込んだバインドポーズを使用する。
 * そのチャンネルに無い成分（拡大キーが無いなど）も、バインドポーズの成分で補う。
 */
void SkeletalMesh::SampleLocalPoseAtTicks(
	const AnimationClip* clip,
	double animationTime,
	std::vector<NodeTransform>& localPose
) const
{
	localPose.resize(mNodes.size());
	for (size_t nodeIndex = 0; nodeIndex < mNodes.size(); ++nodeIndex)
	{
		const Node& node = mNodes[nodeIndex];
		NodeTransform& transform = localPose[nodeIndex];
		const AnimationClip::Channel* channel = nullptr;
		if (clip)
		{
			const auto channelIt = clip->channels.find(node.name);
			if (channelIt != clip->channels.end())
			{
				channel = &channelIt->second;
			}
		}

		if (!channel)
		{
			// 他のクリップのポーズとブレンドする場合に備え、成分にもバインドポーズを入れておく。
			transform.scale = node.bindScale;
			transform.rotation = node.bindRotation;
			transform.translation = node.bindTranslation;
			transform.isBindPose = true;
			continue;
		}

		transform.scale = SampleVector(channel->scales, animationTime, node.bindScale);
		transform.rotation = SampleQuaternion(channel->rotations, animationTime, node.bindRotation);
		transform.translation = SampleVector(channel->positions, animationTime, node.bindTranslation);
		transform.isBindPose = false;
	}
}

/**
 * @brief 指定した秒数のポーズを読み取る
 * @details
 * - 秒数を、クリップに保存されているキーの時間単位（tick）へ直す
 * - 繰り返し再生の経過秒数なら先頭へ折り返し、クリップ内の時刻なら先頭から終端の範囲に収める
 * - 決まった時刻で各ノードのトランスフォームを読み取る
 * @param clip ポーズを読み取るクリップ。nullptr の場合はバインドポーズ
 * @param timeSeconds ポーズを読み取る時刻（秒）
 * @param localPose 読み取ったポーズの格納先
 * @param timeMode 時刻がクリップの範囲を外れた場合の扱い
 */
void SkeletalMesh::SampleLocalPose(
	const AnimationClip* clip,
	float timeSeconds,
	std::vector<NodeTransform>& localPose,
	PoseTimeMode timeMode
) const
{
	double animationTime = 0.0;
	if (clip && clip->IsValid())
	{
		const double ticks = static_cast<double>(timeSeconds) * clip->ticksPerSecond;
		if (timeMode == PoseTimeMode::Wrap)
		{
			animationTime = std::fmod(ticks, clip->durationTicks);
		}
		else
		{
			const float clipDurationSeconds = static_cast<float>(clip->GetDurationSeconds());
			if (timeSeconds >= clipDurationSeconds)
			{
				// 秒数を float にしたときに丸められても、終端の指定では元データの最後の tick を読む。
				animationTime = clip->durationTicks;
			}
			else
			{
				animationTime = std::clamp(ticks, 0.0, clip->durationTicks);
			}
		}
	}
	SampleLocalPoseAtTicks(clip, animationTime, localPose);
}

/**
 * @brief ローカルポーズから全ノードのボーン行列を計算する
 * @param localPose ノード番号順のローカルポーズ
 * @param nodeMatrices 計算結果の格納先
 *
 * ノードは親が子より前に並ぶため、先頭から順に親のボーン行列を掛ければ一度の走査で全ノードが求まる。
 */
void SkeletalMesh::BuildModelPose(
	const std::vector<NodeTransform>& localPose,
	std::vector<Matrix>& nodeMatrices
) const
{
	nodeMatrices.resize(mNodes.size(), Matrix::Identity);
	if (localPose.size() < mNodes.size())
	{
		return;
	}

	for (size_t nodeIndex = 0; nodeIndex < mNodes.size(); ++nodeIndex)
	{
		const Node& node = mNodes[nodeIndex];
		const NodeTransform& transform = localPose[nodeIndex];
		// 行ベクトルへ右から掛けるため、拡大→回転→移動の順に適用される並びで合成する。
		const Matrix local = transform.isBindPose
			? node.bindLocal
			: Matrix::CreateScale(transform.scale) *
				Matrix::CreateFromQuaternion(transform.rotation) *
				Matrix::CreateTranslation(transform.translation);

		nodeMatrices[nodeIndex] = node.parent >= 0
			? local * nodeMatrices[node.parent]
			: local;
	}
}

/**
 * @brief 指定時刻のCPUスキニング結果を生成する
 * @param clip サンプリングするクリップ。nullptrの場合はバインドポーズ
 * @param timeSeconds サンプリング時刻（秒）
 * @param output 描画用頂点の格納先
 */
void SkeletalMesh::BuildSkinnedVertices(
	const AnimationClip* clip,
	float timeSeconds,
	std::vector<Vertex3D>& output
) const
{
	std::vector<Matrix> nodeMatrices;
	std::vector<Matrix> boneMatrices;
	EvaluatePose(clip, timeSeconds, nodeMatrices);
	BuildBoneMatrices(nodeMatrices, boneMatrices);
	SkinVertices(boneMatrices, output);
}

void SkeletalMesh::EvaluatePose(
	const AnimationClip* clip,
	float timeSeconds,
	std::vector<Matrix>& nodeMatrices
) const
{
	std::vector<NodeTransform> localPose;
	SampleLocalPose(clip, timeSeconds, localPose);
	BuildModelPose(localPose, nodeMatrices);
}

void SkeletalMesh::TransformNodeSubtree(
	int nodeIndex,
	const Matrix& transform,
	std::vector<Matrix>& nodeMatrices
) const
{
	if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= mNodes.size() || nodeMatrices.size() < mNodes.size())
	{
		return;
	}

	// 子孫のボーン行列は「子のローカル行列 × … × 起点ノードの行列」で求めてあるため、
	// 起点ノードへ後から掛けた変換は、子孫へも同じ変換を後から掛ければそのまま伝わる。
	// 子孫は起点ノードの直後に連続して並んでいるので、その範囲だけを順に書き換える。
	const int subtreeEnd = mNodes[nodeIndex].subtreeEnd;
	for (int current = nodeIndex; current < subtreeEnd; ++current)
	{
		nodeMatrices[current] = nodeMatrices[current] * transform;
	}
}

int SkeletalMesh::FindNodeIndex(const std::string& nodeName) const
{
	const auto found = mNodeMap.find(nodeName);
	return found != mNodeMap.end() ? found->second : -1;
}

bool SkeletalMesh::HasUniqueNodeName(const std::string& nodeName) const
{
	// FindNodeIndex は同名ノードを1つ返すため、ボーンマッピングの検証ではモデル全体の出現数を確認する。
	return !nodeName.empty() && std::ranges::count(mNodes, nodeName, &Node::name) == 1;
}

bool SkeletalMesh::CollectNodeVertexPositions(
	const std::string& nodeName,
	float minimumWeight,
	std::vector<Vector3>& nodePositions
) const
{
	nodePositions.clear();
	const auto found = mBoneMap.find(nodeName);
	if (found == mBoneMap.end())
	{
		return false;
	}

	const unsigned int boneIndex = found->second;
	// オフセット行列はバインドポーズのメッシュ空間からボーン空間への変換なので、
	// 掛けた結果はアニメーションに左右されない、そのボーンに固定された位置になる。
	const Matrix& offset = mBones[boneIndex].offset;
	// 影響度0の枠はボーン番号が0のまま残っているため、0以下の指定でも影響度0の頂点を拾わないよう下限を設ける。
	const float requiredWeight = (std::max)(minimumWeight, MathUtility::ZeroEpsilon);
	for (const SkinnedVertex& vertex : mSkinnedVertices)
	{
		for (size_t influence = 0; influence < MaxBoneInfluences; ++influence)
		{
			if (vertex.boneIndices[influence] == boneIndex && vertex.boneWeights[influence] >= requiredWeight)
			{
				nodePositions.push_back(Vector3::Transform(vertex.bindVertex.position, offset));
				// 同じボーンは1頂点の影響の枠に1度しか入らないため、見つけたら同じ頂点を重ねて追加しないよう次の頂点へ進む。
				break;
			}
		}
	}
	return !nodePositions.empty();
}

int SkeletalMesh::GetParentNodeIndex(int nodeIndex) const
{
	if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= mNodes.size())
	{
		return -1;
	}
	return mNodes[nodeIndex].parent;
}

Matrix SkeletalMesh::GetBindNodeMatrix(int nodeIndex) const
{
	if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= mBindNodeMatrices.size())
	{
		return Matrix::Identity;
	}
	return mBindNodeMatrices[nodeIndex];
}

/**
 * @brief ボーン行列から各ボーンのスキニング行列を求める
 * @param nodeMatrices 全ノードのボーン行列
 * @param boneMatrices ボーン番号順のスキニング行列の格納先
 *
 * オフセット行列で頂点をバインドポーズのボーンから見た位置へ戻し、
 * 現在のノード行列で今のボーンの位置・向きへ置き直し、ルート逆行列でモデル空間の値にする。
 */
void SkeletalMesh::BuildBoneMatrices(
	const std::vector<Matrix>& nodeMatrices,
	std::vector<Matrix>& boneMatrices
) const
{
	// 対応するノードが見つからないボーンは、頂点を動かさないよう単位行列のままにする。
	// assignは容量が足りていれば再確保しないため、持ち回した配列なら毎フレームの確保が起きない。
	boneMatrices.assign(mBones.size(), Matrix::Identity);
	if (nodeMatrices.size() < mNodes.size())
	{
		return;
	}

	for (size_t boneIndex = 0; boneIndex < mBones.size(); ++boneIndex)
	{
		const int nodeIndex = mBones[boneIndex].nodeIndex;
		if (nodeIndex >= 0)
		{
			boneMatrices[boneIndex] =
				mBones[boneIndex].offset *
				nodeMatrices[nodeIndex] *
				mGlobalInverse;
		}
	}
}

/**
 * @brief スキニング行列からCPUスキニング結果を生成する
 * @param boneMatrices ボーン番号順のスキニング行列
 * @param output 描画用頂点の格納先
 *
 * 各頂点を、影響を受けるボーンのスキニング行列で変換し、ウェイト付きで足し合わせる。
 */
void SkeletalMesh::SkinVertices(
	const std::vector<Matrix>& boneMatrices,
	std::vector<Vertex3D>& output
) const
{
	if (boneMatrices.size() < mBones.size())
	{
		return;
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
		const DirectX::XMVECTOR bindPosition = DirectX::XMLoadFloat3(&source.bindVertex.position);
		const DirectX::XMVECTOR bindNormal = DirectX::XMLoadFloat3(&source.bindVertex.normal);
		const float* weights = source.boneWeights.data();
		const unsigned int* indices = source.boneIndices.data();
		DirectX::XMVECTOR position = DirectX::XMVectorZero();
		DirectX::XMVECTOR normal = DirectX::XMVectorZero();

		for (size_t influence = 0; influence < MaxBoneInfluences; ++influence)
		{
			const float weight = weights[influence];
			if (weight <= 0.0f) continue;
			const DirectX::XMMATRIX boneMatrix = DirectX::XMLoadFloat4x4(&matrices[indices[influence]]);
			const DirectX::XMVECTOR weightVector = DirectX::XMVectorReplicate(weight);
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
