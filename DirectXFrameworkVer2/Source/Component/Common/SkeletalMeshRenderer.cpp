#include "SkeletalMeshRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "IAnimationEventReceiver.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Transform.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

namespace
{
	// これより短いベクトルは向きが定まらないものとして扱う。長さの2乗と比べる。
	constexpr float DirectionEpsilon = 1.0e-6f;

	/**
	 * @brief 方向ベクトルを水平面へ投影し、単位ベクトルにする
	 * @param direction 投影する方向
	 * @param horizontal 水平な単位ベクトルの格納先
	 * @return ほぼ真上・真下を向いていて水平の向きが定まらない場合はfalse
	 */
	bool TryGetHorizontalDirection(const Vector3& direction, Vector3& horizontal)
	{
		horizontal = Vector3(direction.x, 0.0f, direction.z);
		const float lengthSquared = horizontal.LengthSquared();
		if (lengthSquared <= DirectionEpsilon)
		{
			return false;
		}
		horizontal /= std::sqrt(lengthSquared);
		return true;
	}

	/**
	 * @brief 水平な2方向の間の、上方向まわりの符号付き角度を求める
	 *
	 * Cross積のY成分が回す向きと角度の正弦、Dot積が余弦にあたるため、atan2で-π～πの角度が得られる。
	 * この角度で上方向まわりに回転させると、fromがtoに重なる。
	 * @param from 基準の水平な単位ベクトル
	 * @param to 目標の水平な単位ベクトル
	 * @return 角度（ラジアン）
	 */
	float CalculateYawAngle(const Vector3& from, const Vector3& to)
	{
		return std::atan2(from.Cross(to).y, from.Dot(to));
	}

	/**
	 * @brief 単位ベクトルの水平面からの高さ角を求める
	 * @param direction 単位ベクトル
	 * @return 上向きを正とする角度（ラジアン）
	 */
	float CalculateElevationAngle(const Vector3& direction)
	{
		// 誤差で1をわずかに超えるとasinが不正値を返すため、定義域へ収める。
		return std::asin(std::clamp(direction.y, -1.0f, 1.0f));
	}

	/**
	 * @brief 目標方向を、体の正面を基準とした左右・上下の可動範囲内へ収める
	 * @param direction 目標方向の単位ベクトル
	 * @param bodyForward 体の正面の水平な単位ベクトル
	 * @param maxYaw 左右の最大角度（ラジアン）
	 * @param maxPitch 上下の最大角度（ラジアン）
	 * @return 可動範囲内へ収めた単位ベクトル
	 */
	Vector3 ClampLookDirection(const Vector3& direction, const Vector3& bodyForward, float maxYaw, float maxPitch)
	{
		Vector3 horizontal;
		// 真上・真下の目標は左右の向きが定まらないため、体の正面方向で上下だけを向く。
		if (!TryGetHorizontalDirection(direction, horizontal))
		{
			horizontal = bodyForward;
		}

		// 首が真後ろまで回ると不自然なため、体の正面からの角度を制限してから方向を組み立て直す。
		const float yaw = std::clamp(CalculateYawAngle(bodyForward, horizontal), -maxYaw, maxYaw);
		const float pitch = std::clamp(CalculateElevationAngle(direction), -maxPitch, maxPitch);
		const Vector3 clampedHorizontal = Vector3::TransformNormal(bodyForward, Matrix::CreateRotationY(yaw));
		return clampedHorizontal * std::cos(pitch) + Vector3::Up * std::sin(pitch);
	}

