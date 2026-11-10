#pragma once

#include "Mesh.h"
#include "Texture.h"
#include <assimp/scene.h>
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief	スケルタルモデルを管理するクラス
 */
class SkeletalMesh : public Mesh
{
public:
	static constexpr size_t MaxBoneInfluences = 4;	///<1頂点が影響を受けられるボーン数の最大

	/**
	 * @brief バインドポーズの頂点とボーン影響情報
	 */
	struct SkinnedVertex
	{
		Vertex3D bindVertex{};										///< バインドポーズ時の頂点情報
		std::array<unsigned int, MaxBoneInfluences> boneIndices{};	///< 影響を与えるボーン番号
		std::array<float, MaxBoneInfluences> boneWeights{};			///< 各ボーンの影響度
	};

	/** @brief 平行移動または拡縮のアニメーションキー */
	struct VectorKey
	{
		double time = 0.0;	///< キー時刻（tick）
		DirectX::SimpleMath::Vector3 value = DirectX::SimpleMath::Vector3::Zero;	///< キー値
	};

	/** @brief 回転のアニメーションキー */
	struct QuaternionKey
	{
		double time = 0.0;	///< キー時刻（tick）
		DirectX::SimpleMath::Quaternion value = DirectX::SimpleMath::Quaternion::Identity;	///< 回転値
	};

	/** @brief 1ノード分のアニメーションチャンネル */
	struct AnimationChannel
	{
		std::vector<VectorKey> positions;
		std::vector<QuaternionKey> rotations;
		std::vector<VectorKey> scales;
	};

	/** @brief FBXから読み込んだ1つのアニメーションクリップ */
	struct AnimationClip
	{
		std::string name;	///< クリップ名
		double durationTicks = 0.0;	///< クリップの長さ（tick）
		double ticksPerSecond = 25.0;	///< 1秒当たりのtick数
		std::unordered_map<std::string, AnimationChannel> channels;	///< ノード名別チャンネル

		/** @return 再生可能なデータを保持している場合はtrue */
		bool IsValid() const { return durationTicks > 0.0 && !channels.empty(); }
	};

	/**
	 * @brief スケルタルモデルをファイルから読み込む
	 * @param fileName モデルファイルのパス
	 * @param textureDirectory 外部テクスチャを検索するディレクトリ
	 * @return 読み込みに成功した場合はtrue
	 */
	bool Load(const std::string& fileName, const std::string& textureDirectory);

	/**
	 * @brief ファイル内の先頭アニメーションを読み込む
	 * @param fileName アニメーションを含むモデルファイルのパス
	 * @return 読み込んだアニメーションクリップ
	 */
	static AnimationClip LoadAnimation(const std::string& fileName);

	/**
	 * @brief 指定時刻の姿勢をCPUスキニングして描画用頂点を生成する
	 * @param clip 使用するクリップ。nullptrの場合はバインドポーズ
	 * @param timeSeconds 再生時刻（秒）
	 * @param output 計算結果を格納する頂点配列
	 */
	void BuildSkinnedVertices(
		const AnimationClip* clip,
		float timeSeconds,
		std::vector<Vertex3D>& output
	) const;

	/** @return サブメッシュ情報 */
	const std::vector<Subset>& GetSubsets() const { return mSubsets; }
	/** @return マテリアル情報 */
	const std::vector<MaterialData>& GetMaterials() const { return mMaterials; }
	/** @return マテリアル別テクスチャ */
	const std::vector<std::shared_ptr<Texture::TextureType>>& GetTextures() const { return mTextures; }

private:
	/** @brief スキニングに使用するボーン情報 */
	struct Bone
	{
		std::string nodeName;
		DirectX::SimpleMath::Matrix offset = DirectX::SimpleMath::Matrix::Identity;
		int nodeIndex = -1;
	};

	/** @brief モデルのノード階層情報 */
	struct Node
	{
		std::string name;
		DirectX::SimpleMath::Matrix bindLocal = DirectX::SimpleMath::Matrix::Identity;
		DirectX::SimpleMath::Vector3 bindScale;
		DirectX::SimpleMath::Quaternion bindRotation;
		DirectX::SimpleMath::Vector3 bindTranslation;
		int parent = -1;
		std::vector<int> children;
	};

	/** @brief Assimp行列をSimpleMath行列へ変換する */
	static DirectX::SimpleMath::Matrix ConvertMatrix(const aiMatrix4x4& matrix);
	/** @brief ベクトルキー間を線形補間する */
	static DirectX::SimpleMath::Vector3 SampleVector(
		const std::vector<VectorKey>& keys,
		double time,
		const DirectX::SimpleMath::Vector3& fallback
	);
	/** @brief 回転キー間を球面線形補間する */
	static DirectX::SimpleMath::Quaternion SampleQuaternion(
		const std::vector<QuaternionKey>& keys,
		double time,
		const DirectX::SimpleMath::Quaternion& fallback
	);

	/** @brief Assimpノード階層を再帰的に内部形式へ変換する */
	int AddNodeRecursive(const aiNode* source, int parent);
	/** @brief 各メッシュを所有するノード名を収集する */
	void MapMeshNodes(const aiNode* node, std::vector<std::string>& meshNodeNames) const;
	/** @brief 頂点へボーン影響を追加する */
	void AddWeight(SkinnedVertex& vertex, unsigned int boneIndex, float weight);
	/** @brief 指定姿勢における全ノードのグローバル行列を計算する */
	void EvaluateNodeMatrices(
		const AnimationClip* clip,
		double animationTime,
		std::vector<DirectX::SimpleMath::Matrix>& globalMatrices
	) const;

	std::vector<SkinnedVertex> mSkinnedVertices;
	std::vector<Subset> mSubsets;
	std::vector<MaterialData> mMaterials;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
	std::vector<Bone> mBones;
	std::unordered_map<std::string, unsigned int> mBoneMap;
	std::vector<Node> mNodes;
	std::unordered_map<std::string, int> mNodeMap;
	DirectX::SimpleMath::Matrix mGlobalInverse = DirectX::SimpleMath::Matrix::Identity;
};
