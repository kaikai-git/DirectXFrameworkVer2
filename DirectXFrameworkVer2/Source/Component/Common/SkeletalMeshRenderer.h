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
struct AnimationPoseSource;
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
	 * @brief このモデルの姿勢入力を同じ GameObject の Animator に渡す
	 * @param animator モデルを評価する Animator
	 */
	void ConnectAnimator(Animator& animator);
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
	const PoseRecord& GetPoseRecord() const;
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
	 * @brief 最後に評価した姿勢から、ノードのワールド座標と正面方向を取得する
	 *
	 * 腕のIKと視線制御を掛けた後の姿勢なので、AIの視覚のように見た目の顔の向きや手の位置と合わせたい処理に使う。
	 * 姿勢は後更新で評価されるため、Update中に呼ぶと前のフレームで評価した姿勢になる。
	 * ワールド空間へは現在のTransformで変換するため、描画後に移動・回転した分は遅れずに反映される。
	 * 正面方向は、視線制御と同じくバインドポーズでノードが体の正面を向いていたものとして求める。
	 * @param nodeName ノード名
	 * @param position ワールド座標の格納先
	 * @param forward 正面方向の単位ベクトルの格納先（ワールド空間）
	 * @param useEvaluatedPlacement true なら姿勢を作った時点の配置を返す
	 * @return まだ一度も姿勢を評価していない、またはノードが見つからない場合はfalse
	 */
	bool TryGetNodeWorldPose(const std::string& nodeName, DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Vector3& forward,
		bool useEvaluatedPlacement = false);

	/**
	 * @brief 最後に評価した姿勢から、ノード空間をワールド空間へ移す行列を取得する
	 *
	 * SkeletalMesh::CollectNodeVertexPositionsで集めたノード空間の位置へ掛けると、描画中の頂点と同じワールド座標になる。
	 * 姿勢の更新時期とTransformの扱いはTryGetNodeWorldPoseと同じで、遅れるのはアニメーションの1フレーム分だけになる。
	 * @param nodeName ノード名
	 * @param nodeToWorld ノード空間からワールド空間への変換行列の格納先
	 * @return まだ一度も姿勢を評価していない、またはノードが見つからない場合はfalse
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
	void SetLocalRenderMatrix(const DirectX::SimpleMath::Matrix& matrix);

private:
	/** @brief 完成した姿勢が前回の転送から変わった場合だけ、描画用頂点を更新する */
	void UpdateSkinIfNeeded();
	/** @brief モデルの接続を保ち、Inspector で選択されたモデルを適用する */
	void UpdateModel();
	/** @return このモデルの姿勢を求める Animator。接続がなければ nullptr */
	const Animator* FindPoseAnimator() const;
	/** @brief 正面補正と配置を、次の姿勢評価の入力として渡す */
	void UpdatePoseCorrection();
	/** @brief Animator が無効な場合にも、影と本体で同じ配置を使うために記録する */
	void CaptureRenderWorld();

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
	std::shared_ptr<SkeletalMesh> mMesh;	///< 描画用の頂点とモデルのアセット
	std::shared_ptr<AnimationPoseSource> mPoseSource;	///< Animator に渡すモデルと配置の入力
	bool mNeedsSkinUpload = false;	///< Animator が付け直され、同じ番号でも別の姿勢になり得る場合に立てる
	std::uint64_t mUploadedPoseSerial = 0;	///< 頂点バッファに反映した姿勢の通し番号。0 は初期姿勢
	DirectX::SimpleMath::Matrix mRenderWorld = DirectX::SimpleMath::Matrix::Identity;	///< 後更新で確定した描画の配置
	std::vector<Vertex3D> mSkinnedVertices;	///< 姿勢から変形した描画用頂点
	std::vector<DirectX::SimpleMath::Matrix> mBoneMatrices;	///< スキニング行列。毎回の確保を避けるため保持する

	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	std::vector<std::unique_ptr<Material>> mMaterials;
	std::vector<Subset> mSubsets;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
	Shader mShader;

	std::string mCurrentModelKey = "Default";
	std::optional<std::string> mPendingModelKey;	///< 描画中に変更されたモデルの登録名。次回更新で適用する
	AnimationEventEditor mAnimationEventEditor;	//Inspectorで現在のクリップのイベントを編集するGUI。選択状態だけを持ち、保存しない
	DirectX::SimpleMath::Vector3 mModelRotationOffset = DirectX::SimpleMath::Vector3::Zero;	//モデル固有の正面方向を補正する描画時回転
	DirectX::SimpleMath::Matrix mLocalRenderMatrix = DirectX::SimpleMath::Matrix::Identity;	//正面補正の後、Transformの前に掛けるモデルだけの配置。SetLocalRenderMatrixで外部から指定し、保存しない
	std::string mShadowOnlyMaterial;	//通常描画では描かず、影だけを落とすマテリアル名。一人称の視点が入り込む頭部などに使う。空なら全部位を描く
	// 既存のシーンでも影を使えるよう既定は有効にし、不要なObjectだけ個別に除外する。
	bool mCastShadow = true;
};
