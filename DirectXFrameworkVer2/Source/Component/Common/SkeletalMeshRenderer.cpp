#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "MeshRaycast.h"
#include "Property/EnumUtility.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Transform.h"
#include "imgui.h"
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

/** @brief スケルタルモデルの読み込み結果とボーンマッピングをInspectorに表示する処理をまとめる */
namespace
{
	constexpr std::pair<HumanBone, const char*> RigRoleLabels[] = {
		{HumanBone::Hips, "腰"}, {HumanBone::Spine, "背骨"}, {HumanBone::Chest, "胸"},
		{HumanBone::Neck, "首"}, {HumanBone::Head, "頭"},
		{HumanBone::LeftShoulder, "左肩"}, {HumanBone::LeftUpperArm, "左上腕"},
		{HumanBone::LeftLowerArm, "左前腕"}, {HumanBone::LeftLowerArmTwist, "左前腕のねじれ"}, {HumanBone::LeftHand, "左手"},
		{HumanBone::RightShoulder, "右肩"}, {HumanBone::RightUpperArm, "右上腕"},
		{HumanBone::RightLowerArm, "右前腕"}, {HumanBone::RightLowerArmTwist, "右前腕のねじれ"}, {HumanBone::RightHand, "右手"},
	};

	/**
	 * @brief モデルの読み込み失敗の原因をログとInspectorに表示する文言を得る
	 * @param status モデルキーの読み込み結果
	 * @return 失敗時は原因の文言。未選択と成功はnullptr
	 */
	const char* GetModelLoadErrorMessage(SkeletalModelLoadStatus status)
	{
		switch (status)
		{
		case SkeletalModelLoadStatus::KeyNotFound: return "指定されたモデルキーが見つかりません。";
		case SkeletalModelLoadStatus::ParseFailed: return "モデルファイルを解析できませんでした。";
		case SkeletalModelLoadStatus::NoMesh: return "ファイルに描画できるメッシュがありません。";
		default: return nullptr;
		}
	}

	/**
	 * @brief 1つの役割について、モデル内のノードを選ぶ欄を表示する
	 * @param label 役割の表示名
	 * @param mesh 選択肢のノード名を持つモデル
	 * @param emptyLabel 現在の役割にノードが未登録の場合に表示する文言
	 * @param selection 現在のノード名。選択が変われば新しいノード名か空文字列を書き込む
	 * @return Inspector で役割の割り当てが変われば true
	 * @details
	 * - 現在のノード名か未割り当ての文言を表示し、欄が閉じていれば終了する。
	 * - 未割り当てと、モデル内で一意に特定できるノード名を選択肢に出す。
	 */
	bool DrawRigRole(const char* label, const SkeletalMesh& mesh, const char* emptyLabel, std::string& selection)
	{
		const char* preview = selection.empty() ? emptyLabel : selection.c_str();
		if (!ImGui::BeginCombo(label, preview)) return false;

		bool changed = ImGui::Selectable("未割り当て", selection.empty()) && !selection.empty();
		if (changed) selection.clear();
		for (int node = 0; node < mesh.GetNodeCount(); ++node)
		{
			const std::string& name = mesh.GetNodeName(node);
			// 同名ノードは保存した名前で区別できないため、Inspector の選択肢から除く。
			if (!mesh.HasUniqueNodeName(name)) continue;
			ImGui::PushID(node);
			if (ImGui::Selectable(name.c_str(), selection == name) && selection != name)
			{
				selection = name;
				changed = true;
			}
			ImGui::PopID();
		}
		ImGui::EndCombo();
		return changed;
	}
}

/**
 * @details
 * - 影とモデルの描画設定を Inspector と保存用に登録する
 * - モデルを読み込み、その時点の描画配置を求める
 * - 同じ GameObject に Animator が先に付いていれば、モデルと配置の入力を渡す
 */
SkeletalMeshRenderer::SkeletalMeshRenderer(
	GameObject* owner,
	int updateOrder,
	const std::string& modelKey
)
	: Component(owner, updateOrder), mPoseSource(std::make_shared<AnimationPoseSource>())
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("CastShadow", "影を落とす", mCastShadow);
	RegisterVector3Property("ModelRotationOffset", "モデル回転補正", mModelRotationOffset, 1.0f, -180.0f, 180.0f);
	RegisterStringProperty("ShadowOnlyMaterial", "影専用マテリアル", mShadowOnlyMaterial);

	UpdatePoseCorrection();
	SetModel(modelKey);
	CaptureRenderWorld();
	if (Animator* animator = mOwner->GetComponent<Animator>())
	{
		ConnectAnimator(*animator);
	}
}