	/**
	 * @brief fromをtoへ近づける回転を、左右（ヨー）と上下（ピッチ）の回転だけで求める
	 *
	 * 2方向間の最短回転をそのまま使うと、斜め上の目標などで頭が横に傾く（ロールが生じる）。
	 * 首の動きとして自然になるよう、上方向まわりで左右を合わせてから、視線の左右軸まわりで上下を合わせる。
	 * @param from 現在の向きの単位ベクトル
	 * @param to 目標の向きの単位ベクトル
	 * @param fraction 目標までの角度のうち回す割合（0～1）
	 * @return fromへ掛けるとtoへ近づくワールド空間の回転行列
	 */
	Matrix CalculateYawPitchRotation(const Vector3& from, const Vector3& to, float fraction)
	{
		Vector3 fromHorizontal;
		Vector3 toHorizontal;
		// 真上・真下を向いていると左右の向きが定まらず、回転が暴れるため回さない。
		if (!TryGetHorizontalDirection(from, fromHorizontal) || !TryGetHorizontalDirection(to, toHorizontal))
		{
			return Matrix::Identity;
		}

		const Matrix yawRotation =
			Matrix::CreateRotationY(CalculateYawAngle(fromHorizontal, toHorizontal) * fraction);

		// 上方向まわりの回転は高さ角を変えないため、ヨー回転後の視線の高さ角はfromのまま。
		// 水平な視線と上方向の外積は視線の左右軸になり、その軸まわりに回すと高さ角だけが変わる。
		const Vector3 yawedHorizontal = Vector3::TransformNormal(fromHorizontal, yawRotation);
		const Vector3 pitchAxis = yawedHorizontal.Cross(Vector3::Up);
		const float pitchAngle = (CalculateElevationAngle(to) - CalculateElevationAngle(from)) * fraction;
		const Matrix pitchRotation = Matrix::CreateFromAxisAngle(pitchAxis, pitchAngle);

		// 行ベクトルへ右から掛けるため、ヨーを先に、ピッチを後に適用する順で合成する。
		return yawRotation * pitchRotation;
	}
}

/**
 * @brief スケルタルメッシュ描画コンポーネントを初期化する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 * @param modelKey 初期モデルのアセットキー
 * @param animationKey 初期アニメーションのアセットキー
 */
SkeletalMeshRenderer::SkeletalMeshRenderer(
	GameObject* owner,
	const int& updateOrder,
	const std::string& modelKey,
	const std::string& animationKey
)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("Playing", "Playing", mPlaying);
	RegisterBoolProperty("Loop", "Loop", mLoop);
	RegisterBoolProperty("CastShadow", "Cast Shadow", mCastShadow);
	RegisterFloatProperty("PlaybackSpeed", "Playback Speed", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);
	RegisterVector3Property("ModelRotationOffset", "Model Rotation Offset", mModelRotationOffset, 1.0f, -180.0f, 180.0f);
	RegisterStringProperty("ShadowOnlyMaterial", "Shadow Only Material", mShadowOnlyMaterial);

	SetModel(modelKey);
	if (!animationKey.empty()) SetAnimation(animationKey);
}

/**
 * @brief 描画対象のモデルを読み込み、GPUリソースを再構築する
 * @param modelKey AssetRegistryへ登録されたモデルキー
 *
 * 初期頂点にはバインドポーズを使用し、サブセット、マテリアル、
 * テクスチャおよび既存のモデル用シェーダーを準備する。
 */
void SkeletalMeshRenderer::SetModel(const std::string& modelKey)
{
	mCurrentModelKey = modelKey;
	// 前のモデルの姿勢はノードの並びが異なるため、次のスキニングまでTryGetNodeWorldPoseが返さないよう捨てる。
	mNodePose.clear();
	const std::string modelPath = AssetRegistry::GetInstance().GetModelPath(modelKey);
	if (modelPath.empty())
	{
		mMesh.reset();
		return;
	}

	const std::string textureDirectory =
		std::filesystem::path(modelPath).parent_path().generic_string();
	mMesh = ResourceManager::LoadSkeletalMesh(modelPath, textureDirectory);
	if (!mMesh)
	{
		std::cerr << "Skeletal model not found: " << modelKey << std::endl;
		return;
	}

	mMesh->BuildSkinnedVertices(nullptr, 0.0f, mSkinnedVertices);
	mVertexBuffer.Create(mSkinnedVertices);
	mIndexBuffer.Create(mMesh->GetIndices());
	mSubsets = mMesh->GetSubsets();
	mTextures = mMesh->GetTextures();

	mMaterials.clear();
	for (const MaterialData& source : mMesh->GetMaterials())
	{
		auto material = std::make_unique<Material>();
		material->Create(source);
		mMaterials.push_back(std::move(material));
	}

	if (FAILED(mShader.Create(
		"Shader/ModelVertexShader.hlsl",
		"Shader/ModelPixelShader.hlsl",
		InputElementType::Model
	)))
	{
		return;
	}
}

