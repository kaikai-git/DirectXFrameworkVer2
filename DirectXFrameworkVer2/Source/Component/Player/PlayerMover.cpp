#include "PlayerMover.h"
#include "System/GameLoop/GameTime.h"
#include "InputAction.h"
#include <iostream>
#include "Transform.h"
#include "GameObject.h"
#include "Camera/FirstPersonCamera.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include "Physics/KinematicMover.h"
#include "Physics/MathUtility.h"
#include "Physics/ITouchReceiver.h"
#include "CapsuleCollider.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>
#include <DebugInput.h>

/**
 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerMover::PlayerMover(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("WalkMoveSpeed", "歩行速度", mWalkMoveSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("DashMoveSpeed", "走行速度", mDashMoveSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("SquatMoveSpeed", "しゃがみ移動速度", mSquatMoveSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("standingHeight", "立ち時のカメラ高さ", mStandingHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("squatHeight", "しゃがみ時のカメラ高さ", mSquatHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("standingCollisionHeight", "立ち時の当たり判定高さ", mStandingCollisionHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("squattingCollisionHeight", "しゃがみ時の当たり判定高さ", mSquattingCollisionHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("CollisionSkinWidth", "スキン幅", mCollisionSkinWidth, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("LeanDistance", "リーン距離", mLeanDistance, 0.1f, 0.0f, 20.0f);
	RegisterFloatProperty("LeanRollAngle", "リーン角度", mLeanRollAngle, 0.5f, 0.0f, 45.0f);
	RegisterFloatProperty("LeanSpeed", "リーン速度", mLeanSpeed, 0.1f, 0.1f, 30.0f);
	RegisterFloatProperty("LeanCollisionRadius", "リーン時の当たり判定半径", mLeanCollisionRadius, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("CurrentMoveSpeed", "現在の移動速度", mCurrentMoveSpeed, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);


}

void PlayerMover::StartRuntime()
{

    mCapsuleCollider = mOwner->GetComponent<CapsuleCollider>();

    //プレイヤーカメラの参照を復元
    GameObject* playerCam = mPlayerCam.Get();
    if (!playerCam)
    {
        std::cerr << "PlayerMover: PlayerCamera reference could not be resolved. UUID: "
            << mPlayerCam.GetUUID() << std::endl;
        return;
    }

    //カメラの初期化
    {
        mCameraTransform = playerCam->GetComponent<Transform>();
        mFirstPersonCamera = playerCam->GetComponent<FirstPersonCamera>();

        if (!mCameraTransform)
        {
            std::cout << "PlayerCameraTransform is Null" << std::endl;
            return;
        }

        //カメラの高さを立っている時の位置にする
        mBaseCameraPosY = mStandingHeight;
        Vector3 currentPos = mCameraTransform->GetLocalPosition();
        currentPos.y = mBaseCameraPosY;
        mCameraTransform->SetLocalPosition(currentPos);
    }
  

}

void PlayerMover::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();

    mResolvedMove = Vector3::Zero;
    if (mCurrentMoveState == PlayerMoveState::None)return;


    if (mTransform == nullptr)
    {
        return;
    }


   
    // 移動状態の判定と実際の移動で同じフレームの入力を使い、ダッシュ判定と移動量を食い違わせない。
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(Action::Move);

    RequestSquat();
    UpdateSquat(deltaTime);
    UpdateMoveState(moveInput);
    UpdateMove(moveInput, deltaTime);
    // 壁との距離はこのフレームの移動後の位置で調べるため、移動の解決より後に行う。
    UpdateLean(deltaTime);
    UpdateFootStepSE(deltaTime);     //足音を鳴らす
   
}

/**
 * @brief 入力と現在の移動状態から移動要求を作り、衝突解決後の位置を反映する
 * @param moveInput このフレームの2軸移動入力
 * @param deltaTime 前フレームからの経過時間
 */
