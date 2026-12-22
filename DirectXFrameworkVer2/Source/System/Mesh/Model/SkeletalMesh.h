#pragma once

#include "AnimationClip.h"
#include "Mesh.h"
#include "Texture.h"
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// 読み込み処理の引数にだけ使うため、Assimpのヘッダーを利用側へ広げないよう前方宣言に留める。
struct aiNode;
struct HumanoidRigAsset;
class ResourceManager;

/** @brief スケルタルモデルの設定と読み込み結果を調べるため、未選択・成功・失敗原因を区別する */
enum class SkeletalModelLoadStatus
{
	NotSelected, ///< モデルを選択していない
	Loaded, ///< 描画用のメッシュを読み込めた
	KeyNotFound, ///< モデルの一覧に指定されたキーが無い
	ParseFailed, ///< ファイルからモデルの構造を読み取れなかった
	NoMesh, ///< ファイルを解析できたが、描画用のメッシュが無い
};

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

	/**
	 * @brief 親ノードから見たノードのローカルトランスフォーム（スケール・回転・移動）
	 *
	 * 行列のままでは回転を正しくブレンドできないため、複数のクリップのポーズを合成できるよう成分ごとに分けて持つ。
	 */
	struct NodeTransform
	{
		DirectX::SimpleMath::Vector3 scale = DirectX::SimpleMath::Vector3::One;
		DirectX::SimpleMath::Quaternion rotation = DirectX::SimpleMath::Quaternion::Identity;
		DirectX::SimpleMath::Vector3 translation = DirectX::SimpleMath::Vector3::Zero;
		/// どのクリップのキーも持たずバインドポーズのままか。trueの間は読み込んだ行列をそのまま使い、
		/// 成分への分解と再合成による誤差や、成分で表せない歪みの欠落を避ける
		bool isBindPose = true;
	};

	/**
	 * @brief スケルタルモデルをファイルから読み込む
	 * @param fileName モデルファイルのパス
	 * @param textureDirectory 外部テクスチャを検索するディレクトリ
	 * @return 読み込みに成功した場合はtrue
	 */
	bool Load(const std::string& fileName, const std::string& textureDirectory);

	/**
	 * @brief ファイルからスケルタルモデルを読み込み、解析失敗とメッシュの欠落を区別する
	 * @param fileName モデルファイルのパス
	 * @param textureDirectory 外部テクスチャを検索するディレクトリ
	 * @return 読み込み結果。キーの解決と選択状態は呼び出し側で扱う
	 */
	SkeletalModelLoadStatus LoadWithStatus(const std::string& fileName, const std::string& textureDirectory);

	/**
	 * @brief ファイル内の先頭アニメーションを読み込む
	 *
	 * モデルと同じ座標系の変換をかけないとポーズが合わないため、モデルの読み込みと同じ設定で読み込む。
	 * @param fileName アニメーションを含むモデルファイルのパス
	 * @return 読み込んだアニメーションクリップ
	 */
	static AnimationClip LoadAnimation(const std::string& fileName);

	/**
	 * @brief 指定時刻のポーズをCPUスキニングして描画用頂点を生成する
	 *
	 * 作業用の配列を毎回確保するため、毎フレームの更新ではEvaluatePose・BuildBoneMatrices・SkinVerticesを使う。
	 * @param clip 使用するクリップ。nullptrの場合はバインドポーズ
	 * @param timeSeconds 再生時刻（秒）
	 * @param output 計算結果を格納する頂点配列
	 */
	void BuildSkinnedVertices(
		const AnimationClip* clip,
		float timeSeconds,
		std::vector<Vertex3D>& output
	) const;

	enum class PoseTimeMode
	{
		Wrap,	///< 経過秒数を繰り返し再生の時刻として扱う
		Clamp,	///< クリップ内の秒数として扱い、終端を含めてポーズを読めるようにする
	};

	/**
	 * @brief 指定時刻の全ノードのローカルポーズを求める
	 *
	 * 複数のクリップをブレンドする場合は、クリップごとにこのポーズを求めて合成してからBuildModelPoseへ渡す。
	 * @param clip 使用するクリップ。nullptrの場合はバインドポーズ
	 * @param timeSeconds ポーズを読み取る時刻（秒）
	 * @param localPose ノード番号順のローカルポーズの格納先。呼び出し側で持ち回すと毎フレームの確保を避けられる
	 * @param timeMode クリップの長さで折り返すか、終端を含むクリップ内の時刻として扱うか
	 */
	void SampleLocalPose(
		const AnimationClip* clip,
		float timeSeconds,
		std::vector<NodeTransform>& localPose,
		PoseTimeMode timeMode = PoseTimeMode::Wrap
	) const;

	/**
	 * @brief ローカルポーズを親から順に掛け合わせ、全ノードのボーン行列を求める
	 * @param localPose SampleLocalPoseで求め、必要に応じて合成したローカルポーズ
	 * @param nodeMatrices ノード番号順のボーン行列の格納先。値はノード空間からモデルのルート空間への変換
	 */
	void BuildModelPose(
		const std::vector<NodeTransform>& localPose,
		std::vector<DirectX::SimpleMath::Matrix>& nodeMatrices
	) const;

	/**
	 * @brief 指定時刻の全ノードのボーン行列を求める
	 *
	 * 1つのクリップだけを再生する場合に、SampleLocalPoseとBuildModelPoseをまとめて行う。
	 * 作業用の配列を毎回確保するため、毎フレームの更新では2つを個別に呼ぶ。
	 * @param clip 使用するクリップ。nullptrの場合はバインドポーズ
	 * @param timeSeconds 再生時刻（秒）
	 * @param nodeMatrices ノード番号順のボーン行列の格納先。値はノード空間からモデルのルート空間への変換
	 */
	void EvaluatePose(
		const AnimationClip* clip,
		float timeSeconds,
		std::vector<DirectX::SimpleMath::Matrix>& nodeMatrices
	) const;

	/**
	 * @brief ボーン行列から、各ボーンが頂点を動かすためのスキニング行列を求める
	 * @param nodeMatrices EvaluatePoseで求め、必要に応じて書き換えたボーン行列
	 * @param boneMatrices ボーン番号順のスキニング行列の格納先。呼び出し側で持ち回すと毎フレームの確保を避けられる
	 */
	void BuildBoneMatrices(
		const std::vector<DirectX::SimpleMath::Matrix>& nodeMatrices,
		std::vector<DirectX::SimpleMath::Matrix>& boneMatrices
	) const;

	/**
	 * @brief スキニング行列を使ってCPUスキニングし、描画用頂点を生成する
	 * @param boneMatrices BuildBoneMatricesで求めたスキニング行列
	 * @param output 計算結果を格納する頂点配列
	 */
	void SkinVertices(
		const std::vector<DirectX::SimpleMath::Matrix>& boneMatrices,
		std::vector<Vertex3D>& output
	) const;

	/**
	 * @brief ノードとその子孫全体へ、ルート空間での変換を後から掛ける
	 *
	 * 首を回したときに頭や頭へ付いたパーツも一緒に動くよう、子孫にも同じ変換を掛ける。
	 * @param nodeIndex 変換の起点となるノード番号
	 * @param transform ルート空間で掛ける変換行列
	 * @param nodeMatrices 書き換えるボーン行列
	 */
	void TransformNodeSubtree(
		int nodeIndex,
		const DirectX::SimpleMath::Matrix& transform,
		std::vector<DirectX::SimpleMath::Matrix>& nodeMatrices
	) const;

	/**
	 * @brief ノード名からノード番号を探す
	 * @param nodeName 探すノード名
	 * @return ノード番号。見つからない場合は-1
	 */
	int FindNodeIndex(const std::string& nodeName) const;
	/** @return 指定した名前が空でなく、モデル内のノードを1つに特定できる場合は true */
	bool HasUniqueNodeName(const std::string& nodeName) const;
	/** @return モデルと一緒に公開されたボーンマッピングと読み込み結果 */
	std::shared_ptr<const HumanoidRigAsset> GetHumanoidRigAsset() const { return mHumanoidRigAsset.load(); }
	/**
	 * @brief モデルが共有するボーンマッピングと読み込み結果を差し替える
	 * @param asset 公開する読み取り専用のボーンマッピングと読み込み結果
	 */
	void SetHumanoidRigAsset(std::shared_ptr<const HumanoidRigAsset> asset) { mHumanoidRigAsset.store(std::move(asset)); }

	/**
	 * @brief 指定ノードのボーンが主に動かす頂点を、バインドポーズからノード空間の位置へ変換して集める
	 *
	 * 手に持った鉈のように1つのボーンへ固定された部位の形を、アニメーション中のボーン行列だけから復元するために使う。
	 * 集めた位置へボーン行列・GetGlobalInverse・描画のワールド行列の順に掛けると、スキニング結果と同じ位置になる。
	 * @param nodeName ボーンとして頂点を動かすノードの名前
	 * @param minimumWeight 頂点を含めるのに必要なそのボーンの影響度。他の部位との境目で一部だけ動かされる頂点を除く
	 * @param nodePositions ノード空間での頂点位置の格納先。既存の内容は消す
	 * @return ボーンが見つかり、1つ以上の頂点を集められた場合はtrue
	 */
	bool CollectNodeVertexPositions(
		const std::string& nodeName,
		float minimumWeight,
		std::vector<DirectX::SimpleMath::Vector3>& nodePositions
	) const;

	/** @return 0以上GetNodeCount()未満の番号に対応する元のノード名 */
	const std::string& GetNodeName(int nodeIndex) const { return mNodes.at(nodeIndex).name; }
	/** @return ノード数 */
	int GetNodeCount() const { return static_cast<int>(mNodes.size()); }
	/** @return 親ノードの番号。ルートまたは範囲外の番号では-1 */
	int GetParentNodeIndex(int nodeIndex) const;
	/** @return バインドポーズでのノードのボーン行列。範囲外の番号では単位行列 */
	DirectX::SimpleMath::Matrix GetBindNodeMatrix(int nodeIndex) const;
	/** @return ボーン行列のルート空間から、描画で使うモデル空間への変換行列 */
	const DirectX::SimpleMath::Matrix& GetGlobalInverse() const { return mGlobalInverse; }

	/** @return サブメッシュ情報 */
	const std::vector<Subset>& GetSubsets() const { return mSubsets; }
	/** @return マテリアル情報 */
	const std::vector<MaterialData>& GetMaterials() const { return mMaterials; }
	/** @return マテリアル別テクスチャ */
	const std::vector<std::shared_ptr<Texture::TextureType>>& GetTextures() const { return mTextures; }