/**
 * @brief 共有済みのアニメーションへ切り替え、再生位置を先頭へ戻す
 * @param animationKey AssetRegistryへ登録されたアニメーションキー
 * @param speed このクリップだけに掛ける再生速度の倍率
 *
 * アニメーション変更時には再生位置を先頭へ戻す。
 */
void SkeletalMeshRenderer::SetAnimation(const std::string& animationKey, float speed)
{
	mIsSkinDirty = true;
	mCurrentAnimationKey = animationKey;
	mAnimationBlender.Play(LoadAnimationClip(animationKey), speed);
}

void SkeletalMeshRenderer::BlendToAnimation(const std::string& animationKey, float duration, float speed)
{
	mIsSkinDirty = true;
	mCurrentAnimationKey = animationKey;
	mAnimationBlender.CrossFade(LoadAnimationClip(animationKey), duration, speed);
}

void SkeletalMeshRenderer::SetAnimationSpeed(float speed)
{
	mAnimationBlender.SetSpeed(speed);
}

void SkeletalMeshRenderer::SetAnimationPhase(float phase)
{
	mAnimationBlender.SetNormalizedTime(phase);
	mIsSkinDirty = true;
}

std::shared_ptr<const AnimationClip> SkeletalMeshRenderer::LoadAnimationClip(const std::string& animationKey) const
{
	const std::string animationPath =
		AssetRegistry::GetInstance().GetModelPath(animationKey);
	// キーデータは共有し、切替時の同期インポートと全キーのコピーを避ける。
	std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(animationPath);
	if (!clip)
	{
		std::cerr << "Animation not found: " << animationKey << std::endl;
	}
	return clip;
}

/**
 * @brief 再生時刻を進めて通過したイベントを通知し、次の描画前にスキニングし直すよう印を付ける
 * @param deltaTime 前フレームからの経過時間（秒）
 *
 * ループ無効時はクリップ終端で停止し、終端を越えた評価を防止する。
 * このComponentは同じGameObjectの移動・AIより先に更新されるため、受け取り側は自分の更新より前に、そのフレームのイベントを受け取る。
 */
void SkeletalMeshRenderer::UpdateRuntime(float deltaTime)
{
	if (!mMesh) return;

	mAnimationBlender.Update(deltaTime, mPlaybackSpeed, mPlaying, mLoop);
	DispatchAnimationEvents();

	// ここでスキニングすると、この後に移動・AIが体の向きを変えた分だけ、首を向けた方向が描画時にずれる。
	// 全更新後の描画直前まで遅らせる。
	mIsSkinDirty = true;
}

void SkeletalMeshRenderer::UpdateEditor(float deltaTime)
{
	if (!mMesh || !mAnimationEventEditor.IsPreviewPlaying())
	{
		return;
	}

	// プレビューは選んだクリップの動きとイベントの時刻を確かめるためのものなので、再生設定のPlayingに関係なく進める。
	mAnimationBlender.Update(deltaTime, mPlaybackSpeed, true, mLoop);
	mIsSkinDirty = true;

	// Edit中は聴覚などゲーム側の処理が動いておらず、ゲームに影響する音として発生させても意味が無いため、
	// 受け取り側へは通知せず、SEだけを位置に関係なく直接鳴らす。
	for (const AnimationEventInfo& info : mAnimationBlender.GetFiredEvents())
	{
		if (info.animationEvent.name == PlaySEEventName)
		{
			SoundManager::GetInstance().PlaySE(FindSELabel(info.animationEvent.stringParameter));
		}
	}
}

