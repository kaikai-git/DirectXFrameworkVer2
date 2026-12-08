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
#include "TwoBoneIK.h"
#include "imgui.h"
#include <algorithm>
#include <iostream>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief nodeがancestor自身か、その子孫かを親をたどって調べる
	 * @param mesh 階層を持つモデル
	 * @param ancestor 祖先の候補
	 * @param node 調べるノード
	 * @return ancestorの部分木に含まれる場合はtrue
	 */
	bool IsInSubtree(const SkeletalMesh& mesh, int ancestor, int node)
	{
		for (int current = node; current >= 0; current = mesh.GetParentNodeIndex(current))
		{
			if (current == ancestor)
			{
				return true;
			}
		}
		return false;
	}
}

/** @details
 * - 同じ GameObject で後から更新される部品がそのフレームの再生状態を参照できるよう、更新順を 0 にする
 * - 再生設定を登録し、モデルが先に追加されている場合は姿勢の入力を受け取る
 */
Animator::Animator(GameObject* owner) : Component(owner, 0)
{
	RegisterBoolProperty("Playing", "再生中", mPlaying);
	RegisterBoolProperty("Loop", "ループ再生", mLoop);
	RegisterFloatProperty("PlaybackSpeed", "再生速度", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);

	// モデルの持ち主が先に付いたときも入力を受け取れるよう、追加時に接続する。
	if (auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>())
	{
		renderer->ConnectAnimator(*this);
	}
}

/**
 * @details
 * - 入力を登録して以前の姿勢を破棄し、次の評価を新しいモデルの姿勢として区別する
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
	const auto source = mPoseSource.lock();
	return source && source->mesh;
}

/**
 * @details
 * - 現在接続されているモデルから対応表の読み込み結果を取得する。
 * - ファイルから読み込めた場合だけ、モデルが共有する対応表を返す。
 */
std::shared_ptr<const HumanoidRig> Animator::GetHumanoidRig() const
{
	const auto source = mPoseSource.lock();
	if (!source || !source->mesh) return nullptr;

	// Inspector の推測候補がゲーム中の IK などに使われないよう、保存済みの対応表だけを公開する。
	const auto asset = source->mesh->GetHumanoidRigAsset();
	if (!asset || asset->status != HumanoidRigFileStatus::Loaded) return nullptr;
	return asset->rig;
}

/**
 * @details
 * - モデルの持ち主が外れた場合は未評価の記録を返す
 * - モデル差し替え後の初回評価までは、旧モデルの時刻や骨を公開しない
 */
