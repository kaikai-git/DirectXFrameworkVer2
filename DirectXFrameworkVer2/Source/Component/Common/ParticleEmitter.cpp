#include "ParticleEmitter.h"
#include "System/GameLoop/GameTime.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
#include "Physics/Physics.h"
#include "Physics/PhysicsQuery.h"
#include "Physics/RandomUtility.h"
#include "Render/Particle/ParticleEffectLibrary.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>

using DirectX::SimpleMath::Vector3;

namespace
{
	// 処理落ちやEdit中のギズモ操作で大きく動いたフレームでも、パーティクルが塊で大量に出ないよう、1フレームに出す数の上限とする。
	constexpr int MaxEmitPerFrame = 128;
	// 同時に存在できるパーティクルの数の上限。Inspectorの誤入力で巨大な領域を確保しないようにする。
	constexpr int MaxParticleCapacity = 4096;
	// 発生元が床へわずかに埋まっていても床を見つけられるよう、この高さだけ上からレイを飛ばす。
	constexpr float FloorRayStartHeight = 1.0f;
	// 発生元からこの距離より下の床は、パーティクルが届く前に寿命が尽きるとみなして探さない。
	constexpr float FloorSearchDistance = 100.0f;
	// 発生方向の確認用に表示する線の長さ（ワールド単位）。
	constexpr float DebugDirectionLength = 3.0f;
	// Inspectorの「Burst」ボタンでBurst Countが0のときに出す数。まとめ出しを設定していない発生元でも見た目を確かめられるようにする。
	constexpr int DefaultManualBurstCount = 10;
}

