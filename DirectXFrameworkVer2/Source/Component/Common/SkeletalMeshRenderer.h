#pragma once

#include "PoseRecord.h"
#include "Animation/AnimationIKSettings.h"
#include "AnimationEventEditor.h"
#include "Component.h"
#include "IndexBuffer.h"
#include "Material.h"
#include "Shader.h"
#include "SkeletalMesh.h"
#include "VertexBuffer.h"
#include "IShadowCaster.h"
#include <memory>
#include <string>
#include <vector>

struct AnimationClip;
class Animator;
class Transform;

/**
 * @brief 骨の姿勢からスケルタルメッシュの頂点を変形し、描画するコンポーネント
 *
 * CPU上でスキニングした頂点を動的頂点バッファへ転送し、
 * 既存のモデル用シェーダーを使用して描画する。
 */
class SkeletalMeshRenderer : public Component, public IShadowCaster
{
	DECLARE_COMPONENT(SkeletalMeshRenderer)

public:
	using LookAtSettings = ::LookAtSettings;
	using LimbIKSettings = ::LimbIKSettings;

	/**
	 * @brief コンストラクタ
	 * @param owner 所有するゲームオブジェクト
	 * @param updateOrder 更新順序
	 * @param modelKey AssetRegistryへ登録されたモデルキー
	 * @param animationKey AssetRegistryへ登録されたアニメーションキー
	 */
	SkeletalMeshRenderer(
		GameObject* owner,
		int updateOrder = 0,
		const std::string& modelKey = "Default",
		const std::string& animationKey = ""
	);

	/**
	 * @brief 再生位置が途切れたことを武器の当たり判定用に記録する
	 * @param updateSkin true なら次の描画で骨の姿勢も計算し直す
	 */
	void InvalidateAnimationPose(bool updateSkin);
	/** @brief 次の描画で現在の再生位置に合わせて骨と頂点を更新する */
	void RequestSkinUpdate() { mIsSkinDirty = true; }
	/**
	 * @brief プレビューの再生位置を次の描画に反映し、通過した PlaySE の音を試聴する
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
	/**
	 * @brief 再生するアニメーションをモデルキーで変更する。補間せずに切り替え、先頭から再生する
	 * @param animationKey 再生するクリップの登録名
	 * @param speed このクリップだけに掛ける再生速度の倍率。Playback Speedと掛け合わせる
	 */
	void SetAnimation(const std::string& animationKey, float speed = 1.0f);
	/**
	 * @brief モーションを切り替え、直前の姿勢から短時間でつなぐ
	 *
	 * 切り替え前のモーションも補間が終わるまで、それぞれの再生速度のまま再生を続け、ボーンごとの姿勢を混ぜる。
	 * 補間中に再度切り替えた場合も、その時点の混ざった姿勢から次のモーションへつなぐ。
	 * @param animationKey 次に再生するクリップの登録名
	 * @param duration 補間する秒数。0以下の場合はSetAnimationと同じく即座に切り替える
	 * @param speed 次のクリップだけに掛ける再生速度の倍率。Playback Speedと掛け合わせる
	 */
	void BlendToAnimation(const std::string& animationKey, float duration, float speed = 1.0f);
	/**
	 * @brief 現在のクリップだけの再生速度の倍率を変える
	 *
	 * 歩きと走りで足運びの速さを別々に合わせるために使う。全クリップに共通の倍率はPlayback Speedで設定する。
	 * @param speed 再生速度の倍率。0未満は0として扱う
	 */
	void SetAnimationSpeed(float speed);
	/**
	 * @brief 足運びや姿勢遷移を外部の進行量に同期させる
	 * @param phase 現在のクリップの先頭を0、終端を1とする進行率
	 */
	void SetAnimationPhase(float phase);
	/**
	 * @brief 登録名からアニメーションクリップを取得する
	 * @param animationKey AssetRegistryへ登録されたアニメーションキー
	 * @return 共有済みのクリップ。見つからない場合はnullptr
	 */
	std::shared_ptr<const AnimationClip> LoadAnimationClip(const std::string& animationKey) const;
	/** @return Animator の全クリップ共通の再生倍率。Animator がない場合や無効な場合は 0 */
	float GetPlaybackSpeed() const;
	/** @return 再生中のクリップ。Animator がない場合や無効・停止・未選択の場合は nullptr */
	const AnimationClip* GetPlayingClip() const;
	/** @return 最後に描画用に計算した骨の姿勢に対応する、再生時刻とモデルの配置の記録 */
	const PoseRecord& GetPoseRecord() const { return mPoseRecord; }
	/** @brief 直前にスキニングした姿勢と、その時点の配置から骨のワールド行列を返す
	 * @param nodeName 読み取る骨の名前
	 * @param nodeToWorld 記録時点のワールド行列の格納先
	 * @return 評価済みの骨がある場合はtrue
	 */
	bool TryGetPosedNodeWorldMatrix(const std::string& nodeName, DirectX::SimpleMath::Matrix& nodeToWorld) const;

