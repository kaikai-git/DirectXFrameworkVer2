#include "DoorBehaviour.h"
#include "GameObject.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "SoundLabelUtility.h"
#include "SoundLabelGUI.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Physics/CollisionMath.h"
#include "Physics/MathUtility.h"
#include "Physics/PhysicsQuery.h"
#include <cmath>
#include <algorithm>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Quaternion;

DoorBehaviour::DoorBehaviour(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("HingeObject", "HingeObject", mHingeObject);
	// 軋み音の候補はSEの名前の配列で保存する。番号で保存すると、SEの並びが変わったときに別の音が鳴ってしまうため。
	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			SoundLabelGUI::DrawList("Creak Sounds", mCreakSounds);
		},
		[this](const nlohmann::json& compJson)
		{
			SoundLabelUtility::LoadSoundLabels(compJson, "CreakSounds", mCreakSounds);
		},
		[this](nlohmann::json& compJson)
		{
			SoundLabelUtility::SaveSoundLabels(compJson, "CreakSounds", mCreakSounds);
		});
	RegisterFloatProperty("AngularDamping", "AngularDamping", mAngularDamping);
	RegisterFloatProperty("MinOpenAngle", "Min Open Angle", mMinOpenAngle, 1.0f, -180.0f, 0.0f);
	RegisterFloatProperty("MaxOpenAngle", "Max Open Angle", mMaxOpenAngle, 1.0f, 0.0f, 180.0f);
	RegisterFloatProperty("PushAngularSpeed", "Push Angular Speed", mPushAngularSpeed, 1.0f, 0.0f, 720.0f);
	RegisterFloatProperty("PushReferenceSpeed", "Push Reference Speed", mPushReferenceSpeed, 0.1f, 0.1f, 200.0f);
	RegisterFloatProperty("MaxPushAngularSpeed", "Max Push Angular Speed", mMaxPushAngularSpeed, 1.0f, 0.0f, 1440.0f);
	RegisterFloatProperty("CloseSnapAngle", "Close Snap Angle", mCloseSnapAngle, 0.1f, 0.0f, 45.0f);
	RegisterFloatProperty("CloseSnapSpeed", "Close Snap Speed", mCloseSnapSpeed, 1.0f, 0.0f, 720.0f);
	// 施錠状態は封鎖するComponentが実行時に決めるため、確認専用としシーンには保存しない。
	RegisterBoolProperty("IsLocked", "Locked", mIsLocked, PropertyFlags::Debug | PropertyFlags::ReadOnly);
}

void DoorBehaviour::StartRuntime()
{
	mCurrentOpenAngle = 0.0f;
	mPreviousOpenAngle = 0.0f;
	mAngularVelocity = 0.0f;
	mCloseLatchTimer = 0.0f;
	if (!mTransform)
	{
		return;
	}

	// Y軸回転だけのとき、正面方向(0,0,1)は(sinθ, 0, cosθ)へ回るため、atan2(x, z)で回転角θを取り出せる。
	// 開閉はこの角度に開き角度を足してY軸まわりに回すので、配置した向きによらず閉じた位置が基準になる。
	const DirectX::SimpleMath::Vector3 forward = mTransform->GetForward();
	mClosedYaw = DirectX::XMConvertToDegrees(std::atan2(forward.x, forward.z));
}

void DoorBehaviour::SetLocked(bool isLocked)
{
	mIsLocked = isLocked;
	if (mIsLocked)
	{
		// 掴んでいる途中で施錠された場合も、手を離すまで回り続けないよう操作と惰性を打ち切る。
		mIsInteracting = false;
		mInteractorTransform = nullptr;
		mAngularVelocity = 0.0f;
	}
}