void PlayerMover::UpdateMove(const DirectX::XMFLOAT2& moveInput, float deltaTime)
{
    // プレイヤーの回転行列を作る
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(mTransform->GetLocalRotation());

    // プレイヤーの正面方向
    Vector3 forward = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);

    // プレイヤーの右方向
    Vector3 right = Vector3::TransformNormal(Vector3::UnitX, rotationMatrix);

    // 見上げ・見下ろしをしても地面と平行に移動する
    // 水平の向きが定まらない軸はゼロベクトルになり、その軸の入力は移動に寄与しない。
    MathUtility::TryGetHorizontalDirection(forward, forward);
    MathUtility::TryGetHorizontalDirection(right, right);

    Vector3 moveDirection = right * moveInput.x + forward * moveInput.y;

    // 斜め移動が速くならないように正規化
    if (moveDirection.LengthSquared() > 1.0f)
    {
        moveDirection.Normalize();
    }

    //移動量してない場合
    if (moveDirection.LengthSquared() <= 0.0f)
    {
        mFootstepTimer = mCurrentFootstepInterval; //ちょんちょん移動なら足音ならない
    }

   // ドアなどへ押す勢いとして伝える速さ。ドアに当たると衝突で実際の移動はほぼ止まるため、止められる前に進もうとしていた速さを使う。
   // スティックを半分だけ倒した場合は遅く進むので、入力の大きさも掛ける。
   mRequestedMoveSpeed = moveDirection.Length() * mCurrentMoveSpeed;

   const Vector3 currentPos = mTransform->GetWorldPosition();
   const Vector3 requestedMove = moveDirection * mCurrentMoveSpeed * deltaTime;   //当たり判定を考慮しなかった場合の移動量
   const Vector3 nextPosition = ResolveCollision(currentPos, requestedMove);
   mResolvedMove = nextPosition - currentPos;
   mTransform->SetWorldPosition(nextPosition);
}

/**
 * @brief 要求された水平移動を衝突解決し、次のワールド位置を返す
 *
 * 移動中に敵などの体へ触れた場合は、その相手へ接触を知らせる。
 * @param currentPosition 移動開始時のワールド位置
 * @param requestedMove 入力から求めた移動量
 * @return 衝突解決後のワールド位置
 */
Vector3 PlayerMover::ResolveCollision(const Vector3& currentPosition, const Vector3& requestedMove)
{
    // 初期化前は衝突形状を参照できないため、従来どおり要求移動だけを返す。
    if (!mTransform || !mCapsuleCollider)
        return currentPosition + requestedMove;

    // 回転とスケールは保持し、移動判定中だけ位置を仮想的に差し替える。
    Matrix startWorld = mTransform->GetWorldMatrix();    //当たり判定で回転とスケールも必要なためMatrixを取得
    startWorld.Translation(currentPosition);            //位置だけ現在位置に書き換え
    const Physics::MoveResult result = KinematicMover::Move(*mCapsuleCollider, startWorld, requestedMove,
        mOwner, AllLayerMask, mCollisionSkinWidth);
    NotifyTouch(result);
    return result.position;
}

void PlayerMover::NotifyTouch(const Physics::MoveResult& result) const
{
    TouchEvent touchEvent{};
    touchEvent.position = result.position;
    // 敵の体に沿って滑っている間は、進む向きがプレイヤーのいる方向と一致しない。
    // 速度をゼロで渡し、受け取った側にプレイヤーの位置から向きを求めさせる。
    touchEvent.velocity = Vector3::Zero;
    // 向きは伝えられないが、勢いの大きさは押されたドアの開く速さなどに使えるため、進もうとしていた速さを渡す。
    touchEvent.pushSpeed = mRequestedMoveSpeed;
    touchEvent.source = mOwner;

    // 進もうとして相手に当たった場合。押し続けている間は毎フレーム知らせるので、敵は押されている間こちらを向き続ける。
    const GameObject* sweptObject = result.sweep.isHit ? result.sweep.hitObject : nullptr;
    ITouchReceiver::Send(sweptObject, touchEvent);

    // 敵の方から歩いてきて重なった場合は、プレイヤーが動いていなくても押し出しの対象として見つかる。
    // 進もうとして当たった相手と同じなら、すでに知らせているので繰り返さない。
    const GameObject* overlappedObject = result.penetration.isOverlapping && result.penetration.hitCollider
        ? result.penetration.hitCollider->GetOwner() : nullptr;
    if (overlappedObject != sweptObject)
    {
        ITouchReceiver::Send(overlappedObject, touchEvent);
    }
}