	/**
	 * @brief 攻撃などの単発モーションが終端で再開しないよう再生方式を設定する
	 *
	 * 現在のクリップと以降に切り替えるクリップに適用される。補間で消えていくクリップの再生方式は変わらない。
	 */
	void SetLoop(bool loop);
	/** @brief アニメーション再生を開始する */
	void Play() { SetPlaying(true); }
	/** @brief アニメーション再生を一時停止する */
	void Pause() { SetPlaying(false); }
	/** @brief 現在のクリップの再生時刻を取得する。ループ再生ではクリップの長さで先頭へ折り返した値になる @return 再生時刻（秒） */
	float GetAnimationTime() const;

	/**
	 * @brief 次のスキニングで、アニメーションの姿勢に加えて首と頭を指定位置へ向ける
	 *
	 * 指定はUpdateRuntime後の最初の描画前のスキニングで1度だけ使われる。向け続ける間は毎フレーム呼び、
	 * 呼ばれなくなればアニメーション本来の向きに戻る。
	 * @param targetPosition 見る位置（ワールド座標）
	 * @param weight アニメーション本来の向きから目標の向きへの補間率（0～1）
	 * @param settings 回すボーンと可動範囲
	 */
	void SetLookAt(const DirectX::SimpleMath::Vector3& targetPosition, float weight, const LookAtSettings& settings);

	/**
	 * @brief 次のスキニングで、アニメーションの腕を曲げ直して手首を指定量だけずらす
	 *
	 * 指定はSetLookAtと同じく、UpdateRuntime後の最初の描画前のスキニングで1度だけ使われる。合わせ続ける間は毎フレーム呼び、
	 * 呼ばれなくなればアニメーションの腕に戻る。
	 * 肘はアニメーションと同じ側へ曲げ、手首から先はアニメーションでのワールドの向きに戻すため、掌の向きは変わらない。
	 * 首の向きはIKの後で求めるため、腕を動かしても視線の指定は保たれる。
	 * @param wristOffset アニメーションの手首の位置からずらす量（ワールド空間）
	 * @param weight ずらす量に掛ける割合（0～1）。0ではアニメーションのまま
	 * @param settings 回す骨と、腕を伸ばしてよい割合
	 */
	void SetLimbIK(const DirectX::SimpleMath::Vector3& wristOffset, float weight, const LimbIKSettings& settings);

	/**
	 * @brief 直前のスキニングで求めた姿勢から、ノードのワールド座標と正面方向を取得する
	 *
	 * 腕のIKと視線制御を掛けた後の姿勢なので、AIの視覚のように見た目の顔の向きや手の位置と合わせたい処理に使う。
	 * 姿勢は描画直前のスキニングで更新されるため、Update中に呼ぶと前のフレームで描画した姿勢になる。
	 * ワールド空間へは現在のTransformで変換するため、描画後に移動・回転した分は遅れずに反映される。
	 * 正面方向は、視線制御と同じくバインドポーズでノードが体の正面を向いていたものとして求める。
	 * @param nodeName ノード名
	 * @param position ワールド座標の格納先
	 * @param forward 正面方向の単位ベクトルの格納先（ワールド空間）
	 * @return まだ一度もスキニングしていない、またはノードが見つからない場合はfalse
	 */
	bool TryGetNodeWorldPose(const std::string& nodeName, DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Vector3& forward);

	/**
	 * @brief 直前のスキニングで求めた姿勢から、ノード空間をワールド空間へ移す行列を取得する
	 *
	 * SkeletalMesh::CollectNodeVertexPositionsで集めたノード空間の位置へ掛けると、描画中の頂点と同じワールド座標になる。
	 * 姿勢の更新時期とTransformの扱いはTryGetNodeWorldPoseと同じで、遅れるのはアニメーションの1フレーム分だけになる。
	 * @param nodeName ノード名
	 * @param nodeToWorld ノード空間からワールド空間への変換行列の格納先
	 * @return まだ一度もスキニングしていない、またはノードが見つからない場合はfalse
	 */
	bool TryGetNodeWorldMatrix(const std::string& nodeName, DirectX::SimpleMath::Matrix& nodeToWorld);

	/** @return 描画中のスケルタルモデル。モデルが未設定または読み込みに失敗した場合はnullptr */
	const SkeletalMesh* GetMesh() const { return mMesh.get(); }