void DoorBehaviour::UpdateRuntime(float deltaTime)
{
	// 押され続けている間はOnTouchedで数え直されるため、押すのをやめてから時間がたつと閉じたまま保つのをやめる。
	mCloseLatchTimer = (std::max)(mCloseLatchTimer - deltaTime, 0.0f);

	if (mIsInteracting)
	{
		//ドアを離した後の惰性の回転を計算
		const float angleDelta = mCurrentOpenAngle - mPreviousOpenAngle;
		mAngularVelocity = angleDelta / deltaTime;		//角速度を更新

		mPreviousOpenAngle = mCurrentOpenAngle;
		UpdateCreakSound(std::fabs(angleDelta) > MathUtility::ZeroEpsilon);
		return;
	}

	// 十分遅くなったら停止
	if (std::fabs(mAngularVelocity) <= MathUtility::ZeroEpsilon)
	{
		mAngularVelocity = 0.0f;
		UpdateCreakSound(false);
		return;
	}

	const float previousAngle = mCurrentOpenAngle;
	//残っている角速度でドアを回転
	const float targetAngle = mCurrentOpenAngle + mAngularVelocity * deltaTime;

	// ゆっくり閉まってきたドアは、閉じた位置で止めて閉め切る。
	if (TrySnapClosedWhileCoasting(targetAngle, mAngularVelocity))
	{
		mPreviousOpenAngle = mCurrentOpenAngle;
		UpdateCreakSound(std::fabs(mCurrentOpenAngle - previousAngle) > MathUtility::ZeroEpsilon);
		return;
	}

	// 摩擦によって徐々に減速
	if (mAngularVelocity > 0.0f)
	{
		mAngularVelocity -= mAngularDamping * deltaTime;

		//減速しきったら停止
		if (mAngularVelocity < 0.0f)
		{
			mAngularVelocity = 0.0f;
		}
	}
	else
	{
		mAngularVelocity += mAngularDamping * deltaTime;

		//減速しきったら停止
		if (mAngularVelocity > 0.0f)
		{
			mAngularVelocity = 0.0f;
		}
	}

	// 開く範囲の端に着いた、またはプレイヤーや敵の体に当たった場合は、そこで惰性を止める。
	if (!TryRotateTo(targetAngle))
	{
		mAngularVelocity = 0.0f;
	}
	mPreviousOpenAngle = mCurrentOpenAngle;
	UpdateCreakSound(std::fabs(mCurrentOpenAngle - previousAngle) > MathUtility::ZeroEpsilon);
}

void DoorBehaviour::UpdateCreakSound(bool isRotating)
{
	//停止か限りなく回転していないとき
	if (!isRotating)
	{
		//音を止めて初期化
		if (mCurrentCreakLabel)
		{
			SoundManager::GetInstance().StopSE(*mCurrentCreakLabel, mOwner);
		}
		mCurrentCreakLabel.reset();
		return;
	}

	//SEが再生中の時は更新しない
	if (mCurrentCreakLabel
		&& SoundManager::GetInstance().IsSEPlaying(*mCurrentCreakLabel, mOwner))
	{
		return;
	}

	// 候補をすべて外した場合は選べる音が無いため、軋み音を鳴らさない。
	if (mCreakSounds.empty())
	{
		return;
	}

	// 敵の足音と同じく、同じ素材が続いて機械的に聞こえないよう直前と違う音を選ぶ。
	const SELabel nextLabel = SoundLabelUtility::ChooseSoundLabel(mCreakSounds, mLastCreakLabel);
	mCurrentCreakLabel = nextLabel;
	mLastCreakLabel = nextLabel;


	//ドアのサウンド発生依頼
	SoundEmitRequest doorCreaking{};
	doorCreaking.position = mTransform->GetWorldPosition();
	doorCreaking.seLabel = nextLabel;
	doorCreaking.source = mOwner;
	SoundEventSystem::GetInstance().Emit(doorCreaking);
}