/**
 * @brief 移動状態に応じた間隔で足音を鳴らす。しゃがみ歩き中は鳴らさない
 * @param deltaTime 前フレームからの経過時間
 */
void PlayerMover::UpdateFootStepSE(float deltaTime)
{
    // しゃがみ歩きは忍び足として扱い、足音を鳴らさない。
    // 残り時間を持ち越したまま立ち上がると歩き出した直後に鳴ってしまうため、歩きの一歩分に戻しておく。
    if (mCurrentMoveState == PlayerMoveState::SquatWalk)
    {
        mFootstepTimer = mFootstepWalkInterval;
        return;
    }

    SoundEventSystem::GetInstance().EmitFootstepIfDue(
        mFootstepTimer,
        deltaTime,
        mCurrentFootstepInterval,
        mTransform->GetWorldPosition(),
        mCurrentSELabel,
        mOwner);
}


/**
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 *
 * Dashは押している間だけ走る。StartDashは押した時点から、移動入力が途切れるまで走り続ける。
 * @param moveInput このフレームの2軸移動入力
 */
void PlayerMover::UpdateMoveState(const DirectX::XMFLOAT2& moveInput)
{
    // スティックはデッドゾーン内の軸が0になるため、両軸とも0なら移動の意思がないとみなせる。
    const bool hasMoveInput = moveInput.x != 0.0f || moveInput.y != 0.0f;

    //しゃがみ中はダッシュ入力よりもしゃがみ歩きを優先する
    if (mCurrentSquatState == SquatState::Squatting)
    {
        // しゃがみでダッシュを中断したまま、立ち上がった瞬間に再び走り出さないよう継続状態を解除する。
        mIsDashLatched = false;
        mCurrentMoveState = PlayerMoveState::SquatWalk;
    }
    else
    {
        // 止まっている時の押し込みは走り出す操作とみなさず、移動中の押し込みだけでダッシュを始める。
        if (hasMoveInput && InputAction::Triggered(Action::StartDash))
        {
            mIsDashLatched = true;
        }
        // スティックを戻して止まったらダッシュを終え、次に動き出す時は歩きから始める。
        // 入力無効化やUI操作への切り替え中も移動入力が0になるため、ここで同様に解除される。
        else if (!hasMoveInput)
        {
            mIsDashLatched = false;
        }

        if (mIsDashLatched || InputAction::Pressed(Action::Dash))
        {
            mCurrentMoveState = PlayerMoveState::Dash;
        }
        else
        {
            mCurrentMoveState = PlayerMoveState::Walk;
        }
    }

    switch (mCurrentMoveState)
    {
    case PlayerMoveState::Walk:
        mCurrentMoveSpeed = mWalkMoveSpeed;
        mCurrentFootstepInterval = mFootstepWalkInterval;
        mCurrentSELabel = SELabel::Walk;
        break;

    case PlayerMoveState::Dash:
        mCurrentMoveSpeed = mDashMoveSpeed;
        mCurrentFootstepInterval = mFootstepDashInterval;
        mCurrentSELabel = SELabel::Dash;
        break;

    case PlayerMoveState::SquatWalk:
        // しゃがみ歩きはUpdateFootStepSEで足音を鳴らさないため、足音の間隔とSEは設定しない。
        mCurrentMoveSpeed = mSquatMoveSpeed;
        break;

    default:
        mCurrentMoveState = PlayerMoveState::Walk;
        mCurrentMoveSpeed = mWalkMoveSpeed;
        mCurrentFootstepInterval = mFootstepWalkInterval;
        mCurrentSELabel = SELabel::Walk;

        break;
    }
}

/**
 * @brief 頭上の空間を確認し、入力に応じてしゃがみ姿勢の切り替えを開始する
 */