void SkeletalMeshRenderer::DispatchAnimationEvents()
{
	const std::vector<AnimationEventInfo>& firedEvents = mAnimationBlender.GetFiredEvents();
	if (firedEvents.empty())
	{
		return;
	}

	// 受け取り側のポインタを保持すると、Componentが削除されたときに無効なポインタが残るため、発火したフレームごとに探し直す。
	std::vector<IAnimationEventReceiver*> receivers;
	for (Component* component : mOwner->SnapshotComponents())
	{
		if (auto* receiver = dynamic_cast<IAnimationEventReceiver*>(component))
		{
			receivers.push_back(receiver);
		}
	}

	for (const AnimationEventInfo& info : firedEvents)
	{
		if (info.animationEvent.name == PlaySEEventName)
		{
			EmitEventSound(info.animationEvent);
		}
		for (IAnimationEventReceiver* receiver : receivers)
		{
			receiver->OnAnimationEvent(info);
		}
	}
}

void SkeletalMeshRenderer::EmitEventSound(const AnimationEvent& animationEvent)
{
	const SELabel label = FindSELabel(animationEvent.stringParameter);
	if (label == SELabel::Max)
	{
		std::cerr << "Unknown SE in animation event: " << animationEvent.stringParameter << std::endl;
		return;
	}

	SoundEmitRequest request{};
	request.seLabel = label;
	request.position = mTransform ? mTransform->GetWorldPosition() : Vector3::Zero;
	// 発生源を自分にし、自分の聴覚が自分の動作音を物音として拾わないようにする。
	request.source = mOwner;
	SoundEventSystem::GetInstance().Emit(request);
}

/**
 * @brief 現在時刻のCPUスキニング結果を動的頂点バッファへ転送する
 *
 * クロスフェード中の各クリップの姿勢をボーン単位で混ぜてから親子を掛け合わせ、
 * スキニングの前に視線制御で首と頭の姿勢を書き換える。視線は混ぜ終えた姿勢を基準に向ける必要があるため、合成の後に行う。
 */
void SkeletalMeshRenderer::UpdateSkin()
{
	mIsSkinDirty = false;
	if (!mMesh) return;
	mAnimationBlender.EvaluateLocalPose(*mMesh, mLocalPose);
	mMesh->BuildModelPose(mLocalPose, mNodePose);
	ApplyLookAt();
	// 視線の指定はこのフレームのスキニング専用。指定元が呼ばなくなったときに、古い目標を向いたまま残さない。
	mLookAtWeight = 0.0f;
	mMesh->BuildBoneMatrices(mNodePose, mBoneMatrices);
	mMesh->SkinVertices(mBoneMatrices, mSkinnedVertices);
	mVertexBuffer.Update(mSkinnedVertices);
}

void SkeletalMeshRenderer::SetLookAt(const Vector3& targetPosition, float weight, const LookAtSettings& settings)
{
	mLookAtTarget = targetPosition;
	mLookAtWeight = std::clamp(weight, 0.0f, 1.0f);
	mLookAtSettings = settings;
}