void DoorBehaviour::OnInteractStart(GameObject* interactor)
{
	if (mIsLocked)
	{
		return;
	}

	mInteractorTransform = interactor->GetComponent<Transform>();

	const Vector3 hingePosition = GetHingePosition();

	// 高さ方向は無視し、単位ベクトルにそろえて、後続の外積から角度差だけを取り出せるようにする。
	// 蝶番の真上・真下にいると水平の向きが定まらず、開き角度の基準を作れないため掴ませない。
	Vector3 direction;
	if (!MathUtility::TryGetHorizontalDirection(mInteractorTransform->GetWorldPosition() - hingePosition, direction))
	{
		mInteractorTransform = nullptr;
		return;
	}

	// 掴んだ瞬間の情報を保存
	mGrabStartDirection = direction;
	mGrabStartOpenAngle = mCurrentOpenAngle;
	mPreviousOpenAngle = mCurrentOpenAngle;
	mAngularVelocity = 0.0f;

	mIsInteracting = true;
}


void DoorBehaviour::OnInteracting(GameObject* interactor)
{
	// 長押しのまま板が外れた場合など、OnInteractStartを経ずに呼ばれると掴んだ基準が無いため、
	// 押し直して掴むまでは動かさない。
	if (mIsLocked || !mIsInteracting)
	{
		return;
	}

	const Vector3 hingePosition = GetHingePosition();

	// 距離による影響を除き、両ベクトル間の角度をDot/Crossから求められるよう水平な単位ベクトルにする。
	// 蝶番の真上・真下を通る瞬間は向きが定まらないため、このフレームは開き角度を変えない。
	Vector3 currentDirection;
	if (!MathUtility::TryGetHorizontalDirection(mInteractorTransform->GetWorldPosition() - hingePosition, currentDirection))
	{
		return;
	}

	// 掴んだ瞬間の向きから現在の向きまでの、上方向まわりの符号付き角度だけドアを回す。
	const float deltaAngle = DirectX::XMConvertToDegrees(
		MathUtility::CalculateYawAngle(mGrabStartDirection, currentDirection));

	// 手で閉める場合も、ぴったり0度に合わせるのは難しい。閉じた位置の近くまで回したら0度に吸い付け、閉め切りやすくする。
	float targetAngle = mGrabStartOpenAngle + deltaAngle;
	if (std::fabs(targetAngle) <= mCloseSnapAngle)
	{
		targetAngle = 0.0f;
	}

	// 掴んでいるプレイヤー自身の体では止めない。止めると手元へ引き寄せる操作ができなくなるため。
	TryRotateTo(targetAngle, interactor);
}

void DoorBehaviour::OnInteractEnd(GameObject* interactor)
{
	mIsInteracting = false;
	mInteractorTransform = nullptr;
}