void PlayerMover::RequestSquat()
{
    if (mCurrentSquatState == SquatState::UpTransition ||
        mCurrentSquatState == SquatState::DownTransition)return;    //しゃがみ遷移中は入力うけつけない

    // ボタンが押されたら、しゃがみフラグを反転（立ち ⇄ しゃがみ）
    if (InputAction::Triggered(Action::Squat))
    {
        // 立てない場合は遷移も効果音も開始せず、カメラと衝突形状をしゃがみ姿勢に保つ。
        if (mCurrentSquatState == SquatState::Squatting && !HasStandingClearance())
        {
            return;
        }

        //音の設定
        SoundManager::GetInstance().PlaySE(SELabel::Squat);
   
        mSquatElapsedTime = 0.0f;


        //一旦カメラの立ちとしゃがみの高さを使用
       // changeHeightOffset = (mStandingHeight - mSquatHeight) / 2;   //最終的に変更するオフセットの高さ

        switch(mCurrentSquatState)
        {
            //しゃがんでたら立ち上がり
            case SquatState::Squatting:
            {
                mCurrentSquatState = SquatState::UpTransition;
                mStartSquatHeight = mSquatHeight;
                mFinishSquatHeight = mStandingHeight;
                mStartSquatCollisionHeight = mSquattingCollisionHeight;
                mFinishSquatCollisionHeight = mStandingCollisionHeight;

                break;
            }

            //立ってたらしゃがむ
            case SquatState::Standing:
            {
                mCurrentSquatState = SquatState::DownTransition;
                mStartSquatHeight = mStandingHeight;
                mFinishSquatHeight = mSquatHeight;
                mStartSquatCollisionHeight = mStandingCollisionHeight;
                mFinishSquatCollisionHeight = mSquattingCollisionHeight;
                break;
            }
       }
    }
}

/**
 * @brief 足元を動かさず、頭上の障害物を考慮してしゃがみ遷移中の高さを更新する
 *
 * @param deltaTime 前フレームからの経過時間
 */
void PlayerMover::UpdateSquat(float deltaTime)
{
    //立ちかしゃがみ状態なら処理しない
    if (mCurrentSquatState == SquatState::Standing || mCurrentSquatState == SquatState::Squatting)return;

  
    //しゃがみ状態から立ち上がっている途中で頭上に障害物が見つかったら、立ち上がるのを中断して再びしゃがみに戻す
    if (mCurrentSquatState == SquatState::UpTransition && !HasStandingClearance())
    {
        mCurrentSquatState = SquatState::DownTransition;
        mSquatElapsedTime = 0.0f;
        mStartSquatHeight = mCurrentHeight;
        mFinishSquatHeight = mSquatHeight;
        mStartSquatCollisionHeight = mCurrentCollisionHeight;
        mFinishSquatCollisionHeight = mSquattingCollisionHeight;
    }
  
    mSquatElapsedTime += deltaTime;

    const float progressRate = std::clamp( mSquatElapsedTime /mSquatDurationTime, 0.0f, 1.0f);
    mCurrentHeight = std::lerp(mStartSquatHeight, mFinishSquatHeight, progressRate);
    mCurrentCollisionHeight = std::lerp(mStartSquatCollisionHeight, mFinishSquatCollisionHeight, progressRate);
    ApplyHeight();
    //遷移終了
    if (progressRate >= 1.0f)
    {
        mCurrentHeight = mFinishSquatHeight;
        mSquatElapsedTime = 0.0f;

        switch (mCurrentSquatState)
        {
            //しゃがんでたら立ち上がり
            case SquatState::UpTransition:
            {
                mCurrentSquatState = SquatState::Standing;

                break;
            }

            //立ってたらしゃがむ
            case SquatState::DownTransition:
            {
                mCurrentSquatState = SquatState::Squatting;
          
                break;
            }
        }
    }
}

/**
 * @brief 頭部の移動範囲だけを調べ、接地した床を立ち上がりの障害物と誤認しないようにする
 * @return 頭部を立ち姿勢まで広げられる場合はtrue
 */