	/**
	 * @brief Transformを動かさずにモデルだけをずらす配置行列を設定する
	 *
	 * 視点に合わせて体の位置・縮尺・ひねりを変えるなど、当たり判定やカメラの基準になるTransformとは別に
	 * 見た目だけを動かすために使う。通常描画・影描画・視線制御のすべてで同じ行列が使われる。
	 * 保存はされないため、必要な間は設定元のComponentが毎フレーム更新する。
	 * @param matrix ModelRotationOffsetで正面を補正した後のモデル空間から、Transformの空間への行列
	 */
	void SetLocalRenderMatrix(const DirectX::SimpleMath::Matrix& matrix) { mLocalRenderMatrix = matrix; }

private:
	/** @brief 現在時刻のスキニング結果を動的頂点バッファへ反映する */
	void UpdateSkin();
	/** @brief 影と本体で同じ姿勢を使えるよう、前回の姿勢を使えないときだけ骨と頂点を更新する */
	void UpdateSkinIfNeeded();

	/** @brief モデルとアニメーションの選択より下に、現在のクリップのイベント編集GUIを表示する */
	void DrawAnimationEventEditor();

	/**
	 * @brief 腕のIKをAIの指定なしで掛けて確かめるプレビューのGUIを表示する
	 *
	 * 有効にしている間は、Edit・Pause中も含めて毎回のスキニングで、ここで決めたずらす量と重みのIKを掛ける。
	 * Play中はゲーム側からの指定より優先する。保存はしない。
	 * @param animator 腕の骨の設定を読み取る Animator
	 */
	void DrawLimbIKPreview(const Animator& animator);

	/**
	 * @brief 通常描画・影描画・視線制御で共有するワールド行列を取得する
	 * @return モデル回転補正と配置行列を含むワールド行列、またはTransformがない場合の単位行列
	 */
	DirectX::SimpleMath::Matrix GetRenderWorldMatrix();

	/**
	 * @brief 同じ GameObject の Animator に再生または一時停止を指示する
	 * @param playing true で再生、false で一時停止
	 */
	void SetPlaying(bool playing);
	/**
	 * @brief 武器の当たり判定が描画と同じ時刻・配置を使えるよう、計算した姿勢を記録する
	 * @param animator 姿勢の計算に使った再生元。モデルの初期姿勢だけの場合は nullptr
	 */
	void RecordPose(const Animator* animator);
	PoseRecord mPoseRecord;
	std::uint64_t mPoseSerial = 0;	// モデル差し替えで記録を空にしても、同じ番号を再利用しない
	std::uint64_t mContinuityId = 0;
	std::shared_ptr<SkeletalMesh> mMesh;
	std::vector<Vertex3D> mSkinnedVertices;
	bool mWasPoseEvaluatedByAnimator = false;	///< 最後の姿勢を作った Animator が外れたら初期姿勢に戻すための記録
	std::vector<DirectX::SimpleMath::Matrix> mNodePose;	///< 次のスキニングまで使う、ノード空間からモデルのルート空間への姿勢行列
	std::vector<DirectX::SimpleMath::Matrix> mBoneMatrices;	///< 姿勢から求めるスキニング行列。毎回の確保を避けるため保持する

	bool mIsDebugLimbIKEnabled = false;	//InspectorのLimb IK Previewで腕のIKを掛け続けるか。AIが無くてもIKの効き方を確かめるためのもので保存しない
	DirectX::SimpleMath::Vector3 mDebugLimbIKWristOffset = DirectX::SimpleMath::Vector3::Zero;	//プレビューで手首をずらす量（ワールド空間）。保存しない
	float mDebugLimbIKWeight = 1.0f;	//プレビューの重み。値を動かしてすぐ効き方が分かるよう、既定はずらし切る1にする。保存しない

	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	std::vector<std::unique_ptr<Material>> mMaterials;
	std::vector<Subset> mSubsets;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
	Shader mShader;

	std::string mCurrentModelKey = "Default";
	AnimationEventEditor mAnimationEventEditor;	//Inspectorで現在のクリップのイベントを編集するGUI。選択状態だけを持ち、保存しない
	DirectX::SimpleMath::Vector3 mModelRotationOffset = DirectX::SimpleMath::Vector3::Zero;	//モデル固有の正面方向を補正する描画時回転
	DirectX::SimpleMath::Matrix mLocalRenderMatrix = DirectX::SimpleMath::Matrix::Identity;	//正面補正の後、Transformの前に掛けるモデルだけの配置。SetLocalRenderMatrixで外部から指定し、保存しない
	std::string mShadowOnlyMaterial;	//通常描画では描かず、影だけを落とすマテリアル名。一人称の視点が入り込む頭部などに使う。空なら全部位を描く
	// 既存のシーンでも影を使えるよう既定は有効にし、不要なObjectだけ個別に除外する。
	bool mCastShadow = true;
	bool mIsSkinDirty = false;	//モデルや姿勢の変更を次の描画に反映し、影と複数ビューで同じスキニング結果を使い回す
};