void SkeletalMeshRenderer::ApplyLookAt()
{
	if (!mMesh || !mTransform || mLookAtWeight <= 0.0f)
	{
		return;
	}

	const int headIndex = mMesh->FindNodeIndex(mLookAtSettings.headNodeName);
	if (headIndex < 0)
	{
		return;
	}
	const int neckIndex = mLookAtSettings.neckNodeName.empty()
		? -1
		: mMesh->FindNodeIndex(mLookAtSettings.neckNodeName);

	Vector3 bodyForward;
	if (!TryGetHorizontalDirection(mTransform->GetForward(), bodyForward))
	{
		return;
	}

	// 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 目標位置や体の正面はワールド空間で与えられるため、回転の計算はワールド空間で行う。
	const Matrix rootToWorld = mMesh->GetGlobalInverse() * GetRenderWorldMatrix();
	const Matrix worldToRoot = rootToWorld.Invert();

	const Vector3 headLocalForward = CalculateNodeLocalForward(headIndex, bodyForward, worldToRoot);

	// 首を回すと頭の位置と向きも変わるため、各ボーンを回すたびに最新の姿勢から頭の視線を取り直す。
	const auto getHeadLook = [&](Vector3& position, Vector3& direction)
		{
			const Matrix headToWorld = mNodePose[headIndex] * rootToWorld;
			position = headToWorld.Translation();
			// モデルの拡大率が掛かっていても向きだけを比べられるよう、単位ベクトルにそろえる。
			direction = Vector3::TransformNormal(headLocalForward, headToWorld);
			direction.Normalize();
		};

	Vector3 headPosition;
	Vector3 animatedLook;
	getHeadLook(headPosition, animatedLook);

	Vector3 toTarget = mLookAtTarget - headPosition;
	// 目標が頭とほぼ同じ位置では、向くべき方向が定まらない。
	if (toTarget.LengthSquared() <= DirectionEpsilon)
	{
		return;
	}
	toTarget.Normalize();

	const Vector3 clampedTarget = ClampLookDirection(
		toTarget,
		bodyForward,
		DirectX::XMConvertToRadians(mLookAtSettings.maxYawDegrees),
		DirectX::XMConvertToRadians(mLookAtSettings.maxPitchDegrees));

	// 補間率を角度に掛け、0ではアニメーション本来の視線、1では目標を正確に向く視線を最終的な向きとする。
	// 向きの切り替えを呼び出し側が補間率で滑らかにできるよう、目標方向そのものではなくこの中間の向きを使う。
	const Vector3 desiredLook = Vector3::TransformNormal(
		animatedLook,
		CalculateYawPitchRotation(animatedLook, clampedTarget, mLookAtWeight));

	// 首だけ・頭だけで向くと関節が折れたように見えるため、首→頭の順に角度を分担させる。
	// 各ボーンは残りの角度のうち自分の割合だけを回し、頭が残りをすべて受け持つことで最後に視線がdesiredLookと一致する。
	struct ChainBone
	{
		int nodeIndex;
		float share;
	};
	const ChainBone chain[] =
	{
		{ neckIndex, std::clamp(mLookAtSettings.neckShare, 0.0f, 1.0f) },
		{ headIndex, 1.0f },
	};
	for (const ChainBone& bone : chain)
	{
		if (bone.nodeIndex < 0 || bone.share <= 0.0f)
		{
			continue;
		}

		Vector3 currentPosition;
		Vector3 currentLook;
		getHeadLook(currentPosition, currentLook);
		const Matrix rotation = CalculateYawPitchRotation(currentLook, desiredLook, bone.share);

		// ボーンの付け根を中心に回すため、付け根を原点へ移してから回転し、元の位置へ戻す。
		const Vector3 pivot = (mNodePose[bone.nodeIndex] * rootToWorld).Translation();
		const Matrix worldRotation =
			Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);

		// 姿勢行列へ後から掛けられるよう、ワールド空間の回転を「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直す。
		mMesh->TransformNodeSubtree(bone.nodeIndex, rootToWorld * worldRotation * worldToRoot, mNodePose);
	}
}

Vector3 SkeletalMeshRenderer::CalculateNodeLocalForward(int nodeIndex, const Vector3& bodyForward, const Matrix& worldToRoot) const
{
	// 体の正面をルート空間へ戻し、さらにバインドポーズのノードの空間へ戻すと、ノードから見た正面方向になる。
	const Vector3 bodyForwardInRoot = Vector3::TransformNormal(bodyForward, worldToRoot);
	return Vector3::TransformNormal(bodyForwardInRoot, mMesh->GetBindNodeMatrix(nodeIndex).Invert());
}

bool SkeletalMeshRenderer::TryGetNodeWorldPose(const std::string& nodeName, Vector3& position, Vector3& forward)
{
	if (!mMesh || !mTransform)
	{
		return false;
	}

	const int nodeIndex = mMesh->FindNodeIndex(nodeName);
	// 一度も描画されていない間は姿勢行列がまだ無い。
	if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= mNodePose.size())
	{
		return false;
	}

	Vector3 bodyForward;
	if (!TryGetHorizontalDirection(mTransform->GetForward(), bodyForward))
	{
		return false;
	}

	// 姿勢行列は前回のスキニング時のルート空間の値だが、ワールド空間へは現在の描画行列で変換する。
	// 遅れるのはアニメーションと首の動きの1フレーム分だけになり、移動・回転の分は体とずれない。
	const Matrix rootToWorld = mMesh->GetGlobalInverse() * GetRenderWorldMatrix();
	const Matrix nodeToWorld = mNodePose[nodeIndex] * rootToWorld;
	position = nodeToWorld.Translation();
	forward = Vector3::TransformNormal(CalculateNodeLocalForward(nodeIndex, bodyForward, rootToWorld.Invert()), nodeToWorld);

	// モデルの拡大率が掛かった長さのままだと、呼び出し側でDot積を角度の比較に使えないため単位ベクトルにそろえる。
	if (forward.LengthSquared() <= DirectionEpsilon)
	{
		return false;
	}
	forward.Normalize();
	return true;
}