private:
	std::atomic<std::shared_ptr<const HumanoidRigAsset>> mHumanoidRigAsset{};	///< モデルが共有する読み取り専用のボーンマッピングと読み込み結果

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
		int subtreeEnd = 0;	///< 自分と子孫が並ぶ番号の範囲の終わり（この番号は含まない）。行きがけ順に登録するため子孫は連続する
	};

	/** @brief ベクトルキー間を線形補間する */
	static DirectX::SimpleMath::Vector3 SampleVector(
		const std::vector<AnimationClip::VectorKey>& keys,
		double time,
		const DirectX::SimpleMath::Vector3& fallback
	);
	/** @brief 回転キー間を球面線形補間する */
	static DirectX::SimpleMath::Quaternion SampleQuaternion(
		const std::vector<AnimationClip::QuaternionKey>& keys,
		double time,
		const DirectX::SimpleMath::Quaternion& fallback
	);

	/** @brief Assimpノード階層を再帰的に内部形式へ変換する */
	int AddNodeRecursive(const aiNode* source, int parent);
	/** @brief 頂点へボーン影響を追加する */
	void AddWeight(SkinnedVertex& vertex, unsigned int boneIndex, float weight);
	/** @brief tick単位の時刻で全ノードのローカルポーズを求める */
	void SampleLocalPoseAtTicks(
		const AnimationClip* clip,
		double animationTime,
		std::vector<NodeTransform>& localPose
	) const;

	std::vector<SkinnedVertex> mSkinnedVertices;
	std::vector<Subset> mSubsets;
	std::vector<MaterialData> mMaterials;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
	std::vector<Bone> mBones;
	std::unordered_map<std::string, unsigned int> mBoneMap;
	std::vector<Node> mNodes;
	std::unordered_map<std::string, int> mNodeMap;
	std::vector<DirectX::SimpleMath::Matrix> mBindNodeMatrices;	///< 首などの向きの基準にするバインドポーズのボーン行列
	DirectX::SimpleMath::Matrix mGlobalInverse = DirectX::SimpleMath::Matrix::Identity;
};
