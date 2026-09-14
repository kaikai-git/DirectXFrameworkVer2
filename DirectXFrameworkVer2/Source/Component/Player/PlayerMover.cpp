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

PlayerMover::PlayerMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "PlayerMover";

}

void PlayerMover::Start()
{
	transform = mOwner->GetComponent<Transform>();

    mCapsuleCollider = mOwner->GetComponent<CapsuleCollider>();

    //プレイヤーカメラの参照を復元
    if (!mPlayerCam.Resolve())
    {
        std::cerr << "PlayerMover: PlayerCamera reference could not be resolved. UUID: "
            << mPlayerCam.GetUUID() << std::endl;
        return;
    }

    //カメラの初期化
    {
        GameObject* playerCam = mPlayerCam.Get();
        cameraTransform = playerCam ? playerCam->GetComponent<Transform>() : nullptr;


        if (!cameraTransform)
        {
            std::cout << "PlayerCameraTransform is Null" << std::endl;
        }

        //カメラの高さを立っている時の位置にする
        baseCameraPosY = standingHeight;
        Vector3 currentPos = cameraTransform->GetLocalPosition();
        currentPos.y = baseCameraPosY;
        cameraTransform->SetLocalPosition(currentPos);
    }
  

}

void PlayerMover::Update(float deltaTime)
{

    if (currentMoveState == PlayerMoveState::NONE)return;


    if (transform == nullptr)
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
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(MOVE);

    // プレイヤーの回転行列を作る
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(transform->GetLocalRotation());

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
        mFootstepTimer = currentFootstepInterval; //ちょんちょん移動なら足音ならない
    }

   const Vector3 currentPos = transform->GetWorldPosition();
   const Vector3 requestedMove = moveDirection * currentMoveSpeed * deltaTime;   //当たり判定を考慮しなかった場合の移動量
   transform->SetWorldPosition(ResolveCollision(currentPos, requestedMove));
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
    if (!transform || !mCapsuleCollider)
        return currentPosition + requestedMove;

    // 回転とスケールは保持し、移動判定中だけ位置を仮想的に差し替える。
    Matrix startWorld = transform->GetWorldMatrix();    //当たり判定で回転とスケールも必要なためMatrixを取得
    startWorld.Translation(currentPosition);            //位置だけ現在位置に書き換え
    return KinematicMover::Move(*mCapsuleCollider, startWorld, requestedMove,
        mOwner, ALL_LAYER_MASK, mCollisionSkinWidth).position;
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
    walkSound.position = transform->GetWorldPosition(); //音源位置を登録
    walkSound.seLabel = currentSeLabel;                 
    walkSound.source = mOwner;                          //発生源のゲームオブジェクトを指定
    SoundEventSystem::GetInstance().Emit(walkSound);

    mFootstepTimer = currentFootstepInterval;           //足音を鳴らした時は初期化してもどす
}


/**
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 */
void PlayerMover::UpdateMoveState()
{
    //しゃがみ中はダッシュ入力よりもしゃがみ歩きを優先する
    if (currentSquatState == SquatState::SQUATTING)
    {
        currentMoveState = PlayerMoveState::SQUAT_WALK;
    }
    else if (InputAction::Pressed(DASH))
    {
        currentMoveState = PlayerMoveState::DASH;
    }
    else
    {
        currentMoveState = PlayerMoveState::WALK;
    }

    switch (currentMoveState)
    {
    case PlayerMoveState::WALK:
        currentMoveSpeed = walkMoveSpeed;
        currentFootstepInterval = mFootstepWalkInterval;
        currentSeLabel = SE_LABEL::WALK;
        break;

    case PlayerMoveState::DASH:
        currentMoveSpeed = dashMoveSpeed;
        currentFootstepInterval = mFootstepDashInterval;
        currentSeLabel = SE_LABEL::DASH;
        break;

    case PlayerMoveState::SQUAT_WALK:
        currentMoveSpeed = squatMoveSpeed;
        currentFootstepInterval = mSquatWalkInterval;
        currentSeLabel = SE_LABEL::SQUAT_WALK;

        break;

    default:
        currentMoveState = PlayerMoveState::WALK;
        currentMoveSpeed = walkMoveSpeed;
        currentFootstepInterval = mFootstepWalkInterval;
        currentSeLabel = SE_LABEL::WALK;

        break;
    }
}

/**
 * @brief 頭上の空間を確認し、入力に応じてしゃがみ姿勢の切り替えを開始する
 */