/**
 * @brief スキニング済みのメッシュをサブセット単位で描画する
 * @param renderer 描画状態とワールド行列を管理するレンダラー
 *
 * 各サブセットへ対応するマテリアルとテクスチャを設定して描画する。
 * テクスチャがない場合は、前回のSRVが残らないよう明示的に解除する。
 */
void SkeletalMeshRenderer::Draw(Renderer* renderer)
{
	if (!mMesh || !mShader.IsValid()) return;
	if (mIsSkinDirty) UpdateSkin();

	Matrix worldMatrix = GetRenderWorldMatrix();
	renderer->SetWorldMatrix(&worldMatrix);

	mShader.SetGPU();
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	for (const Subset& subset : mSubsets)
	{
		if (subset.materialIdx >= mMaterials.size()) continue;
		// 影だけを落とす部位も全身と一緒にスキニングし、通常描画の送信時だけ除く。
		// 影パスはこの判定を通らないため、除いた部位も影は落とす。
		if (!mShadowOnlyMaterial.empty() && subset.materialName == mShadowOnlyMaterial) continue;
		mMaterials[subset.materialIdx]->SetGPU();

		if (subset.materialIdx < mTextures.size() &&
			mTextures[subset.materialIdx] &&
			mTextures[subset.materialIdx]->diffuse)
		{
			mTextures[subset.materialIdx]->diffuse->SetGPU();
		}
		else
		{
			ID3D11ShaderResourceView* nullTexture = nullptr;
			context->PSSetShaderResources(0, 1, &nullTexture);
		}

		context->DrawIndexed(
			subset.indexNum,
			subset.indexBase,
			subset.vertexBase
		);
	}
}

/**
 * @brief CPUスキニング済み頂点を通常描画と同じ姿勢でShadow Passへ送る
 * @param shadowRenderer Shadow PassとShadow用ConstantBufferを管理するRenderer
 *
 * Shadow PassではBone Bufferを使わず、UpdateSkin()が更新したVertex3Dをそのまま使用する。
 * これにより通常描画と影描画で異なるスキニング結果になることを防ぐ。
 */
void SkeletalMeshRenderer::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!mMesh ||
		!mCastShadow ||
		mSubsets.empty())
	{
		return;
	}

	// 影の描画は通常描画より先に行われるため、ここで今フレームの姿勢へ更新しておき、影と本体の姿勢をそろえる。
	if (mIsSkinDirty) UpdateSkin();

	// CPUスキニング済みの頂点バッファを使うため、Shadow専用のBone Bufferは不要。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	const Matrix world = GetRenderWorldMatrix();
	shadowRenderer.DrawMesh(world, mSubsets);
}

/**
 * @brief 通常描画・影描画・視線制御で共有するワールド行列を取得する
 * @return モデル回転補正と配置行列を含むワールド行列、またはTransformがない場合の単位行列
 */
Matrix SkeletalMeshRenderer::GetRenderWorldMatrix()
{
	if (!mTransform)
	{
		return Matrix::Identity;
	}

	const Matrix modelRotation = Matrix::CreateFromYawPitchRoll(
		DirectX::XMConvertToRadians(mModelRotationOffset.y),
		DirectX::XMConvertToRadians(mModelRotationOffset.x),
		DirectX::XMConvertToRadians(mModelRotationOffset.z));
	// 行ベクトルへ右から掛けるため、モデル固有の正面補正→外部から指定された配置→Transformの順に適用される。
	// 正面補正を先に行うことで、配置行列の設定元はモデルの書き出し向きを気にせず+Zを正面として扱える。
	return modelRotation * mLocalRenderMatrix * mTransform->GetMutableWorldMatrix();
}

