#include "Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "IAnimationEventReceiver.h"
#include "IPoseModifier.h"
#include "Physics/MathUtility.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "System/Animation/HumanoidRig.h"
#include "System/Animation/LookAtSolver.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include "imgui.h"
#include <algorithm>
#include <iostream>

using namespace DirectX::SimpleMath;

/** @details
 * - 同じ GameObject で後から更新されるコンポーネントがそのフレームの再生状態を参照できるよう、更新順を 0 にする
 * - 再生設定を登録し、モデルが先に追加されている場合はポーズの入力を受け取る
 */
Animator::Animator(GameObject* owner) : Component(owner, 0)
{
	RegisterBoolProperty("Playing", "再生中", mPlaying);
	RegisterBoolProperty("Loop", "ループ再生", mLoop);
	RegisterFloatProperty("PlaybackSpeed", "再生速度", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);

	// モデルの所有者が先に付いたときも入力を受け取れるよう、追加時に接続する。
	if (SkeletalMeshRenderer* renderer = mOwner->GetComponent<SkeletalMeshRenderer>())
	{
		renderer->ConnectAnimator(*this);
	}
}

/**
 * @details
 * - 入力を登録して以前のポーズを破棄し、次の計算を新しいモデルのポーズとして区別する
 */
bool Animator::ConnectPoseSource(const std::shared_ptr<const AnimationPoseSource>& source)
{
	//今の接続が生きているなら、別のモデルに接続し直さずに終わる
	if (!mPoseSource.expired()) return false;

	mPoseSource = source;
	mPoseRecord = {};
	mEvaluatedModelRevision = 0;
	BreakPoseContinuity();
	return true;
}

bool Animator::IsUsingPoseSource(const AnimationPoseSource& source) const
{
	return mPoseSource.lock().get() == &source;
}

bool Animator::HasSkeleton() const
{
	const std::shared_ptr<const AnimationPoseSource> source = mPoseSource.lock();
	return source && source->mesh;
}

/**
 * @details
 * - 現在接続されているモデルからボーンマッピングの読み込み結果を取得する。
 * - ファイルから読み込めた場合だけ、モデルが共有するボーンマッピングを返す。
 */
std::shared_ptr<const HumanoidRig> Animator::GetHumanoidRig() const
{
	//lock:、参照先のオブジェクトがまだ存在している場合に、一時的に shared_ptr を取得する
	const std::shared_ptr<const AnimationPoseSource> source = mPoseSource.lock();
	if (!source || !source->mesh) return nullptr;

	// Inspector の推測候補がゲーム中の IK などに使われないよう、保存済みのボーンマッピングだけを公開する。
	const std::shared_ptr<const HumanoidRigAsset> asset = source->mesh->GetHumanoidRigAsset();
	if (!asset || asset->status != HumanoidRigFileStatus::Loaded) return nullptr;
	return asset->rig;
}

/**
 * @details
 * - モデルの所有者が外れた場合は未計算の記録を返す
 * - モデル差し替え後の初回計算までは、旧モデルの時刻やボーンを公開しない
 */
const PoseRecord& Animator::GetPoseRecord() const
{
	static const PoseRecord EmptyPose;
	const std::shared_ptr<const AnimationPoseSource> source = mPoseSource.lock();
	if (!source || !source->mesh || source->modelRevision != mEvaluatedModelRevision) return EmptyPose;
	return mPoseRecord;
}

const std::vector<Matrix>* Animator::GetFinalPose() const
{
	if (GetPoseRecord().serial == 0) return nullptr;
	return &mNodePose;
}

/**
 * @details
 * - ボーンの計算結果が未確定なら終了する
 * - ボーンのルート空間の行列を、指定された配置でワールド空間に移す
 */
bool Animator::TryGetNodeWorldMatrix(const std::string& nodeName, Matrix& nodeToWorld, bool useEvaluatedPlacement) const
{
	const std::shared_ptr<const AnimationPoseSource> source = mPoseSource.lock();
	if (!source || !source->mesh || GetPoseRecord().serial == 0) return false;
	const int index = source->mesh->FindNodeIndex(nodeName);
	if (index < 0 || static_cast<size_t>(index) >= mNodePose.size()) return false;

	if (useEvaluatedPlacement)
	{
		// 攻撃時刻や描画と同じ配置が必要な呼び出し元には、計算時の変換を使う。
		nodeToWorld = mNodePose[index] * mPoseRecord.modelToWorld;
	}
	else
	{
		// ゲームの更新中は、前回のボーンに現在の体の位置と回転を反映する。
		nodeToWorld = mNodePose[index] * source->mesh->GetGlobalInverse() * CalculateRenderWorldMatrix(*source);
	}
	return true;
}

