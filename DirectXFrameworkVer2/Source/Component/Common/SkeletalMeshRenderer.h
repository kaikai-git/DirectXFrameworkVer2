#pragma once

#include "AnimationEventEditor.h"
#include "Component.h"
#include "IndexBuffer.h"
#include "Material.h"
#include "Shader.h"
#include "SkeletalMesh.h"
#include "System/Animation/HumanoidRig.h"
#include "VertexBuffer.h"
#include "IShadowCaster.h"
#include "Physics/Physics.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct AnimationEventInfo;
struct AnimationPoseSource;
class Animator;
class Transform;

/**
 * @brief ボーンのトランスフォームからスケルタルメッシュの頂点を変形し、描画するコンポーネント
 *
 * CPU上でスキニングした頂点を動的頂点バッファへ転送し、
 * 既存のモデル用シェーダーを使用して描画する。
 */
class SkeletalMeshRenderer : public Component, public IShadowCaster
{
	DECLARE_COMPONENT(SkeletalMeshRenderer)

public:
	/**
	 * @brief 描画の設定を登録し、指定されたスケルタルモデルを準備する
	 * @param owner 所有するゲームオブジェクト
	 * @param updateOrder 更新順序
	 * @param modelKey AssetRegistryへ登録されたモデルキー
	 */
	SkeletalMeshRenderer(
		GameObject* owner,
		int updateOrder = 0,
		const std::string& modelKey = {}
	);

	/**
	 * @brief このモデルのポーズ入力を同じ GameObject の Animator に渡す
	 * @param animator モデルのポーズを計算する Animator
	 */
	void ConnectAnimator(Animator& animator);
	/**
	 * @brief 指定された Animator がこの Renderer のモデルと配置を使っているかを調べる
	 * @param animator ポーズの計算元
	 * @return このモデルの入力に接続されていれば true
	 */
	bool IsPoseSourceOf(const Animator& animator) const;
	void UpdateRuntime() override;
	void UpdateEditor(float deltaTime) override;
	void LateUpdateRuntime(float deltaTime) override;
	void LateUpdateEditor(float deltaTime) override;
	/**
	 * @brief プレビューで通過した PlaySE の音を試聴する
	 * @param events プレビューの更新で通過したイベント
	 */
	void PreviewPlaybackEvents(const std::vector<AnimationEventInfo>& events);
	/** @return イベント編集画面でプレビューを再生中なら true */
	bool IsPreviewPlaying() const { return mAnimationEventEditor.IsPreviewPlaying(); }
	void Draw(Renderer* renderer) override;
	/** @brief 影と本体は同じフレームのスキニング結果を共有する */
	void DrawShadow(ShadowRenderer& shadowRenderer) override;
	void DebugComponent() override;
	nlohmann::json SaveComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;

	/** @brief 描画するスケルタルモデルをモデルキーで変更する */
	void SetModel(const std::string& modelKey);
	/** @brief このモデルの照明の下限を指定する。0で通常の照明に戻す */
	void SetMinimumLighting(float value) { mMinimumLighting = value; }
	/** @return 描画中のスケルタルモデル。モデルが未設定または読み込みに失敗した場合はnullptr */
	const SkeletalMesh* GetMesh() const { return mMesh.get(); }
	/** @return Inspector に表示する、現在のモデルキーの読み込み結果 */
	SkeletalModelLoadStatus GetModelLoadStatus() const { return mModelLoadStatus; }

	/**
	 * @brief 最後に頂点へ反映したポーズの面のうち、レイが最初に当たる面までの距離を求める
	 * @param ray 判定するワールド空間のレイ
	 * @param outDistance レイの始点から最初に当たった面までの距離
	 * @return 描画している面に当たった場合はtrue。モデルが無いか描画できる状態に無ければfalse
	 */
	bool RaycastMesh(const Physics::Ray& ray, float& outDistance);