ParticleEmitter::ParticleEmitter(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
	, mSystem(static_cast<std::size_t>(mMaxParticles))
{
	// 設定名はInspectorでは一覧から選ばせるため、保存だけを登録して文字列の入力欄は出さない。
	RegisterStringProperty("Effect", "エフェクト", mEffectName, PropertyFlags::Serialize);
	RegisterBoolProperty("PlayOnStart", "開始時に再生", mPlayOnStart);
	RegisterBoolProperty("PreviewInEdit", "エディターでプレビュー", mPreviewInEdit);
	RegisterFloatProperty("RatePerSecond", "発生数 (/秒)", mRatePerSecond, 0.5f, 0.0f, 1000.0f);
	RegisterFloatProperty("RatePerDistance", "発生数 (/距離)", mRatePerDistance, 0.05f, 0.0f, 100.0f);
	RegisterIntProperty("BurstCount", "バースト数", mBurstCount, 1.0f, 0, MaxEmitPerFrame);
	RegisterFloatProperty("BurstInterval", "バースト間隔", mBurstInterval, 0.05f, 0.0f, 60.0f);
	RegisterFloatProperty("ShapeRadius", "発生半径", mShapeRadius, 0.05f, 0.0f, 100.0f);
	RegisterVector3Property("Direction", "向き", mDirection, 0.01f, -1.0f, 1.0f);
	RegisterFloatProperty("InheritVelocity", "速度を継承", mInheritVelocity, 0.01f, -5.0f, 5.0f);
	RegisterIntProperty("MaxParticles", "最大パーティクル数", mMaxParticles, 1.0f, 1, MaxParticleCapacity);
	RegisterBoolProperty("DestroyWhenFinished", "終了時に削除", mDestroyWhenFinished);
	RegisterIntProperty("ParticleCount", "パーティクル数", mDebugParticleCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
}

void ParticleEmitter::StartRuntime()
{
	ResetEmission();
	mIsPlaying = false;
	if (mPlayOnStart)
	{
		Play();
	}
}

void ParticleEmitter::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	Simulate(deltaTime, mIsPlaying);
	// 使い捨ての発生元は、パーティクルが残っている間に消すと飛んでいる途中のパーティクルまで消えるため、全て消えてから破棄する。
	if (mDestroyWhenFinished && mOwner && IsFinished())
	{
		mOwner->Destroy();
	}
}

/**
 * @details
 * - Playから初めてPauseに入った場合は、飛んでいるパーティクルと発生の記録を保持する
 * - Editを開始する場合は、前回のパーティクルを破棄して発生を止める
 */
void ParticleEmitter::StartEditor()
{
	if (!SceneManager::GetInstance().IsEditMode()) return;
	ResetEmission();
	mIsPlaying = false;
}

void ParticleEmitter::UpdateEditor(float deltaTime)
{
	// Pause中もここが呼ばれるが、ゲームの時間が止まっているのでパーティクルも止めたままにする。
	if (!SceneManager::GetInstance().IsEditMode())
	{
		return;
	}
	Simulate(deltaTime, mPreviewInEdit);
}

void ParticleEmitter::Play()
{
	mIsPlaying = true;
	mEmitBudget = 0.0f;
	mBurstTimer = 0.0f;
	Emit(mBurstCount);
}

void ParticleEmitter::Emit(int count)
{
	if (mTransform) EmitAt(count, mTransform->GetWorldPosition());
}

/**
 * @details
 * - 有効な発生数と位置を受け付け、パーティクル設定を準備する
 * - 発生元の位置を動かさず、渡された着水点などを中心にパーティクルを出す
 */
void ParticleEmitter::EmitAt(int count, const Vector3& position)
{
	if (count <= 0 || !mTransform || !MathUtility::IsFinite(position))
	{
		return;
	}
	EnsureEffect();
	EmitBatch(count, position, Vector3::Zero, Vector3::Zero);
}

void ParticleEmitter::EnsureEffect()
{
	if (!mEffect || mEffectName != mLoadedEffectName)
	{
		mLoadedEffectName = mEffectName;
		mEffect = ParticleEffectLibrary::GetInstance().Get(mEffectName);
		mSystem.SetEffect(mEffect);
	}
	const std::size_t capacity = static_cast<std::size_t>(std::clamp(mMaxParticles, 1, MaxParticleCapacity));
	if (mSystem.GetCapacity() != capacity)
	{
		mSystem.SetCapacity(capacity);
	}
}

/**
 * @brief 発生元の移動とパーティクルの寿命を進め、経過時間がなければ発生の端数も保持する
 * @param deltaTime 経過時間（秒）
 * @param allowEmission 新しいパーティクルの発生を許すか
 */
void ParticleEmitter::Simulate(float deltaTime, bool allowEmission)
{
	const float dt = MathUtility::FiniteOr(deltaTime, 0.0f);
	// 時間が進んでいなければ、次の移動の基準位置も発生数の端数も消費しない。
	if (dt <= 0.0f) return;

	EnsureEffect();
	// 新しいパーティクルより先に既存のパーティクルを動かし、出たフレームのパーティクルが1フレーム分進んだ位置から始まらないようにする。
	mSystem.Update(dt);

	if (!mTransform)
	{
		mDebugParticleCount = static_cast<int>(mSystem.GetParticles().size());
		return;
	}
	const Vector3 position = mTransform->GetWorldPosition();
	Vector3 frameMove = Vector3::Zero;
	Vector3 velocity = Vector3::Zero;
	if (mHasPreviousPosition)
	{
		frameMove = position - mPreviousPosition;
		velocity = frameMove / dt;
	}

	if (allowEmission)
	{
		const float distance = frameMove.Length();
		mEmitBudget += (std::max)(mRatePerSecond, 0.0f) * dt + (std::max)(mRatePerDistance, 0.0f) * distance;
		const int count = (std::min)(static_cast<int>(mEmitBudget), MaxEmitPerFrame);
		// 上限で出せなかった分は捨て、処理落ちの後に何フレームも多く出し続けないようにする。
		mEmitBudget = (std::min)(mEmitBudget - static_cast<float>(count), 1.0f);
		EmitBatch(count, position, frameMove, velocity);

		if (mBurstInterval > 0.0f)
		{
			mBurstTimer += dt;
			// 処理落ちで何回分も過ぎていても、まとめ出しを何回も重ねると塊が目立つため1回だけ出して残りは捨てる。
			if (mBurstTimer >= mBurstInterval)
			{
				mBurstTimer = std::fmod(mBurstTimer, mBurstInterval);
				EmitBatch(mBurstCount, position, Vector3::Zero, velocity);
			}
		}
	}
	else
	{
		// 止めている間に端数を持ち越すと、再開した瞬間に溜まった分がまとめて出るため捨てる。
		mEmitBudget = 0.0f;
	}

	mPreviousPosition = position;
	mHasPreviousPosition = true;
	mDebugParticleCount = static_cast<int>(mSystem.GetParticles().size());
}

void ParticleEmitter::EmitBatch(int count, const Vector3& position, const Vector3& frameMove, const Vector3& velocity)
{
	if (count <= 0 || !mEffect || !mTransform)
	{
		return;
	}

	// 向きの軸はローカル空間で持ち、発生元を回転させれば飛ぶ向きも一緒に回るようにする。
	const Vector3 direction = Vector3::Transform(mDirection, mTransform->GetWorldRotation());
	// 床の高さはまとめて出すパーティクルで共通にし、パーティクルごとにレイを飛ばさずに済ませる。
	const float floorHeight = mEffect->collideWithFloor ? FindFloorHeight(position) : ParticleSystem::NoFloor;
	const Vector3 inherited = velocity * MathUtility::FiniteOr(mInheritVelocity, 0.0f);
	const float radius = (std::max)(MathUtility::FiniteOr(mShapeRadius, 0.0f), 0.0f);

	mHasEmitted = true;
	for (int index = 0; index < count; ++index)
	{
		// このフレームに発生元が通った線分上へ散らし、速く動く発生元やフレームレートが低い場合でもパーティクルが1点から塊で出ないようにする。
		Vector3 spawnPosition = position - frameMove * RandomUtility::Float01();
		if (radius > 0.0f)
		{
			// 全方向の円錐から向きを選び、半径は体積で一様になるよう乱数の3乗根を掛けて、球の中心にパーティクルが集まらないようにする。
			const Vector3 offsetDirection = ParticleSystem::CalculateConeDirection(
				Vector3::Up, DirectX::XM_PI, RandomUtility::Float01(), RandomUtility::Float01());
			spawnPosition += offsetDirection * (radius * std::cbrt(RandomUtility::Float01()));
		}
		mSystem.Emit(spawnPosition, direction, floorHeight, inherited);
	}
}

float ParticleEmitter::FindFloorHeight(const Vector3& position) const
{
	// 発生元より少し上から、床を探す距離の分だけ下へ届くレイを飛ばす。自分自身のColliderには当てない。
	const Physics::Ray floorRay{ position + Vector3::Up * FloorRayStartHeight, Vector3::Down, FloorRayStartHeight + FloorSearchDistance };
	// 無視するGameObjectが指定されていれば、自分の代わりにそちらを除外する。
	// 指定されるのはSpawnBurstで作った発生元だけで、その発生元はColliderを持たないため、自分を除外しなくても当たらない。
	GameObject* ignoredRoot = mFloorIgnoredRoot.Get();
	if (!ignoredRoot)
	{
		ignoredRoot = mOwner;
	}
	Physics::RaycastHit hit = Physics::Raycast(floorRay, ignoredRoot);
	// レイの始点がColliderの内側にあると、距離0で当たる。蛇口まで覆う流しの箱の中に置いた肉のように、
	// Colliderが見た目より大きく発生元を包んでいる場合で、その面は見た目の床と一致しない。
	// 始点の高さを床にすると、パーティクルが落ち始めた瞬間に空中の面で止まるため、包んでいるColliderを外してその下の床を探し直す。
	// 流しの上で落ちたパーティクルは流しの中へ隠れ、流しの外まで飛んだパーティクルは部屋の床に残る。
	if (hit.isHit && hit.distance <= MathUtility::ZeroEpsilon && hit.hitObject)
	{
		hit = Physics::Raycast(floorRay, PhysicsQueryFilter{ ignoredRoot, hit.hitObject, AllLayerMask });
	}
	if (!hit.isHit)
	{
		return ParticleSystem::NoFloor;
	}
	// 別のColliderにも包まれていて床の高さを決められない場合は、空中で止めるよりよいため、床で止めずに寿命まで落とす。
	if (hit.distance <= MathUtility::ZeroEpsilon)
	{
		return ParticleSystem::NoFloor;
	}
	return floorRay.origin.y - hit.distance;
}

void ParticleEmitter::ResetEmission()
{
	mSystem.Clear();
	mEmitBudget = 0.0f;
	mBurstTimer = 0.0f;
	mHasPreviousPosition = false;
	mHasEmitted = false;
	mDebugParticleCount = 0;
}

bool ParticleEmitter::IsFinished() const
{
	// 名前に使えない文字が入っていて設定を取得できない場合は、待ってもパーティクルは出ないため終わったものとして扱う。
	if (!mEffect)
	{
		return true;
	}
	if (!mHasEmitted || !mSystem.GetParticles().empty())
	{
		return false;
	}
	// 止めてあるか、時間・移動距離・一定間隔のどれでも新しく出さない設定なら、これ以上パーティクルは増えない。
	const bool canEmitMore = mRatePerSecond > 0.0f || mRatePerDistance > 0.0f || (mBurstInterval > 0.0f && mBurstCount > 0);
	return !mIsPlaying || !canEmitMore;
}

ParticleEmitter* ParticleEmitter::SpawnBurst(
	const std::string& effectName,
	const Vector3& position,
	const Vector3& direction,
	int count,
	float shapeRadius,
	GameObject* floorIgnoredRoot)
{
	SceneManager& sceneManager = SceneManager::GetInstance();
	// Edit中に作るとPlayされないまま残り、シーンを保存したときに使い捨てのGameObjectまで保存されてしまうため、Play・Pause中に限る。
	if (count <= 0 || !sceneManager.IsRuntimeSession() || !sceneManager.GetCurrentScene())
	{
		return nullptr;
	}

	GameObject* object = GameObject::Instantiate("Particle_" + effectName);
	if (!object || !object->GetTransform())
	{
		return nullptr;
	}
	object->GetTransform()->SetWorldPosition(position);

	ParticleEmitter* emitter = object->AddComponent<ParticleEmitter>();
	emitter->mEffectName = effectName;
	// シーンへ加わったときのStartRuntimeでPlayさせ、その時点の位置からBurst Countの分を1回だけ出す。
	// 作った直後に出すと、加わる前に呼ばれるStartRuntimeがパーティクルを捨ててしまうため、出すのはPlayに任せる。
	emitter->mPlayOnStart = true;
	emitter->mPreviewInEdit = false;
	emitter->mRatePerSecond = 0.0f;
	emitter->mRatePerDistance = 0.0f;
	emitter->mBurstCount = (std::min)(count, MaxParticleCapacity);
	emitter->mBurstInterval = 0.0f;
	emitter->mShapeRadius = (std::max)(MathUtility::FiniteOr(shapeRadius, 0.0f), 0.0f);
	// 作ったGameObjectは回転させていないため、ローカルの向きの軸がそのままワールドの向きになる。
	emitter->mDirection = direction;
	emitter->mMaxParticles = (std::max)(emitter->mBurstCount, 1);
	emitter->mDestroyWhenFinished = true;
	emitter->mFloorIgnoredRoot.Set(floorIgnoredRoot);
	return emitter;
}

void ParticleEmitter::DrawTransparent(Renderer* renderer)
{
	if (!IsEnabled())
	{
		return;
	}
	mSystem.Draw(renderer);
}

void ParticleEmitter::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mTransform)
	{
		return;
	}
	const Vector3 position = mTransform->GetWorldPosition();
	Vector3 direction = Vector3::Transform(mDirection, mTransform->GetWorldRotation());
	if (direction.LengthSquared() > MathUtility::ZeroEpsilon)
	{
		direction.Normalize();
		DebugLine line;
		line.start = position;
		line.end = position + direction * DebugDirectionLength;
		line.color = Vector3(1.0f, 0.8f, 0.2f);
		DebugDraw::AddLine(line);
	}
	if (mShapeRadius > 0.0f)
	{
		DebugDraw::AddSphere(position, mShapeRadius, Vector3(1.0f, 0.8f, 0.2f), 16);
	}
}

void ParticleEmitter::DebugComponent()
{
	Component::DebugComponent();

	ImGui::SeparatorText("パーティクル");
	mEffectEditor.Draw("エフェクト", mEffectName);

	ImGui::Separator();
	if (ImGui::Button("バースト"))
	{
		Emit(mBurstCount > 0 ? mBurstCount : DefaultManualBurstCount);
	}
	ImGui::SameLine();
	if (ImGui::Button("クリア"))
	{
		Clear();
	}
}