/**
 * @details
 * - 指定のボーンをワールド空間に移し、体の水平な正面が求まらない場合は終了する
 * - バインドポーズを基準にしたボーンの正面を現在のポーズへ移し、方向を単位ベクトルへそろえる
 */
bool Animator::TryGetNodeWorldPose(const std::string& nodeName, Vector3& position, Vector3& forward, bool useEvaluatedPlacement) const
{
	Matrix nodeToWorld;
	if (!mTransform || !TryGetNodeWorldMatrix(nodeName, nodeToWorld, useEvaluatedPlacement)) return false;

	const std::shared_ptr<const AnimationPoseSource> source = mPoseSource.lock();
	const SkeletalMesh& mesh = *source->mesh;
	Matrix rootToWorld = mPoseRecord.modelToWorld;
	Vector3 bodyForward = mPoseBodyForward;
	if (!useEvaluatedPlacement)
	{
		rootToWorld = mesh.GetGlobalInverse() * CalculateRenderWorldMatrix(*source);
		bodyForward = mTransform->GetForward();
	}
	if (!MathUtility::TryGetHorizontalDirection(bodyForward, bodyForward)) return false;

	const int index = mesh.FindNodeIndex(nodeName);
	position = nodeToWorld.Translation();
	forward = Vector3::TransformNormal(LookAtSolver::CalculateNodeLocalForward(mesh, index, bodyForward, rootToWorld.Invert()), nodeToWorld);
	// 体の縮尺が掛かっていても、視野角の比較では方向だけが必要になる。
	if (forward.LengthSquared() <= MathUtility::ZeroEpsilon) return false;
	forward.Normalize();
	return true;
}

/**
 * @details
 * - モデルの差し替えを確認し、有効なモデルがなければ記録を空にする
 * - クリップからルート空間のポーズを求め、ポーズ補正コンポーネントを順に掛ける
 * - 計算時の配置とクリップ時刻を記録する
 */
void Animator::EvaluatePose(float deltaTime, bool isRuntime)
{
	const std::shared_ptr<const AnimationPoseSource> source = mPoseSource.lock();
	if (!source || !source->mesh)
	{
		mPoseRecord = {};
		return;
	}

	if (source->modelRevision != mEvaluatedModelRevision)
	{
		mEvaluatedModelRevision = source->modelRevision;
		BreakPoseContinuity();
	}

	const SkeletalMesh& mesh = *source->mesh;
	mPoseRenderWorld = CalculateRenderWorldMatrix(*source);
	if (mTransform) mPoseBodyForward = mTransform->GetForward();
	mBlender.EvaluateLocalPose(mesh, mLocalPose);
	mesh.BuildModelPose(mLocalPose, mNodePose);

	const std::shared_ptr<const HumanoidRig> rig = GetHumanoidRig();
	PoseModifierContext context{mNodePose, mesh, rig.get(), mPoseRenderWorld, deltaTime, isRuntime};
	ApplyPoseModifiers(context);
	RecordPose(mesh);
}

/**
 * @details
 * - 最終ポーズに通し番号を割り当て、ボーンのルート空間からワールドへの変換を記録する
 * - 現在のクリップの時刻と攻撃区間を写し、次の更新で再生時間が進んでも引けるようにする
 */
void Animator::RecordPose(const SkeletalMesh& mesh)
{
	mPoseRecord.serial = ++mPoseSerial;
	mPoseRecord.continuityId = mContinuityId;
	// 後から体が回転・移動しても、計算済みのボーンはポーズを計算した時点の位置に戻せるようにする。
	mPoseRecord.modelToWorld = mesh.GetGlobalInverse() * mPoseRenderWorld;
	const AnimationClip* clip = mBlender.GetClip();
	if (!clip)
	{
		mPoseRecord.currentClipTime.reset();
		return;
	}

	const int currentIndex = mBlender.GetTrackCount() - 1;
	PosedClipTime& time = mPoseRecord.currentClipTime.emplace();
	time.clipKey = clip->key;
	time.clipDuration = static_cast<float>(clip->GetDurationSeconds());
	time.clipTime = mBlender.GetTime();
	time.playbackTime = mBlender.GetPlaybackTime();
	time.weight = mBlender.GetTrackWeight(currentIndex);
	time.isLooping = mLoop;
	time.hasReachedEnd = !time.isLooping && mBlender.HasTrackReachedEnd(currentIndex);
	if (clip->events) time.hitboxRange = clip->events->GetHitboxRange();
}