	/**
	 * @brief Transformを動かさずにモデルだけをずらす配置行列を設定する
	 *
	 * 視点に合わせて体の位置・縮尺・ひねりを変えるなど、当たり判定やカメラの基準になるTransformとは別に
	 * 見た目だけを動かすために使う。通常描画・影描画・視線制御のすべてで同じ行列が使われる。
	 * 保存はされないため、必要な間は設定元のComponentが毎フレーム更新する。
	 * @param matrix ModelRotationOffsetで正面を補正した後のモデル空間から、Transformの空間への行列
	 */
	void SetLocalRenderMatrix(const DirectX::SimpleMath::Matrix& matrix);

private:
	/** @brief 最終ポーズが前回の転送から変わった場合だけ、描画用頂点を更新する */
	void UpdateSkinIfNeeded();
	/** @brief モデルの接続を保ち、Inspector で選択されたモデルを適用する */
	void UpdateModel();
	/** @return このモデルのポーズを求める Animator。接続がなければ nullptr */
	const Animator* FindPoseAnimator() const;
	/** @brief 正面補正と配置を、次のポーズ計算の入力として渡す */
	void UpdatePoseCorrection();
	/** @brief Animator が無効な場合にも、影と本体で同じ配置を使うために記録する */
	void CaptureRenderWorld();

	/**
	 * @brief 現在のクリップのイベント編集欄を表示する
	 * @param animator 編集中のクリップと再生位置を管理する Animator
	 */
	void DrawAnimationEventEditor(Animator& animator);
	/** @brief モデルに対応するボーンの役割を Inspector で編集し、保存する */
	void DrawHumanoidRigEditor();

	/**
	 * @brief 通常描画・影描画・視線制御で共有するワールド行列を取得する
	 * @return モデル回転補正と配置行列を含むワールド行列、またはTransformがない場合の単位行列
	 */
	DirectX::SimpleMath::Matrix GetRenderWorldMatrix();

	std::shared_ptr<SkeletalMesh> mMesh;	///< 描画用の頂点とモデルのアセット
	std::shared_ptr<AnimationPoseSource> mPoseSource;	///< Animator に渡すモデルと配置の入力
	bool mNeedsSkinUpload = false;	///< Animator が付け直され、同じ番号でも別のポーズになり得る場合に立てる
	std::uint64_t mUploadedPoseSerial = 0;	///< 頂点バッファに反映したポーズの通し番号。0 は初期ポーズ
	DirectX::SimpleMath::Matrix mRenderWorld = DirectX::SimpleMath::Matrix::Identity;	///< LateUpdateで確定した描画の配置
	std::vector<Vertex3D> mSkinnedVertices;	///< ポーズから変形した描画用頂点
	std::vector<DirectX::SimpleMath::Matrix> mBoneMatrices;	///< スキニング行列。毎回の確保を避けるため保持する

	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	std::vector<std::unique_ptr<Material>> mMaterials;
	std::vector<Subset> mSubsets;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
	Shader mShader;

	std::string mCurrentModelKey;
	SkeletalModelLoadStatus mModelLoadStatus = SkeletalModelLoadStatus::NotSelected;
	std::optional<std::string> mPendingModelKey;	///< 描画中に変更されたモデルのキー。次回更新で適用する
	std::shared_ptr<const HumanoidRigAsset> mRigEditSource;	///< Inspector が編集を始めた時点の共有データ
	std::optional<HumanoidRig> mRigDraft;	///< 保存するまでこの Inspector だけが持つ編集内容
	bool mRigSaveFailed = false;	///< 編集中のボーンマッピングをファイルに保存できなかった場合は true
	AnimationEventEditor mAnimationEventEditor;	//Inspectorで現在のクリップのイベントを編集するGUI。選択状態だけを持ち、保存しない
	DirectX::SimpleMath::Vector3 mModelRotationOffset = DirectX::SimpleMath::Vector3::Zero;	//モデル固有の正面方向を補正する描画時回転
	DirectX::SimpleMath::Matrix mLocalRenderMatrix = DirectX::SimpleMath::Matrix::Identity;	//正面補正の後、Transformの前に掛けるモデルだけの配置。SetLocalRenderMatrixで外部から指定し、保存しない
	std::string mShadowOnlyMaterial;	//通常描画では描かず、影だけを落とすマテリアル名。一人称の視点が入り込む頭部などに使う。空なら全部位を描く
	// 既存のシーンでも影を使えるよう既定は有効にし、不要なObjectだけ個別に除外する。
	bool mCastShadow = true;
	float mMinimumLighting = 0.0f;	///< このモデルだけに適用する最低照度。シーンには保存しない
};