void DoorBehaviour::OnTouched(const TouchEvent& touchEvent)
{
	if (mIsLocked || mIsInteracting || touchEvent.source == mOwner)
	{
		return;
	}

	const BoxCollider* box = mOwner->GetComponent<BoxCollider>();
	if (!box)
	{
		return;
	}

	// 蝶番から板の中央へ向かう水平方向を、板が伸びている向きとする。
	// 板の向きを位置と回転から決め打ちせず、Colliderから求めることで、モデルの原点や向きが違うドアでも同じ処理で済む。
	const Vector3 hingePosition = GetHingePosition();
	const DirectX::BoundingOrientedBox worldBox = box->GetWorldBox();
	Vector3 doorDirection;

	//蝶番から板の中央へ向かう水平方向の単位ベクトルを作成し長さ１に正規化
	if (!MathUtility::TryGetHorizontalDirection(Vector3(worldBox.Center) - hingePosition, doorDirection))
	{
		return;
	}

	// 押した相手から板へ向かう向きは、蝶番から見た板の向きuと相手の位置rを使って u*t - r と表せる（tは板上の位置）。
	// 板の向きとのCross積は -(u×r) になるので、u×rのY成分の符号が正なら開き角度を減らす向き、負なら増やす向きに押されている。
	// 開き角度は上方向まわりの回転で、掴む操作のCalculateYawAngleと同じく、Cross積のY成分が正の向きを正としている。
	Vector3 toToucher = touchEvent.position - hingePosition;
	toToucher.y = 0.0f;
	const float sideCross = doorDirection.Cross(toToucher).y;

	// 板の延長線上から押された場合は、どちらへ回すべきか決まらないので回さない。
	if (std::fabs(sideCross) <= MathUtility::ZeroEpsilon)
	{
		return;
	}

	// 押されている間は毎フレーム通知が来るので、そのたびに押す速さへ戻す。
	// 押すのをやめると次の更新から減衰し、惰性で少し回ってから止まる。
	float pushDirection = 1.0f;
	if (sideCross > 0.0f)
	{
		pushDirection = -1.0f;
	}
	const float pushAngularSpeed = CalculatePushAngularSpeed(touchEvent.pushSpeed);

	// 押し閉めた直後に同じ向きへ押され続けている場合は、閉まった扉が枠に当たったように閉じたまま保つ。
	// 閉めるときと同じく、閉じた位置を通り過ぎるほど勢いよく押された場合は保たずに開く。
	const bool isLatched = mCloseLatchTimer > 0.0f && pushDirection == mCloseLatchDirection;
	if (isLatched && pushAngularSpeed <= mCloseSnapSpeed)
	{
		mCloseLatchTimer = mCloseLatchDuration;
		mAngularVelocity = 0.0f;
		return;
	}
	mCloseLatchTimer = 0.0f;
	mAngularVelocity = pushDirection * pushAngularSpeed;
}

bool DoorBehaviour::TrySnapClosedWhileCoasting(float targetAngle, float angularVelocity)
{
	// 速く回っている場合は、閉じた位置を通り過ぎて反対側へ開く動きとして扱う。
	if (std::fabs(angularVelocity) > mCloseSnapSpeed)
	{
		return false;
	}

	// 開き角度と角速度の符号が逆なら、0度（閉じた位置）へ向かって回っている。
	// 閉じた位置から開き始めたところ（符号が同じ）で吸い付けると、ゆっくり押しても開けなくなるため除く。
	const bool isClosing = mCurrentOpenAngle * angularVelocity < 0.0f;
	if (!isClosing)
	{
		return false;
	}

	// 閉じた位置の近くまで来たか、このフレームで閉じた位置を通り過ぎる（符号が変わる）場合に閉める。
	// 1フレームの回転量が吸い付ける範囲より大きいこともあるため、通り過ぎも判定する。
	const bool isNearClosed = std::fabs(targetAngle) <= mCloseSnapAngle;
	const bool crossesClosed = mCurrentOpenAngle * targetAngle <= 0.0f;
	if (!isNearClosed && !crossesClosed)
	{
		return false;
	}

	// 閉じた位置の途中にプレイヤーや敵が立っていて回せない場合は、通常の惰性と同じくそこで止める。
	TryRotateTo(0.0f);
	mAngularVelocity = 0.0f;
	// 押し閉めている相手が押し続けても、そのまま反対側へ開かないよう、閉めた向きを覚えて閉じたまま保つ。
	mCloseLatchDirection = 1.0f;
	if (angularVelocity < 0.0f)
	{
		mCloseLatchDirection = -1.0f;
	}
	mCloseLatchTimer = mCloseLatchDuration;
	return true;
}

float DoorBehaviour::CalculatePushAngularSpeed(float pushSpeed) const
{
	// 勢いを伝えない接触（テストや、速さを持たない相手）では、従来どおり既定の速さで回す。
	if (pushSpeed <= MathUtility::ZeroEpsilon || mPushReferenceSpeed <= MathUtility::ZeroEpsilon)
	{
		return mPushAngularSpeed;
	}

	// 押す速さに比例させ、基準の速さで押したときにmPushAngularSpeedになるようにする。
	// ダッシュで当たると勢いよく開き、しゃがみ歩きでそっと押すとゆっくり開く。
	const float scaledSpeed = mPushAngularSpeed * (pushSpeed / mPushReferenceSpeed);
	return (std::min)(scaledSpeed, mMaxPushAngularSpeed);
}