Matrix Animator::CalculateRenderWorldMatrix(const AnimationPoseSource& source) const
{
	if (!mTransform) return Matrix::Identity;
	// 行ベクトルへ右から掛けるため、モデルの正面と配置を補正してから所有者のワールド空間へ移す。
	return source.modelToOwner * mTransform->GetMutableWorldMatrix();
}

/**
 * @details
 * - 所有者から有効なポーズ補正を集める。
 * - 補正の順番が小さいものから掛け、同じ順番ではコンポーネントの並びを保つ。
 */
void Animator::ApplyPoseModifiers(PoseModifierContext& context)
{
	// 毎回探し直すことで、Inspector や Prefab の編集で入れ替わったコンポーネントを参照できる。
	std::vector<IPoseModifier*> modifiers;
	for (Component* component : mOwner->SnapshotComponents())
	{
		if (component->IsEnabled())
		{
			if (IPoseModifier* modifier = dynamic_cast<IPoseModifier*>(component)) modifiers.push_back(modifier);
		}
	}
	std::stable_sort(modifiers.begin(), modifiers.end(), [](const IPoseModifier* left, const IPoseModifier* right)
		{
			return left->GetPoseModifierOrder() < right->GetPoseModifierOrder();
		});
	for (IPoseModifier* modifier : modifiers) modifier->ModifyPose(context);
}

void Animator::BreakPoseContinuity()
{
	++mContinuityId;
}

/** @details
 * - キーを保存し、クリップの先頭を指定の倍率で再生するよう設定する
 * - 切り替え前後のポーズを区別し、次のLateUpdateで新しいポーズを計算するようにする
 */
void Animator::SetAnimation(const std::string& key, float speed)
{
	mAnimationKey = key;
	mBlender.Play(LoadAnimationClip(key), speed);
	BreakPoseContinuity();
}

/** @details
 * - 切り替え先のキーを保存し、指定した秒数でクリップ間の補間を始める
 * - 切り替え前後のポーズを区別し、次のLateUpdateで補間結果を反映する
 */
void Animator::BlendToAnimation(const std::string& key, float duration, float speed)
{
	mAnimationKey = key;
	mBlender.CrossFade(LoadAnimationClip(key), duration, speed);
	BreakPoseContinuity();
}

/** @details
 * - 指定された進行率に再生位置を合わせる
 * - シーク前後のポーズを区別し、次のLateUpdateで指定位置のポーズを反映する
 */
void Animator::SetAnimationPhase(float phase)
{
	mBlender.SetNormalizedTime(phase);
	BreakPoseContinuity();
}

/** @details
 * - 再生状態が同じなら、そのまま終了する
 * - 再生状態を切り替え、最後に描画したポーズを保ったまま、切り替え前後を区別する
 */
void Animator::SetPlaying(bool playing)
{
	if (mPlaying == playing) return;
	mPlaying = playing;
	BreakPoseContinuity();
}

/** @details
 * - キーが空ならクリップ未選択として nullptr を返す
 * - キーからファイルのパスを求めて共有クリップを取得し、読み込みに失敗した場合はキーを出力する
 */
std::shared_ptr<const AnimationClip> Animator::LoadAnimationClip(const std::string& animationKey)
{
	// 空のキーはクリップ未選択の初期ポーズを表す。
	if (animationKey.empty()) return nullptr;
	const std::string animationPath =
		AssetRegistry::GetInstance().GetAnimationPath(animationKey);
	// キーデータは共有し、切替時の同期インポートと全キーのコピーを避ける。
	std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(animationPath);
	if (!clip)
	{
		std::cerr << "Animation not found: " << animationKey << std::endl;
	}
	return clip;
}

/** @details
 * - ゲームの経過時間と再生倍率でクリップを進める
 * - 通過したイベントを同じ GameObject のリスナーへ通知する
 */