/**
 * @brief モデル、アニメーションおよび再生設定を編集するGUIを表示する
 */
void SkeletalMeshRenderer::DebugComponent()
{
	Component::DebugComponent();
	std::string selectedModelKey = mCurrentModelKey;
	if (AssetSelectorGUI::Draw(
		"Skeletal Model",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey);
	}

	ImGui::DragFloat("Preview Cross Fade", &mDebugCrossFadeSeconds, 0.01f, 0.0f, 2.0f, "%.2f s");
	std::string selectedAnimationKey = mCurrentAnimationKey;
	if (AssetSelectorGUI::Draw(
		"Animation",
		selectedAnimationKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		// Play中は補間の速さや見た目をその場で確かめられるよう、Inspectorからの切り替えにもクロスフェードを使う。
		// Edit・Pause中はUpdateRuntimeが呼ばれず補間が進まないため、即座に切り替えて選んだモーションを表示する。
		if (SceneManager::GetInstance().IsSimulationRunning())
		{
			BlendToAnimation(selectedAnimationKey, mDebugCrossFadeSeconds);
		}
		else
		{
			SetAnimation(selectedAnimationKey);
		}
	}

	// どのクリップがどの重みで混ざっているかを表示し、遷移時間の調整に使う。末尾が現在のクリップ。
	for (int trackIndex = 0; trackIndex < mAnimationBlender.GetTrackCount(); ++trackIndex)
	{
		const AnimationClip* clip = mAnimationBlender.GetTrackClip(trackIndex);
		ImGui::Text("%s  weight %.2f  time %.2f  speed x%.2f",
			clip ? clip->name.c_str() : "(bind pose)",
			mAnimationBlender.GetTrackWeight(trackIndex),
			mAnimationBlender.GetTrackTime(trackIndex),
			mAnimationBlender.GetTrackSpeed(trackIndex));
	}

	DrawAnimationEventEditor();
}

void SkeletalMeshRenderer::DrawAnimationEventEditor()
{
	if (!ImGui::CollapsingHeader("Animation Events"))
	{
		return;
	}

	const AnimationClip* clip = mAnimationBlender.GetClip();
	if (!clip)
	{
		ImGui::TextDisabled("Select an animation to edit its events.");
		return;
	}

	// Play中はゲームが再生を進めているため、プレビュー再生はEdit・Pause中だけ切り替えられるようにする。
	const bool canPreviewPlay = !SceneManager::GetInstance().IsSimulationRunning();
	float requestedTime = 0.0f;
	if (mAnimationEventEditor.Draw(*clip, GetAnimationTime(), canPreviewPlay, requestedTime))
	{
		// 再生位置の指定は進行率で行うため、タイムラインで選んだ秒数をクリップの長さで割って渡す。
		const float duration = static_cast<float>(clip->GetDurationSeconds());
		if (duration > 0.0f)
		{
			SetAnimationPhase(requestedTime / duration);
		}
	}
}

/**
 * @brief コンポーネントの設定をJSONへ保存する
 * @return シーン保存用のJSONデータ
 */
nlohmann::json SkeletalMeshRenderer::SaveComponent()
{
	auto json = Component::SaveComponent();
	json["ModelPass"] = mCurrentModelKey;
	json["AnimationPass"] = mCurrentAnimationKey;
	return json;
}

/**
 * @brief JSONからモデル、アニメーションおよび再生設定を復元する
 * @param compJson 復元元のコンポーネントJSON
 */
void SkeletalMeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	// アセット差し替え時の再生初期化を先に行い、保存された再生設定は最後に復元する。
	if (compJson.contains("ModelPass")) SetModel(compJson["ModelPass"].get<std::string>());
	if (compJson.contains("AnimationPass")) SetAnimation(compJson["AnimationPass"].get<std::string>());
	mCastShadow = true;
	Component::LoadComponent(compJson);
}