/**
 * @details
 * - モデルの版を進め、以前のボーンとアップロード済みポーズの対応を破棄する
 * - モデルのキーを解決して読み込み、失敗した場合は原因を記録してAnimatorとのモデル共有を解除する
 * - 読み込みに成功したモデルをAnimatorに渡し、初期頂点とインデックス、マテリアルとシェーダーを用意する
 */
void SkeletalMeshRenderer::SetModel(const std::string& modelKey)
{
	if (mCurrentModelKey != modelKey)
	{
		// 旧モデルの編集中のノード名を、新しいモデルのボーンマッピングとして保存できないようにする。
		mRigDraft.reset();
		mRigEditSource.reset();
		mRigSaveFailed = false;
	}
	mCurrentModelKey = modelKey;
	mPendingModelKey.reset();
	++mPoseSource->modelRevision;
	mUploadedPoseSerial = 0;
	mNeedsSkinUpload = false;
	const std::string modelPath = AssetRegistry::GetInstance().GetModelPath(modelKey);
	if (modelPath.empty())
	{
		mMesh.reset();
		mPoseSource->mesh.reset();
		// シーンのモデルキーを読み込む前は未選択なので、空のキーを読み込みエラーに含めない。
		mModelLoadStatus = SkeletalModelLoadStatus::NotSelected;
		if (!modelKey.empty())
		{
			mModelLoadStatus = SkeletalModelLoadStatus::KeyNotFound;
			std::cerr << "Skeletal model [" << modelKey << "]: " << GetModelLoadErrorMessage(mModelLoadStatus) << '\n';
		}
		return;
	}

	const std::string textureDirectory =
		std::filesystem::path(modelPath).parent_path().generic_string();
	mMesh = ResourceManager::LoadSkeletalMesh(modelPath, textureDirectory, &mModelLoadStatus);
	mPoseSource->mesh = mMesh;
	if (!mMesh)
	{
		std::cerr << "Skeletal model [" << modelKey << "] (" << modelPath << "): "
			<< GetModelLoadErrorMessage(mModelLoadStatus) << '\n';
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

void SkeletalMeshRenderer::ConnectAnimator(Animator& animator)
{
	if (animator.ConnectPoseSource(mPoseSource)) mNeedsSkinUpload = true;
}

/**
 * @details
 * - モデルの所有者が外れて接続が空いた場合は、同じ GameObject の Animator へ入力を渡す
 * - 新しいモデルの選択が予約されていれば、LateUpdateに間に合うように読み込む
 */
void SkeletalMeshRenderer::UpdateModel()
{
	if (Animator* animator = mOwner->GetComponent<Animator>()) ConnectAnimator(*animator);
	if (!mPendingModelKey) return;
	const std::string modelKey = *mPendingModelKey;
	SetModel(modelKey);
}

void SkeletalMeshRenderer::UpdateRuntime()
{
	UpdateModel();
}

void SkeletalMeshRenderer::UpdateEditor(float deltaTime)
{
	UpdateModel();
}

void SkeletalMeshRenderer::LateUpdateRuntime(float deltaTime)
{
	CaptureRenderWorld();
}

void SkeletalMeshRenderer::LateUpdateEditor(float deltaTime)
{
	CaptureRenderWorld();
}

/** @details
 * - 通過した効果音だけを、ゲームの聴覚に通知せず試聴する
 * @param events 今回の更新で通過したイベント
 */
void SkeletalMeshRenderer::PreviewPlaybackEvents(const std::vector<AnimationEventInfo>& events)
{
	// Edit中は聴覚などゲーム側の処理が動いておらず、ゲームに影響する音として発生させても意味が無いため、
	// リスナーへは通知せず、SEだけを位置に関係なく直接鳴らす。
	for (const AnimationEventInfo& info : events)
	{
		if (info.animationEvent.name != PlaySEEventName)
		{
			continue;
		}
		// 削除・改名されたSEの名前は鳴らせないため、見つかった場合だけ鳴らす。
		const std::optional<SELabel> label = FindSELabel(info.animationEvent.stringParameter);
		if (label)
		{
			SoundManager::GetInstance().PlaySE(*label);
		}
	}
}

/**
 * @details
 * - 最終ポーズの番号を読み、頂点バッファに反映済みであれば終了する
 * - 最終ポーズをスキニングし、ポーズがなければモデルの初期頂点に戻す
 * - 更新した頂点を影と各ビューで共有する
 */
void SkeletalMeshRenderer::UpdateSkinIfNeeded()
{
	const Animator* animator = FindPoseAnimator();
	const std::vector<Matrix>* pose = nullptr;
	std::uint64_t serial = 0;
	if (animator)
	{
		pose = animator->GetFinalPose();
		serial = animator->GetPoseRecord().serial;
	}
	if (!mNeedsSkinUpload && serial == mUploadedPoseSerial) return;

	if (pose)
	{
		mMesh->BuildBoneMatrices(*pose, mBoneMatrices);
		mMesh->SkinVertices(mBoneMatrices, mSkinnedVertices);
	}
	else
	{
		mMesh->BuildSkinnedVertices(nullptr, 0.0f, mSkinnedVertices);
	}
	mVertexBuffer.Update(mSkinnedVertices);
	mUploadedPoseSerial = serial;
	mNeedsSkinUpload = false;
}

/**
 * @details
 * - モデルとシェーダーが使える場合だけ、最終ポーズを描画用の頂点に反映する
 * - サブセットごとにマテリアルとテクスチャを設定して描画する。テクスチャがなければ前回の割り当てを解除する
 */
void SkeletalMeshRenderer::Draw(Renderer* renderer)
{
	if (!mMesh || !mShader.IsValid()) return;
	UpdateSkinIfNeeded();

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
		mMaterials[subset.materialIdx]->SetGPU(mMinimumLighting);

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
 * @details
 * - 影を落とすモデルに描画対象がある場合だけ、最終ポーズを本体と共有する頂点に反映する
 * - 本体と同じスキニング済み頂点を影の描画に使う
 */
void SkeletalMeshRenderer::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!mMesh ||
		!mCastShadow ||
		mSubsets.empty())
	{
		return;
	}

	// 最初に描くパスだけが計算済みのポーズを頂点に反映し、後続のパスでは頂点を使い回す。
	UpdateSkinIfNeeded();

	// CPUスキニング済みの頂点バッファを使うため、Shadow専用のBone Bufferは不要。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	const Matrix world = GetRenderWorldMatrix();
	shadowRenderer.DrawMesh(world, mSubsets);
}

/**
 * @details
 * - 有効な Animator が計算を終えていれば、ポーズを作った時点の配置を使う
 * - 初期ポーズと停止したポーズには、この Renderer のLateUpdateで確定した配置を使う
 */
Matrix SkeletalMeshRenderer::GetRenderWorldMatrix()
{
	const Animator* animator = FindPoseAnimator();
	if (animator && animator->IsEnabled() && animator->GetFinalPose()) return animator->GetPoseRenderWorldMatrix();
	return mRenderWorld;
}

/**
 * @details
 * - モデルが無いか、描画できる状態に無ければ当たらないものとして終了する
 * - 描画に使っているスキニング済みの頂点と、描画と同じワールド行列で、レイが最初に当たる面を求める
 */
bool SkeletalMeshRenderer::RaycastMesh(const Physics::Ray& ray, float& outDistance)
{
	outDistance = 0.0f;
	if (!mMesh || !mShader.IsValid() || mSkinnedVertices.empty())
	{
		return false;
	}

	MeshRaycast::MeshRaycastInput input;
	// 画面に映っている形で選べるよう、モデルの元の頂点ではなく、描画に使ったスキニング済みの頂点で判定する。
	input.vertices = &mSkinnedVertices;
	input.indices = &mMesh->GetIndices();
	input.subsets = &mSubsets;
	// ポーズで変形した頂点はモデルの元の範囲からはみ出すため、範囲による除外は使わない。
	input.localBounds = nullptr;
	// 影だけを落とす部位は通常描画で送らず画面に見えないため、クリックで当たらないようにする。
	input.skippedMaterialName = mShadowOnlyMaterial;
	input.world = GetRenderWorldMatrix();
	return MeshRaycast::Raycast(ray, input, outDistance);
}

bool SkeletalMeshRenderer::IsPoseSourceOf(const Animator& animator) const
{
	return animator.IsUsingPoseSource(*mPoseSource);
}

const Animator* SkeletalMeshRenderer::FindPoseAnimator() const
{
	const Animator* animator = mOwner->GetComponent<Animator>();
	// 同じ GameObject の別モデル用の行列を渡すと、ボーンの番号とスキニング行列の対応が崩れる。
	if (!animator || !IsPoseSourceOf(*animator)) return nullptr;
	return animator;
}

void SkeletalMeshRenderer::CaptureRenderWorld()
{
	if (mTransform)
	{
		// 停止中や未計算のモデルも、描画途中のギズモで影と本体がずれないよう配置を先に確定する。
		mRenderWorld = mPoseSource->modelToOwner * mTransform->GetMutableWorldMatrix();
	}
}

void SkeletalMeshRenderer::SetLocalRenderMatrix(const Matrix& matrix)
{
	mLocalRenderMatrix = matrix;
	UpdatePoseCorrection();
}

/**
 * @details
 * - モデル固有の回転を、書き出し時の向きを補正する行列へ変換する
 * - キャラクターの見た目だけに使う配置を掛け、Animator と描画側で共有する
 */
void SkeletalMeshRenderer::UpdatePoseCorrection()
{
	const Matrix modelRotation = Matrix::CreateFromYawPitchRoll(
		DirectX::XMConvertToRadians(mModelRotationOffset.y),
		DirectX::XMConvertToRadians(mModelRotationOffset.x),
		DirectX::XMConvertToRadians(mModelRotationOffset.z));
	// 正面を補正してからモデルだけを配置することで、配置の指定元はモデルの書き出し向きを意識せずに済む。
	mPoseSource->modelToOwner = modelRotation * mLocalRenderMatrix;
}

/**
 * @details
 * - 描画設定とモデルの選択を反映し、現在のモデルに読み込みエラーがあれば原因を表示する
 * - 表示中のモデルのボーンマッピングを編集する欄を表示する
 * - Animator があればクリップのイベント編集欄を表示する
 */
void SkeletalMeshRenderer::DebugComponent()
{
	const Vector3 previousRotation = mModelRotationOffset;
	Component::DebugComponent();
	if (previousRotation != mModelRotationOffset) UpdatePoseCorrection();
	std::string selectedModelKey = mPendingModelKey.value_or(mCurrentModelKey);
	if (AssetSelectorGUI::Draw(
		"スケルタルモデル",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		// Inspector は影と本体の間に動くため、次の更新まではモデルとポーズの組を保持する。
		mPendingModelKey = std::move(selectedModelKey);
	}
	if (const char* error = GetModelLoadErrorMessage(mModelLoadStatus))
	{
		ImGui::TextWrapped("%s (%s)", error, mCurrentModelKey.c_str());
	}

	DrawHumanoidRigEditor();
	if (Animator* animator = mOwner->GetComponent<Animator>())
	{
		DrawAnimationEventEditor(*animator);
	}
	else
	{
		ImGui::TextDisabled("Animator がありません");
	}
}

/**
 * @details
 * - 現在のモデルの読み込み結果を取得し、未保存の候補や読み込みエラーを表示する。
 * - HumanBone の全役割に対してモデルのノードを選び、選択結果は編集中のボーンマッピングに入れる。
 * - Inspector の保存操作を受けて、編集中のボーンマッピングをファイルとモデルに反映する。
 */
void SkeletalMeshRenderer::DrawHumanoidRigEditor()
{
	if (!mMesh || !ImGui::CollapsingHeader("ボーンの役割")) return;
	const std::shared_ptr<const HumanoidRigAsset> asset = mMesh->GetHumanoidRigAsset();
	if (!asset) return;

	if (mRigDraft && mRigEditSource != asset)
	{
		// 別の Inspector が保存したボーンマッピングを、以前のボーンマッピングから作った編集内容で上書きしないようにする。
		ImGui::TextWrapped("このモデルのボーンマッピングが別の Inspector で更新されました。");
		if (ImGui::Button("編集を破棄して保存済みのボーンマッピングを表示"))
		{
			mRigDraft.reset();
			mRigSaveFailed = false;
		}
		return;
	}
	mRigEditSource = asset;

	const bool isSaved = asset->status == HumanoidRigFileStatus::Loaded;
	if (asset->status == HumanoidRigFileStatus::Failed)
	{
		ImGui::TextWrapped("ボーンマッピングの読み込みに失敗しました。モデルのボーン名から推測した候補を表示しています。");
	}
	else if (!isSaved)
	{
		ImGui::TextWrapped("このモデルには保存済みのボーンマッピングがありません。推測した候補を表示しています。");
	}

	bool hasUnresolvedNode = false;
	// 既存の日本語表示を保ちつつ、指や脚を含む全役割を編集できるよう列挙値を基準にする。
	for (const HumanBone role : EnumUtility::GetValues<HumanBone>())
	{
		const char* label = EnumUtility::GetName(role);
		for (const auto& [translatedRole, translatedLabel] : RigRoleLabels)
		{
			if (translatedRole == role)
			{
				label = translatedLabel;
				break;
			}
		}
		const HumanoidRig& rig = mRigDraft ? *mRigDraft : *asset->rig;
		const std::string* nodeName = rig.FindNodeName(role);
		if (!mRigDraft)
		{
			// 読み込んだ名前がモデルから引けない場合も、修正すべき役割と元の名前を Inspector に出す。
			const auto unresolved = asset->unresolvedNodes.find(role);
			if (unresolved != asset->unresolvedNodes.end()) nodeName = &unresolved->second;
		}
		std::string selection;
		if (nodeName) selection = *nodeName;
		const char* emptyLabel = isSaved || mRigDraft ? "未割り当て" : "推測候補なし";
		if (DrawRigRole(label, *mMesh, emptyLabel, selection))
		{
			if (!mRigDraft)
			{
				// 保存済みのボーンマッピングは複数の Animator が読むため、Inspector は専用のコピーを編集する。
				mRigDraft = *asset->rig;
				for (const auto& [unresolvedRole, name] : asset->unresolvedNodes)
					mRigDraft->SetNodeName(unresolvedRole, name);
			}
			mRigDraft->SetNodeName(role, selection);
			mRigSaveFailed = false;
		}
		if (!selection.empty() && !mMesh->HasUniqueNodeName(selection))
		{
			ImGui::TextWrapped("%s に記録されたノードをモデル内で特定できません。", label);
			hasUnresolvedNode = true;
		}
	}

	ImGui::BeginDisabled(hasUnresolvedNode || (isSaved && !mRigDraft));
	if (ImGui::Button("ボーンマッピングを保存"))
	{
		if (ResourceManager::SaveHumanoidRig(*mMesh, mRigDraft ? *mRigDraft : *asset->rig))
		{
			// 次の Inspector 描画から全インスタンスが共有する保存済みのボーンマッピングを表示する。
			mRigDraft.reset();
			mRigSaveFailed = false;
		}
		else
		{
			mRigSaveFailed = true;
		}
	}
	ImGui::EndDisabled();
	if (mRigSaveFailed) ImGui::TextWrapped("ボーンマッピングを保存できませんでした。%s", asset->filePath.c_str());
}

/**
 * @details
 * - 編集欄が閉じていれば終了し、クリップが未選択なら選択を促す
 * - クリップのイベントと現在時刻を表示し、タイムラインで指定された秒数を進行率に換算して再生位置を変える
 */
void SkeletalMeshRenderer::DrawAnimationEventEditor(Animator& animator)
{
	if (!ImGui::CollapsingHeader("アニメーションイベント"))
	{
		return;
	}

	// ブレンド中は切り替え先のクリップを取得し、そのイベントを編集する。
	const AnimationClip* clip = animator.GetBlender().GetClip();
	if (!clip)
	{
		ImGui::TextDisabled("イベントを編集するクリップを選んでください。");
		return;
	}

	// Play中はゲームが再生を進めているため、プレビュー再生はEdit・Pause中だけ切り替えられるようにする。
	const bool canPreviewPlay = !SceneManager::GetInstance().IsSimulationRunning();
	float requestedTime = 0.0f;
	if (mAnimationEventEditor.Draw(*clip, animator.GetAnimationTime(), canPreviewPlay, requestedTime))
	{
		// 再生位置の指定は進行率で行うため、タイムラインで選んだ秒数をクリップの長さで割って渡す。
		const float duration = static_cast<float>(clip->GetDurationSeconds());
		if (duration > 0.0f)
		{
			animator.SetAnimationPhase(requestedTime / duration);
		}
	}
}

/**
 * @details
 * - 登録プロパティから描画設定を取得する
 * - モデルのキーを追加する
 */
nlohmann::json SkeletalMeshRenderer::SaveComponent()
{
	nlohmann::json json = Component::SaveComponent();
	json["ModelPass"] = mPendingModelKey.value_or(mCurrentModelKey);
	return json;
}

/**
 * @details
 * - 指定されたモデルを準備する
 * - 描画プロパティを復元し、次のLateUpdateで使う配置を更新する
 */
void SkeletalMeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	// モデルを先に準備してから、保存されている描画設定を復元する。
	if (compJson.contains("ModelPass")) SetModel(compJson["ModelPass"].get<std::string>());
	mCastShadow = true;
	Component::LoadComponent(compJson);
	UpdatePoseCorrection();
	CaptureRenderWorld();
}