void Animator::UpdateRuntime()
{
	mBlender.Update(Time::GetDeltaTime(), mPlaybackSpeed, mPlaying, mLoop);
	DispatchAnimationEvents();
}

void Animator::LateUpdateRuntime(float deltaTime)
{
	EvaluatePose(deltaTime, true);
}

void Animator::LateUpdateEditor(float deltaTime)
{
	EvaluatePose(deltaTime, false);
}

/** @details
 * - 通過したイベントがなければ、リスナーを探さずに終了する
 * - 所有者からコンポーネントの更新順にリスナーを集め、イベントごとにその順で通知する
 */
void Animator::DispatchAnimationEvents()
{
	const std::vector<AnimationEventInfo>& firedEvents = mBlender.GetFiredEvents();
	if (firedEvents.empty()) return;

	// リスナーのポインタを保持すると、Componentが削除されたときに無効なポインタが残るため、発火したフレームごとに探し直す。
	std::vector<IAnimationEventReceiver*> receivers;
	for (Component* component : mOwner->SnapshotComponents())
	{
		if (IAnimationEventReceiver* receiver = dynamic_cast<IAnimationEventReceiver*>(component))
		{
			receivers.push_back(receiver);
		}
	}

	for (const AnimationEventInfo& info : firedEvents)
	{
		for (IAnimationEventReceiver* receiver : receivers)
		{
			receiver->OnAnimationEvent(info);
		}
	}
}

/** @details
 * - 有効なモデルでInspectorのプレビューが再生中かを確認する
 * - 編集用の時間で進め、通過した音を試聴する
 */
void Animator::UpdateEditor(float deltaTime)
{
	SkeletalMeshRenderer* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh() || !skin->IsPreviewPlaying()) return;
	mBlender.Update(deltaTime, mPlaybackSpeed, true, mLoop);
	skin->PreviewPlaybackEvents(mBlender.GetFiredEvents());
}

/** @details
 * - 再生設定を編集し、再生と停止が切り替わった場合はポーズの連続性を区切る
 * - 選んだクリップへ Play 中は補間して切り替え、Edit・Pause 中はすぐに切り替える
 * - 各トラックのクリップ名・時刻・ウェイト・速度を表示する
 */
void Animator::DebugComponent()
{
	const bool wasPlaying = mPlaying;
	Component::DebugComponent();
	if (wasPlaying != mPlaying) BreakPoseContinuity();
	ImGui::DragFloat("プレビューのクロスフェード時間 (秒)", &mDebugCrossFadeSeconds, 0.01f, 0.0f, 2.0f, "%.2f 秒");
	std::string selectedAnimationKey = mAnimationKey;
	if (AssetSelectorGUI::Draw(
		"アニメーション",
		selectedAnimationKey,
		AssetRegistry::GetInstance().GetAnimationMap()))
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

	// どのクリップがどのウェイトでブレンドされているかを表示し、遷移時間の調整に使う。末尾が現在のクリップ。
	for (int trackIndex = 0; trackIndex < mBlender.GetTrackCount(); ++trackIndex)
	{
		const AnimationClip* clip = mBlender.GetTrackClip(trackIndex);
		ImGui::Text("%s  ウェイト %.2f  時刻 %.2f  速度 x%.2f",
			clip ? clip->name.c_str() : "(初期ポーズ)",
			mBlender.GetTrackWeight(trackIndex),
			mBlender.GetTrackTime(trackIndex),
			mBlender.GetTrackSpeed(trackIndex));
	}
}

/** @details
 * - 再生設定を登録プロパティから保存する
 * - シーンで選択したクリップのキーを保存する
 */
nlohmann::json Animator::SaveComponent()
{
	nlohmann::json data = Component::SaveComponent();
	data["AnimationPass"] = mAnimationKey;
	return data;
}

/** @details
 * - 登録プロパティから再生中・ループ・共通の速度を復元する
 * - キーがあればそのクリップに切り替え、キーがない場合も次のLateUpdateでポーズを更新する
 */
void Animator::LoadComponent(const nlohmann::json& data)
{
	Component::LoadComponent(data);
	if (data.contains("AnimationPass")) SetAnimation(data.at("AnimationPass").get<std::string>());
	else BreakPoseContinuity();
}