void PlayerMover::RequestSquat()
{
    if (currentSquatState == SquatState::UPTRANSITION ||
        currentSquatState == SquatState::DOWNTRANSITON)return;    //しゃがみ遷移中は入力うけつけない

    // ボタンが押されたら、しゃがみフラグを反転（立ち ⇄ しゃがみ）
    if (InputAction::Triggered(SQUAT))
    {
        // 立てない場合は遷移も効果音も開始せず、カメラと衝突形状をしゃがみ姿勢に保つ。
        if (currentSquatState == SquatState::SQUATTING && !HasStandingClearance())
        {
            return;
        }

        //音の設定
        SoundManager::GetInstance().PlaySE(SE_LABEL::Squat);
   
        squatElapsedTime = 0.0f;


        //一旦カメラの立ちとしゃがみの高さを使用
       // changeHeightOffset = (standingHeight - squatHeight) / 2;   //最終的に変更するオフセットの高さ

        switch(currentSquatState)
        {
            //しゃがんでたら立ち上がり
            case SquatState::SQUATTING:
            {
                currentSquatState = SquatState::UPTRANSITION;
                startSquatHeight = squatHeight;
                finishSquatHeight = standingHeight;
                startSquatCollisionHeight = squattingCollisionHeight;
                finishSquatCollisionHeight = standingCollisionHeight;

                break;
            }

            //立ってたらしゃがむ
            case SquatState::STANDING:
            {
                currentSquatState = SquatState::DOWNTRANSITON;
                startSquatHeight = standingHeight;
                finishSquatHeight = squatHeight;
                startSquatCollisionHeight = standingCollisionHeight;
                finishSquatCollisionHeight = squattingCollisionHeight;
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
    if (currentSquatState == SquatState::STANDING || currentSquatState == SquatState::SQUATTING)return;

  
    //しゃがみ状態から立ち上がっている途中で頭上に障害物が見つかったら、立ち上がるのを中断して再びしゃがみに戻す
    if (currentSquatState == SquatState::UPTRANSITION && !HasStandingClearance())
    {
        currentSquatState = SquatState::DOWNTRANSITON;
        squatElapsedTime = 0.0f;
        startSquatHeight = currentHeight;
        finishSquatHeight = squatHeight;
        startSquatCollisionHeight = currentCollisionHeight;
        finishSquatCollisionHeight = squattingCollisionHeight;
    }
  
    squatElapsedTime += deltaTime;

    const float progressRate = std::clamp( squatElapsedTime /squatDurationTime, 0.0f, 1.0f);
    currentHeight = std::lerp(startSquatHeight, finishSquatHeight, progressRate);
    currentCollisionHeight = std::lerp(startSquatCollisionHeight, finishSquatCollisionHeight, progressRate);
    ApplyHeight();
    //遷移終了
    if (progressRate >= 1.0f)
    {
        currentHeight = finishSquatHeight;
        squatElapsedTime = 0.0f;

        switch (currentSquatState)
        {
            //しゃがんでたら立ち上がり
            case SquatState::UPTRANSITION:
            {
                currentSquatState = SquatState::STANDING;

                break;
            }

            //立ってたらしゃがむ
            case SquatState::DOWNTRANSITON:
            {
                currentSquatState = SquatState::SQUATTING;
          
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
    if (!transform || !mCapsuleCollider || !mCapsuleCollider->GetEnable())
    {
        return true;
    }

    // CapsuleColliderと同じ最小高さを使い、球より小さい設定でも判定形状を一致させる。
    const float diameter = mCapsuleCollider->GetRadius() * 2.0f;
    const float crouchedHeight = (std::max)(squattingCollisionHeight, diameter);
    const float uprightHeight = (std::max)(standingCollisionHeight, diameter);
    if (uprightHeight <= crouchedHeight)
    {
        return true;
    }

    const Matrix world = transform->GetWorldMatrix();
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
    return !Physics::CapsuleCast(head, headMovement, mOwner, ALL_LAYER_MASK).isHit;
}


void PlayerMover::ApplyHeight()
{
    Vector3 cameraLocalPos =  cameraTransform->GetLocalPosition();
    cameraLocalPos.y = currentHeight;
    cameraTransform->SetLocalPosition(cameraLocalPos);

    mCapsuleCollider->SetRuntimeHeight(currentCollisionHeight);
   

}


void PlayerMover::DebugComponent()
{
    mPlayerCam.DebugGUI("Player Camera Object");

	ImGui::DragFloat("WalkMoveSpeed", &walkMoveSpeed, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat("DashMoveSpeed", &dashMoveSpeed, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("SquatMoveSpeed", &squatMoveSpeed, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("standingHeight", &standingHeight, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("squatHeight", &squatHeight, 0.1f, 0.0f, 100.0f);


    ImGui::DragFloat("standingCollisionHeight", &standingCollisionHeight, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("squattingCollisionHeight", &squattingCollisionHeight, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("Collision Skin Width", &mCollisionSkinWidth, 0.01f, 0.0f, 10.0f);
    mCollisionSkinWidth = (std::max)(mCollisionSkinWidth, 0.0f);
    
}


nlohmann::json PlayerMover::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["WalkMoveSpeed"] = walkMoveSpeed;
    compJson["DashMoveSpeed"] = dashMoveSpeed;

    //しゃがみ関係
    compJson["SquatMoveSpeed"] = squatMoveSpeed;

    compJson["standingHeight"] = standingHeight;
    compJson["squatHeight"] = squatHeight;

    //コライダー関連
    compJson["standingCollisionHeight"] = standingCollisionHeight;
    compJson["squattingCollisionHeight"] = squattingCollisionHeight;
    compJson["CollisionSkinWidth"] = mCollisionSkinWidth;

    compJson["PlayerCamera"] = mPlayerCam.GetUUID();




    return compJson;
}



void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
    //旧シーンデータのWalkSpeedも読み込めるようにする
    walkMoveSpeed = compJson.value("WalkMoveSpeed",compJson.value("WalkSpeed", walkMoveSpeed));
    dashMoveSpeed = compJson.value("DashMoveSpeed", dashMoveSpeed);
    squatMoveSpeed = compJson.value("SquatMoveSpeed", squatMoveSpeed);

    standingHeight = compJson.value("standingHeight", standingHeight);
    squatHeight = compJson.value("squatHeight", squatHeight);

    standingCollisionHeight = compJson.value("standingCollisionHeight", standingCollisionHeight);
    squattingCollisionHeight = compJson.value("squattingCollisionHeight", squattingCollisionHeight);
    mCollisionSkinWidth = (std::max)(0.0f, compJson.value("CollisionSkinWidth", mCollisionSkinWidth));

    mPlayerCam.SetUUID(compJson.value("PlayerCamera", ""));

}
