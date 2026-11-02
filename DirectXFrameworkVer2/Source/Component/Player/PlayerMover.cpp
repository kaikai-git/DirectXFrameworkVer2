#include "PlayerMover.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include "Camera/FirstPersonCamera.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "Physics/Physics.h"
#include "Physics/KinematicMover.h"
#include "CapsuleCollider.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>
#include <DebugInput.h>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerMover::PlayerMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("WalkMoveSpeed", "WalkMoveSpeed", mWalkMoveSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("DashMoveSpeed", "DashMoveSpeed", mDashMoveSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("SquatMoveSpeed", "SquatMoveSpeed", mSquatMoveSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("standingHeight", "standingHeight", mStandingHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("squatHeight", "squatHeight", mSquatHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("standingCollisionHeight", "standingCollisionHeight", mStandingCollisionHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("squattingCollisionHeight", "squattingCollisionHeight", mSquattingCollisionHeight, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("CollisionSkinWidth", "Collision Skin Width", mCollisionSkinWidth, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("CurrentMoveSpeed", "CurrentMoveSpeed", mCurrentMoveSpeed, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);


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

void PlayerMover::UpdateRuntime(float deltaTime)
{

    if (mCurrentMoveState == PlayerMoveState::None)return;


    if (mTransform == nullptr)
    {
        return;
    }


   
    RequestSquat();
    UpdateSquat(deltaTime);
    UpdateMoveState();
    UpdateMove(deltaTime);
    UpdateFootStepSE(deltaTime);     //足音を鳴らす
   
}

/**
 * @brief 入力と現在の移動状態から移動要求を作り、衝突解決後の位置を反映する
 * @param deltaTime 前フレームからの経過時間
 */
void PlayerMover::UpdateMove(float deltaTime)
{
    // InputActionから2軸の移動入力を取得
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(Action::Move);

    // プレイヤーの回転行列を作る
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(mTransform->GetLocalRotation());

    // プレイヤーの正面方向
    Vector3 forward = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);

    // プレイヤーの右方向
    Vector3 right = Vector3::TransformNormal(Vector3::UnitX, rotationMatrix);

    // 見上げ・見下ろしをしても地面と平行に移動する
    forward.y = 0.0f;
    right.y = 0.0f;
    if (forward.LengthSquared() > 0.0f)
    {
        forward.Normalize();
    }
    if (right.LengthSquared() > 0.0f)
    {
        right.Normalize();
    }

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

   const Vector3 currentPos = mTransform->GetWorldPosition();
   const Vector3 requestedMove = moveDirection * mCurrentMoveSpeed * deltaTime;   //当たり判定を考慮しなかった場合の移動量
   mTransform->SetWorldPosition(ResolveCollision(currentPos, requestedMove));
}

/**
 * @brief 要求された水平移動を衝突解決し、次のワールド位置を返す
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
    return KinematicMover::Move(*mCapsuleCollider, startWorld, requestedMove,
        mOwner, AllLayerMask, mCollisionSkinWidth).position;
}

void PlayerMover::UpdateFootStepSE(float deltaTime)
{
    mFootstepTimer -= deltaTime;
    if (mFootstepTimer > 0.0f)
    {
        return;
    }

    //足音を鳴らす 
    SoundEmitRequest walkSound{};
    walkSound.position = mTransform->GetWorldPosition(); //音源位置を登録
    walkSound.seLabel = mCurrentSELabel;                 
    walkSound.source = mOwner;                          //発生源のゲームオブジェクトを指定
    SoundEventSystem::GetInstance().Emit(walkSound);

    mFootstepTimer = mCurrentFootstepInterval;           //足音を鳴らした時は初期化してもどす
}


/**
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 */
void PlayerMover::UpdateMoveState()
{
    //しゃがみ中はダッシュ入力よりもしゃがみ歩きを優先する
    if (mCurrentSquatState == SquatState::Squatting)
    {
        mCurrentMoveState = PlayerMoveState::SquatWalk;
    }
    else if (InputAction::Pressed(Action::Dash))
    {
        mCurrentMoveState = PlayerMoveState::Dash;
    }
    else
    {
        mCurrentMoveState = PlayerMoveState::Walk;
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
        mCurrentMoveSpeed = mSquatMoveSpeed;
        mCurrentFootstepInterval = mSquatWalkInterval;
        mCurrentSELabel = SELabel::SquatWalk;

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


void PlayerMover::ApplyHeight()
{
    Vector3 cameraLocalPos =  mCameraTransform->GetLocalPosition();
    cameraLocalPos.y = mCurrentHeight;
    mCameraTransform->SetLocalPosition(cameraLocalPos);

    mCapsuleCollider->SetRuntimeHeight(mCurrentCollisionHeight);
   

}


void PlayerMover::DebugComponent()
{
	Component::DebugComponent();
	mPlayerCam.DebugGUI("Player Camera Object");
}


nlohmann::json PlayerMover::SaveComponent()
{
	auto compJson = Component::SaveComponent();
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
	auto properties = compJson;
	if (!properties.contains("WalkMoveSpeed") && properties.contains("WalkSpeed"))
	{
		properties["WalkMoveSpeed"] = properties["WalkSpeed"];
	}
	Component::LoadComponent(properties);
	mPlayerCam.SetUUID(compJson.value("PlayerCamera", ""));
}