bool PlayerMover::HasStandingClearance() const
{
    if (!mTransform || !mCapsuleCollider || !mCapsuleCollider->IsEnabled())
    {
        return true;
    }

    // CapsuleColliderと同じ最小高さを使い、球より小さい設定でも判定形状を一致させる。
    const float diameter = mCapsuleCollider->GetRadius() * 2.0f;
    const float crouchedHeight = (std::max)(mSquattingCollisionHeight, diameter);
    const float uprightHeight = (std::max)(mStandingCollisionHeight, diameter);
    if (uprightHeight <= crouchedHeight)
    {
        return true;
    }

    const Matrix world = mTransform->GetWorldMatrix();
    const Physics::Capsule capsule = mCapsuleCollider->GetWorldCapsule(world);

    // 高さ変更で固定される下半球の中心を基準に、しゃがみ時の頭部中心を求める。
    // 遷移中も同じ始点から調べることで、残りの伸長量が微小になっても判定を安定させる。
    // ローカルの上方向を変換し、プレイヤーの回転・スケールも実際のカプセルにそろえる。
    const Vector3 headCenter = capsule.bottom +
        Vector3::TransformNormal(Vector3::Up * (crouchedHeight - diameter), world);
    const Vector3 headMovement =
        Vector3::TransformNormal(Vector3::Up * (uprightHeight - crouchedHeight), world);

    // 上半球と同じ半径の球を掃引すると、立ち上がりで新たに占有する範囲を調べられる。
    // 既存のCastは移動を妨げない接触を除外するため、床や平行な壁への接触でも立てる。
    const Physics::Capsule head{headCenter, headCenter, capsule.radius};
    return !Physics::CapsuleCast(head, headMovement, mOwner, AllLayerMask).isHit;
}


float PlayerMover::GetCrouchAmount() const
{
	if (mCurrentSquatState == SquatState::Standing) return 0.0f;
	if (mCurrentSquatState == SquatState::Squatting) return 1.0f;
	// 頭上が塞がれて途中で反転しても、実際の視点高に対応する姿勢から再開する。
	const float range = mStandingHeight - mSquatHeight;
	if (range == 0.0f) return 0.0f;
	return std::clamp((mStandingHeight - mCurrentHeight) / range, 0.0f, 1.0f);
}

void PlayerMover::ApplyHeight()
{
    Vector3 cameraLocalPos =  mCameraTransform->GetLocalPosition();
    cameraLocalPos.y = mCurrentHeight;
    mCameraTransform->SetLocalPosition(cameraLocalPos);

    mCapsuleCollider->SetRuntimeHeight(mCurrentCollisionHeight);


}

void PlayerMover::UpdateLean(float deltaTime)
{
    if (!mCameraTransform)
    {
        return;
    }

    // 走りながら覗き込むと視界が大きく揺れ、安全確認の操作としても成り立たないため、ダッシュ中は直立へ戻す。
    const float leanInput = (mCurrentMoveState == PlayerMoveState::Dash)
        ? 0.0f
        : std::clamp(InputAction::GetAxis(Action::Lean), -1.0f, 1.0f);

    // 押した瞬間に視点が瞬間移動すると自分の位置を見失うため、一定の速さで目標のリーン量へ近づける。
    // 左右を素早く切り替えた場合も、一度直立を通ってから反対側へ傾く。
    const float maxStep = mLeanSpeed * deltaTime;
    mLeanAmount += std::clamp(leanInput - mLeanAmount, -maxStep, maxStep);

    // 直立のまま変化がないフレームはカメラへ書き込まず、起床演出などが設定した姿勢を上書きしない。
    // 目標との差が1フレームの変化量以下になると差分をそのまま加えるため、直立へ戻ると厳密に0になり、等値比較で判定できる。
    if (mLeanAmount == 0.0f && mAppliedLean == 0.0f)
    {
        return;
    }

    // 直立から傾き始める時点の横位置を基準にし、演出などでカメラが動いた後でも元の位置へ戻れるようにする。
    if (mAppliedLean == 0.0f)
    {
        mBaseCameraPosX = mCameraTransform->GetLocalPosition().x;
    }

    // 一定速度で変化する量をsmoothstepで曲線にし、動き出しと止まり際の視点移動を滑らかにする。
    const float leanRate = std::abs(mLeanAmount);
    const float easedRate = leanRate * leanRate * (3.0f - 2.0f * leanRate);
    const float leanSide = (mLeanAmount < 0.0f) ? -1.0f : 1.0f;

    // 壁際で最大まで傾けると壁の内側が映るため、カメラが壁の手前まで進める割合で打ち切る。
    // 直立へ戻り切ったフレームは移動がないので、Castを省く。
    float allowedRate = easedRate;
    if (allowedRate > 0.0f)
    {
        allowedRate = (std::min)(allowedRate, ComputeLeanClearanceRate(leanSide));
    }

    mAppliedLean = leanSide * allowedRate;
    ApplyLean();
}