const PoseRecord& Animator::GetPoseRecord() const
{
	static const PoseRecord EmptyPose;
	const auto source = mPoseSource.lock();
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
 * - 骨の評価結果が未確定なら終了する
 * - 骨のルート空間の行列を、指定された配置でワールド空間に移す
 */
bool Animator::TryGetNodeWorldMatrix(const std::string& nodeName, Matrix& nodeToWorld, bool useEvaluatedPlacement) const
{
	const auto source = mPoseSource.lock();
	if (!source || !source->mesh || GetPoseRecord().serial == 0) return false;
	const int index = source->mesh->FindNodeIndex(nodeName);
	if (index < 0 || static_cast<size_t>(index) >= mNodePose.size()) return false;

	if (useEvaluatedPlacement)
	{
		// 攻撃時刻や描画と同じ配置が必要な呼び出し元には、評価時の変換を使う。
		nodeToWorld = mNodePose[index] * mPoseRecord.modelToWorld;
	}
	else
	{
		// ゲームの更新中は、前回の骨に現在の体の位置と回転を反映する。
		nodeToWorld = mNodePose[index] * source->mesh->GetGlobalInverse() * CalculateRenderWorldMatrix(*source);
	}
	return true;
}

/**
 * @details
 * - 指定の骨をワールド空間に移し、体の水平な正面が求まらない場合は終了する
 * - バインド姿勢を基準にした骨の正面を現在の姿勢へ移し、方向を単位ベクトルへそろえる
 */
bool Animator::TryGetNodeWorldPose(const std::string& nodeName, Vector3& position, Vector3& forward, bool useEvaluatedPlacement) const
{
	Matrix nodeToWorld;
	if (!mTransform || !TryGetNodeWorldMatrix(nodeName, nodeToWorld, useEvaluatedPlacement)) return false;

	const auto source = mPoseSource.lock();
	const auto& mesh = *source->mesh;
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
 * - クリップからルート空間の姿勢を求め、腕の補正と姿勢補正コンポーネントを順に掛ける
 * - 評価時の配置とクリップ時刻を記録する
 */
void Animator::EvaluatePose(float deltaTime, bool isRuntime)
{
	const auto source = mPoseSource.lock();
	if (!source || !source->mesh)
	{
		mPoseRecord = {};
		mLimbIKWeight = 0.0f;
		return;
	}

	if (source->modelRevision != mEvaluatedModelRevision)
	{
		mEvaluatedModelRevision = source->modelRevision;
		BreakPoseContinuity();
	}

	const auto& mesh = *source->mesh;
	mPoseRenderWorld = CalculateRenderWorldMatrix(*source);
	if (mTransform) mPoseBodyForward = mTransform->GetForward();
	mBlender.EvaluateLocalPose(mesh, mLocalPose);
	mesh.BuildModelPose(mLocalPose, mNodePose);

	// プレビューの指定はこの評価だけに使い、Pause で再利用するゲーム側の指定には書き戻さない。
	if (source->isLimbPreviewEnabled)
	{
		ApplyLimbIK(mesh, mPoseRenderWorld, mNodePose, source->previewWristOffset, std::clamp(source->previewWeight, 0.0f, 1.0f));
	}
	else
	{
		ApplyLimbIK(mesh, mPoseRenderWorld, mNodePose, mLimbIKWristOffset, mLimbIKWeight);
	}
	// 腕の補正で姿勢が変わってから、追加の補正に同じモデル・配置を渡す。
	const auto rig = GetHumanoidRig();
	PoseModifierContext context{mNodePose, mesh, rig.get(), mPoseRenderWorld, deltaTime, isRuntime};
	ApplyPoseModifiers(context);
	RecordPose(mesh);
}

/**
 * @details
 * - 完成した姿勢に通し番号を割り当て、骨のルート空間からワールドへの変換を記録する
 * - 現在のクリップの時刻と攻撃区間を写し、次の更新で再生時間が進んでも引けるようにする
 */
void Animator::RecordPose(const SkeletalMesh& mesh)
{
	mPoseRecord.serial = ++mPoseSerial;
	mPoseRecord.continuityId = mContinuityId;
	// 後から体が回転・移動しても、評価済みの骨は姿勢を評価した時点の位置に戻せるようにする。
	mPoseRecord.modelToWorld = mesh.GetGlobalInverse() * mPoseRenderWorld;
	const auto* clip = mBlender.GetClip();
	if (!clip)
	{
		mPoseRecord.currentClipTime.reset();
		return;
	}

	const int currentIndex = mBlender.GetTrackCount() - 1;
	auto& time = mPoseRecord.currentClipTime.emplace();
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

void Animator::SetLimbIK(const Vector3& wristOffset, float weight, const LimbIKSettings& settings)
{
	mPendingLimbIK = LimbIKRequest{Time::GetFrameNumber(), wristOffset, std::clamp(weight, 0.0f, 1.0f), settings};
}

/**
 * @details
 * - 腕の指定と必要な骨がそろっていなければ終了し、前腕の子孫への二重回転を除く
 * - 現在の関節位置をワールド空間へ移し、手首の目標を決めて上腕と前腕の回転を解く
 * - 肩から順に回して手首を目標へ近づけ、最後に手を元の向きへ戻す
 */
void Animator::ApplyLimbIK(const SkeletalMesh& mesh, const Matrix& modelToWorld, std::vector<Matrix>& nodePose,
	const Vector3& wristOffset, float weight)
{
	if (!mTransform || weight <= 0.0f)
	{
		return;
	}

	const int upperIndex = mesh.FindNodeIndex(mLimbIKSettings.upperNodeName);
	const int lowerIndex = mesh.FindNodeIndex(mLimbIKSettings.lowerNodeName);
	const int endIndex = mesh.FindNodeIndex(mLimbIKSettings.endNodeName);
	if (upperIndex < 0 || lowerIndex < 0 || endIndex < 0)
	{
		return;
	}

	int followerIndex = -1;
	if (!mLimbIKSettings.elbowFollowerNodeName.empty())
	{
		followerIndex = mesh.FindNodeIndex(mLimbIKSettings.elbowFollowerNodeName);
		// 前腕に付いた皮の一部がこの骨で動くため、見つからないまま前腕だけを回すと肘のあたりが裂ける。
		// 裂けた腕を見せるより、アニメーションのままにする。
		if (followerIndex < 0)
		{
			return;
		}
		// 前腕の子孫を指定すると、前腕の回転が親から伝わった上にもう一度掛かり、2倍回ってしまう。
		if (IsInSubtree(mesh, lowerIndex, followerIndex))
		{
			followerIndex = -1;
		}
	}

	// 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 手首をずらす量はワールド空間で与えられるため、IKもワールド空間で解く。
	const Matrix rootToWorld = mesh.GetGlobalInverse() * modelToWorld;
	const Matrix worldToRoot = rootToWorld.Invert();

	// 各ノードの姿勢行列の平行移動成分は、そのノードの付け根の位置になる。
	const Vector3 shoulder = (nodePose[upperIndex] * rootToWorld).Translation();
	const Vector3 elbow = (nodePose[lowerIndex] * rootToWorld).Translation();
	const Vector3 wrist = (nodePose[endIndex] * rootToWorld).Translation();

	// ずらす量に重みを掛けた点を目標にする。0ではアニメーションの手首、1ではずらし切った位置になり、
	// 呼び出し側は重みを滑らかに変えるだけで、手を合わせ始める・離すときの動きを作れる。
	const Vector3 target = wrist + wristOffset * weight;

	TwoBoneIKResult solved;
	if (!SolveTwoBoneIK(shoulder, elbow, wrist, target, mLimbIKSettings.maxReachRatio, solved))
	{
		return;
	}

	// IKの回転はワールド空間で求めてあるため、関節の位置を中心に回すワールドの変換を作り、
	// 「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直して、姿勢行列へ後から掛ける
	const auto rotateSubtree = [&](int nodeIndex, const Vector3& pivot, const Matrix& rotation)
		{
			// 関節を中心に回すため、関節を原点へ移してから回転し、元の位置へ戻す。
			const Matrix worldTransform = Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);
			mesh.TransformNodeSubtree(nodeIndex, rootToWorld * worldTransform * worldToRoot, nodePose);
		};

	// 肩を中心に上腕から先を回し、肘を新しい位置へ動かす。前腕・手・前腕と一緒に動く骨も子孫として一緒に回る。
	rotateSubtree(upperIndex, shoulder, solved.upperRotation);

	// 新しい肘を中心に前腕から先を回し、手首を目標へ合わせる。
	rotateSubtree(lowerIndex, solved.elbowPosition, solved.lowerRotation);
	// forearm_twist.Lのような骨は上腕の子で前腕の子ではないため、前腕の回転が伝わらない。
	// 前腕と同じ回転を掛けないと、その骨に付いた前腕の皮がアニメーションの位置に残り、肘のあたりが裂ける。
	if (followerIndex >= 0)
	{
		rotateSubtree(followerIndex, solved.elbowPosition, solved.lowerRotation);
	}

	// 手から先にも上腕と前腕の回転がそのまま伝わり、upperRotation * lowerRotation だけ傾いている。
	// 掌を家具の面に平らに付けたままにするため、手首を中心に逆の回転を掛け、アニメーションでのワールドの向きへ戻す。
	// 回転行列の逆行列は転置行列と等しいため、Invertより誤差の少ない転置を使う。
	const Matrix armRotation = solved.upperRotation * solved.lowerRotation;
	rotateSubtree(endIndex, solved.wristPosition, armRotation.Transpose());
}

/**
 * @details
 * - 所有者から有効な姿勢補正を集める。
 * - 補正の順番が小さいものから掛け、同じ順番ではコンポーネントの並びを保つ。
 */
void Animator::ApplyPoseModifiers(PoseModifierContext& context)
{
	// 毎回探し直すことで、Inspector や Prefab の編集で入れ替わったコンポーネントを参照できる。
	std::vector<IPoseModifier*> modifiers;
	for (auto* component : mOwner->SnapshotComponents())
	{
		if (component->IsEnabled())
		{
			if (auto* modifier = dynamic_cast<IPoseModifier*>(component)) modifiers.push_back(modifier);
		}
	}
	std::stable_sort(modifiers.begin(), modifiers.end(), [](const IPoseModifier* left, const IPoseModifier* right)
		{
			return left->GetPoseModifierOrder() < right->GetPoseModifierOrder();
		});
	for (auto* modifier : modifiers) modifier->ModifyPose(context);
}

void Animator::BreakPoseContinuity()
{
	++mContinuityId;
}

/** @details
 * - 登録名を保存し、クリップの先頭を指定の倍率で再生するよう設定する
 * - 切り替え前後の姿勢を区別し、次の後更新で新しい姿勢を計算するようにする
 */
void Animator::SetAnimation(const std::string& key, float speed)
{
	mAnimationKey = key;
	mBlender.Play(LoadAnimationClip(key), speed);
	BreakPoseContinuity();
}

/** @details
 * - 切り替え先の登録名を保存し、指定した秒数でクリップ間の補間を始める
 * - 切り替え前後の姿勢を区別し、次の後更新で補間結果を反映する
 */
void Animator::BlendToAnimation(const std::string& key, float duration, float speed)
{
	mAnimationKey = key;
	mBlender.CrossFade(LoadAnimationClip(key), duration, speed);
	BreakPoseContinuity();
}

/** @details
 * - 指定された進行率に再生位置を合わせる
 * - シーク前後の姿勢を区別し、次の後更新で指定位置の姿勢を反映する
 */
void Animator::SetAnimationPhase(float phase)
{
	mBlender.SetNormalizedTime(phase);
	BreakPoseContinuity();
}

/** @details
 * - 再生状態が同じなら、そのまま終了する
 * - 再生状態を切り替え、最後に描画した姿勢を保ったまま、切り替え前後を区別する
 */
void Animator::SetPlaying(bool playing)
{
	if (mPlaying == playing) return;
	mPlaying = playing;
	BreakPoseContinuity();
}

/** @details
 * - 登録名が空ならクリップ未選択として nullptr を返す
 * - 登録名からファイルのパスを求めて共有クリップを取得し、読み込みに失敗した場合は登録名を出力する
 */
std::shared_ptr<const AnimationClip> Animator::LoadAnimationClip(const std::string& animationKey)
{
	// 空の登録名はクリップ未選択の初期姿勢を表す。
	if (animationKey.empty()) return nullptr;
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

/** @details
 * - ゲームの経過時間と再生倍率でクリップを進める
 * - 通過したイベントを同じ GameObject の受け取り側へ通知する
 */
void Animator::UpdateRuntime()
{
	mBlender.Update(Time::GetDeltaTime(), mPlaybackSpeed, mPlaying, mLoop);
	DispatchAnimationEvents();
}

/**
 * @details
 * - 時間が進むときは今のフレームの最後の腕の指定を選び、指定がなければ元の動きに戻す
 * - 使わなかった指定も破棄し、完成した姿勢を記録する
 */
void Animator::LateUpdateRuntime(float deltaTime)
{
	const auto frame = Time::GetFrameNumber();
	if (deltaTime > 0.0f)
	{
		mLimbIKWeight = 0.0f;
		if (mPendingLimbIK && mPendingLimbIK->frame == frame)
		{
			mLimbIKWristOffset = mPendingLimbIK->offset;
			mLimbIKWeight = mPendingLimbIK->weight;
			mLimbIKSettings = std::move(mPendingLimbIK->settings);
		}
	}
	mPendingLimbIK.reset();
	EvaluatePose(deltaTime, true);
}

/**
 * @details
 * - ランタイム更新で消費されなかった腕の指定を次の Play に持ち越さないよう破棄する
 * - 最後に使った腕の目標と、編集後のモデルや体の配置から補正を含む姿勢を作る
 */
void Animator::LateUpdateEditor(float deltaTime)
{
	mPendingLimbIK.reset();
	EvaluatePose(deltaTime, false);
}

/** @details
 * - 通過したイベントがなければ、受け取り側を探さずに終了する
 * - 所有者からコンポーネントの更新順に受け取り側を集め、イベントごとにその順で通知する
 */
void Animator::DispatchAnimationEvents()
{
	const auto& firedEvents = mBlender.GetFiredEvents();
	if (firedEvents.empty()) return;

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
	auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh() || !skin->IsPreviewPlaying()) return;
	mBlender.Update(deltaTime, mPlaybackSpeed, true, mLoop);
	skin->PreviewPlaybackEvents(mBlender.GetFiredEvents());
}

/** @details
 * - 再生設定を編集し、再生と停止が切り替わった場合は姿勢の連続性を区切る
 * - 選んだクリップへ Play 中は補間して切り替え、Edit・Pause 中はすぐに切り替える
 * - 各トラックのクリップ名・時刻・重み・速度を表示する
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
	for (int trackIndex = 0; trackIndex < mBlender.GetTrackCount(); ++trackIndex)
	{
		const AnimationClip* clip = mBlender.GetTrackClip(trackIndex);
		ImGui::Text("%s  重み %.2f  時刻 %.2f  速度 x%.2f",
			clip ? clip->name.c_str() : "(初期姿勢)",
			mBlender.GetTrackWeight(trackIndex),
			mBlender.GetTrackTime(trackIndex),
			mBlender.GetTrackSpeed(trackIndex));
	}
}

/** @details
 * - 再生設定を登録プロパティから保存する
 * - シーンで選択したクリップの登録名を保存する
 */
nlohmann::json Animator::SaveComponent()
{
	auto data = Component::SaveComponent();
	data["AnimationPass"] = mAnimationKey;
	return data;
}

/** @details
 * - 登録プロパティから再生中・ループ・共通の速度を復元する
 * - 登録名があればそのクリップに切り替え、登録名がない場合も次の後更新で姿勢を更新する
 */
void Animator::LoadComponent(const nlohmann::json& data)
{
	Component::LoadComponent(data);
	if (data.contains("AnimationPass")) SetAnimation(data.at("AnimationPass").get<std::string>());
	else BreakPoseContinuity();
}