Vector3 DoorBehaviour::GetHingePosition() const
{
	if (GameObject* hinge = mHingeObject.Get())
	{
		if (Transform* hingeTransform = hinge->GetComponent<Transform>())
		{
			return hingeTransform->GetWorldPosition();
		}
	}
	// 蝶番を設定していないドアでも落ちないよう、ドアの原点を蝶番とみなす。
	return mTransform ? mTransform->GetWorldPosition() : Vector3::Zero;
}

bool DoorBehaviour::TryRotateTo(float openAngle, const GameObject* ignoredObject)
{
	if (!mTransform)
	{
		return false;
	}

	// 下限と上限が逆に設定されていても範囲を作れるよう、小さい方を下限として扱う。
	const float minimum = (std::min)(mMinOpenAngle, mMaxOpenAngle);
	const float maximum = (std::max)(mMinOpenAngle, mMaxOpenAngle);
	const float clampedAngle = std::clamp(openAngle, minimum, maximum);

	// 回した先で体に重なる場合は回さない。
	// ただし今すでに重なっている場合は、回さないと抜け出せず止まり続けてしまうため、回すことを許す。
	if (OverlapsCharacter(clampedAngle, ignoredObject) && !OverlapsCharacter(mCurrentOpenAngle, ignoredObject))
	{
		return false;
	}

	mCurrentOpenAngle = clampedAngle;
	mTransform->SetWorldRotation(0.0f, mClosedYaw + mCurrentOpenAngle, 0.0f);
	return clampedAngle == openAngle;
}

bool DoorBehaviour::OverlapsCharacter(float openAngle, const GameObject* ignoredObject) const
{
	const BoxCollider* box = mOwner->GetComponent<BoxCollider>();
	if (!box)
	{
		return false;
	}

	//判定用の判定を該当位置に作製
	const DirectX::BoundingOrientedBox doorBox = box->GetWorldBox(CalculateWorldMatrix(openAngle));
	bool overlaps = false;

	//貯砂対象を限定、すべていのコライダーで自分自身は判定しない
	PhysicsQueryFilter filter{ mOwner, nullptr, AllLayerMask };
	TraversePhysicsColliders(filter, [&](Collider* collider, GameObject* object, Transform*)
		{
			//カプセルコライダーのみを調べる
			const auto* capsule = dynamic_cast<const CapsuleCollider*>(collider);
			if (!capsule || object->IsSelfOrDescendantOf(ignoredObject))
			{
				return true;
			}

			Vector3 normal;
			Vector3 position;

			//重なりを判定して、見つかったら打ち切る1つでも重なれば回せないので、残りのColliderは調べずに打ち切る
			overlaps = CollisionMath::CapsuleOverlapsBox(capsule->GetWorldCapsule(), doorBox, normal, position);
			return !overlaps;
		});
	return overlaps;
}

Matrix DoorBehaviour::CalculateWorldMatrix(float openAngle) const
{
	Vector3 scale;
	Quaternion rotation;
	Vector3 position;
	Matrix world = mTransform->GetWorldMatrix();
	world.Decompose(scale, rotation, position);

	// 拡大・回転・移動の順に掛けた行列が、Transformの作るワールド行列と同じ並びになる。
	// 回転はTryRotateToで設定するものと同じく、閉じた向きに開き角度を足したY軸回転だけにする。
	return Matrix::CreateScale(scale) *
		Matrix::CreateRotationY(DirectX::XMConvertToRadians(mClosedYaw + openAngle)) *
		Matrix::CreateTranslation(position);
}