/**
 * @brief 指定した側へ最大までリーンした場合に、カメラが壁へめり込まずに進める割合を求める
 * @param leanSide リーンする向き。-1で左、1で右
 * @return 最大リーン距離に対して実際に移動できる割合（0～1）
 */
float PlayerMover::ComputeLeanClearanceRate(float leanSide) const
{
    if (!mCameraTransform || mLeanDistance <= 0.0f || mLeanCollisionRadius <= 0.0f)
    {
        return 1.0f;
    }

    // カメラはプレイヤーの子なので、ローカル座標を親の行列で変換して判定用のワールド座標を求める。
    // 親の回転とスケールも含めて変換するため、プレイヤーの向きに対する真横を実際の距離で調べられる。
    Transform* parent = mCameraTransform->GetParent();
    const Matrix parentWorld = parent ? parent->GetWorldMatrix() : Matrix::Identity;

    Vector3 uprightLocal = mCameraTransform->GetLocalPosition();
    uprightLocal.x = mBaseCameraPosX;
    Vector3 leanedLocal = uprightLocal;
    leanedLocal.x += leanSide * mLeanDistance;

    const Vector3 uprightWorld = Vector3::Transform(uprightLocal, parentWorld);
    const Vector3 leanMovement = Vector3::Transform(leanedLocal, parentWorld) - uprightWorld;
    const float leanLength = leanMovement.Length();
    // 親のスケールが0の場合などは横へ動かないため、制限する必要もない。
    if (leanLength <= 0.0f)
    {
        return 1.0f;
    }

    // 点ではなくカメラを包む球を直立位置から掃引し、ニアクリップ面ごと壁へ入り込まない位置を求める。
    // 開始時点で天井などに触れていても、Castはリーン方向を妨げない接触を除外するため横へは傾けられる。
    // 傾ける側の壁にすでに触れている場合は距離0の衝突となり、その側へはリーンしない。
    const Physics::Capsule head{ uprightWorld, uprightWorld, mLeanCollisionRadius };
    const Physics::SweepHit hit = Physics::CapsuleCast(head, leanMovement, mOwner, AllLayerMask);
    if (!hit.isHit)
    {
        return 1.0f;
    }

    // 衝突面まで進めると数値誤差によって壁の内側が映る可能性があるため、
    // 移動と同じskinWidth分だけ手前を実際に進める距離とする。
    const float allowedDistance = std::clamp(hit.distance - mCollisionSkinWidth, 0.0f, leanLength);
    return allowedDistance / leanLength;
}

void PlayerMover::ApplyLean()
{
    Vector3 cameraLocalPos = mCameraTransform->GetLocalPosition();
    cameraLocalPos.x = mBaseCameraPosX + mAppliedLean * mLeanDistance;
    mCameraTransform->SetLocalPosition(cameraLocalPos);

    // カメラのロールは正の値で頭が左へ傾くため、右へのリーン（正）では符号を反転して頭を右へ傾ける。
    if (mFirstPersonCamera)
    {
        mFirstPersonCamera->SetLeanRoll(-mAppliedLean * mLeanRollAngle);
    }
}


void PlayerMover::DebugComponent()
{
	Component::DebugComponent();
	mPlayerCam.DebugGUI("プレイヤーカメラオブジェクト");
}


nlohmann::json PlayerMover::SaveComponent()
{
	nlohmann::json compJson = Component::SaveComponent();
	compJson["PlayerCamera"] = mPlayerCam.GetUUID();
	return compJson;
}



/**
 * @brief 旧WalkSpeedキーとの互換性を維持し、カメラ参照はUUIDで復元する
 * @param compJson 読込元のComponent設定
 */
void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
	// 旧シーンのWalkSpeedを現在のPropertyキーへ置き換えてから共通制約を適用する。
	nlohmann::json properties = compJson;
	if (!properties.contains("WalkMoveSpeed") && properties.contains("WalkSpeed"))
	{
		properties["WalkMoveSpeed"] = properties["WalkSpeed"];
	}
	Component::LoadComponent(properties);
	mPlayerCam.SetUUID(compJson.value("PlayerCamera", ""));
}
