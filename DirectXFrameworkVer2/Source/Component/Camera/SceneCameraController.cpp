#include "SceneCameraController.h"
#include "System/GameLoop/GameTime.h"
#include "Physics/MathUtility.h"

#include "CameraComponent.h"
#include "GameObject.h"
#include "Transform.h"
#include "DebugInput.h"
#include "Debugger.h"

#include <SimpleMath.h>
#include <algorithm>
#include <cmath>
#include <imgui.h>

using namespace DirectX::SimpleMath;

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
SceneCameraController::SceneCameraController(GameObject* owner, int updateOrder)
    : Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("MoveSpeed", "移動速度", mMoveSpeed, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("FastMultiplier", "高速移動の倍率", mFastMultiplier, 0.1f, 1.0f, 20.0f);
	RegisterFloatProperty("LookSensitivity", "視点感度", mLookSensitivity, 0.01f, 0.01f, 2.0f);

}

void SceneCameraController::StartRuntime()
{
	InitView();
}

/**
 * @brief Edit中の初回操作前に現在のカメラ角度を復元する
 */
void SceneCameraController::StartEditor()
{
	InitView();
}

/**
 * @brief Edit中・Pause中もシーンカメラを移動できるよう、カメラ操作だけを実行する
 * @param deltaTime 前フレームからの経過時間
 */
void SceneCameraController::UpdateEditor(float deltaTime)
{
	UpdateViewInput(deltaTime);
}

/**
 * @brief 現在の回転から操作角度を復元し、EditからPlayへ移った後の入力で向きが飛ぶのを防ぐ
 */
void SceneCameraController::InitView()
{
	if (!mTransform) return;

    const Vector3 euler =  mTransform->QuaternionToEuler(mTransform->GetLocalRotation());

    mPitch = euler.x;
    mYaw = euler.y;
}

/**
 * @brief Play中にF3でシーンカメラを映しているとき、ゲーム内ポーズ中や時間倍率が0の間も、シーンカメラを動かせるようにする
 */
void SceneCameraController::UpdateUnscaled()
{
	// シーンカメラはゲームの中の物ではなく、ゲームを観察するための道具なので、ゲームの時間ではなく実時間で動かす。
	// UpdateRuntimeで動かすと、ゲーム内ポーズ中や時間倍率が0の間は呼ばれず、スローモーション中は移動まで遅くなる。
	UpdateViewInput(Time::GetUnscaledDeltaTime());
}

/**
 * @brief キーとマウスの入力をシーンカメラの移動と回転へ変換する
 * @param deltaTime 前フレームからの経過時間
 */
void SceneCameraController::UpdateViewInput(float deltaTime)
{
    if (!mTransform)
    {
        return;
    }

    if (!DebugInput::IsEnabled() || !mAcceptInput)
    {
        mIsRotating = false;
        return;
    }

    // 敵視点の間は画面がTransformと無関係な視点を映しているため、
    // 見えないままカメラが動いて、解除したときに位置を見失うのを防ぐ。
    if (IsShowingEnemyView())
    {
        mIsRotating = false;
        return;
    }

    if (!IsOperationButtonDown())
    {
        mIsRotating = false;
        return;
    }

    // ImGuiの上で右ボタンを押したときは、ImGuiの操作としてカメラを回さない。
    // F1でImGuiを隠している間はImGuiの入力状態が隠す前のまま残るため、ImGuiを直接見ずにDebuggerへ問い合わせる。
    if (!mIsRotating && Debugger::GetInstance().IsIMGUIUsingMouse())
    {
        return;
    }

    if (!mIsRotating)
    {
        GetCursorPos(&mMouseAnchor);
        mIsRotating = true;
    }
    else
    {
        POINT currentMouse{};
        GetCursorPos(&currentMouse);

        const float mouseDeltaX =
            static_cast<float>(currentMouse.x - mMouseAnchor.x);
        const float mouseDeltaY =
            static_cast<float>(currentMouse.y - mMouseAnchor.y);

        mYaw += mouseDeltaX * mLookSensitivity;
        mPitch += mouseDeltaY * mLookSensitivity;
        mPitch = std::clamp(mPitch, -89.0f, 89.0f);

        mTransform->SetLocalRotation(mPitch, mYaw, 0.0f);

        SetCursorPos(mMouseAnchor.x, mMouseAnchor.y);
    }

    const Quaternion rotation = mTransform->GetLocalRotation();
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(rotation);

    // カメラの向きに沿って移動できるよう、ローカルの前方・右方向をワールド方向へ変換する。
    Vector3 forward = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);
    Vector3 right = Vector3::TransformNormal(Vector3::UnitX, rotationMatrix);
    Vector3 movement = Vector3::Zero;

    if (DebugInput::GetKeyPress(VK_W)) movement += forward;
    if (DebugInput::GetKeyPress(VK_S)) movement -= forward;
    if (DebugInput::GetKeyPress(VK_D)) movement += right;
    if (DebugInput::GetKeyPress(VK_A)) movement -= right;
    if (DebugInput::GetKeyPress(VK_E)) movement += Vector3::UnitY;
    if (DebugInput::GetKeyPress(VK_Q)) movement -= Vector3::UnitY;

    // 入力がないときの正規化を避け、斜め移動だけ速度が増えることも防ぐ。
    if (movement.LengthSquared() <= MathUtility::ZeroEpsilon)
    {
        return;
    }

    movement.Normalize();

    float currentSpeed = mMoveSpeed;
    if (DebugInput::GetKeyPress(VK_SHIFT))
    {
        currentSpeed *= mFastMultiplier;
    }

    mTransform->SetWorldPosition(
        mTransform->GetWorldPosition() +
        movement * currentSpeed * deltaTime);
}

bool SceneCameraController::IsShowingEnemyView() const
{
    // 敵視点の設定が残っていても、対象の敵が見つからない間は通常のカメラで描かれるため、
    // 設定ではなく実際にカメラが上書きされているかで判定し、普段どおり操作できるようにする。
    const CameraComponent* camera = mOwner->GetComponent<CameraComponent>();
    return camera && camera->HasViewOverride();
}

bool SceneCameraController::IsOperationButtonDown()
{
    // Play中にシーンカメラを映している間、ゲームループはこのボタンでシーンカメラとプレイヤーのどちらを操作するかを分ける。
    // 判定がずれると両方が同時に動くため、シーンカメラ自身の判定と同じ関数を使わせる。
    return (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
}

void SceneCameraController::SetAcceptInput(bool acceptInput)
{
    mAcceptInput = acceptInput;
    if (!mAcceptInput)
    {
        mIsRotating = false;
    }
}

void SceneCameraController::FocusOn(const Vector3& center, float radius)
{
    if (!mTransform)
    {
        return;
    }

    // 向きを変えると操作中の視点が急に回って位置関係を見失うため、Unityと同じく向きは保ち、前後だけを合わせる。
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(mTransform->GetWorldRotation());
    const Vector3 forward = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);

    // 縦の視野角の半分をθとすると、半径rの球がちょうど画面に収まる距離は r / sinθ になる。
    // 画面の端に接しないよう余白を足し、小さな物でもニアクリップで切れない距離は確保する。
    constexpr float FramingMargin = 1.2f;
    constexpr float MinimumDistance = CameraComponent::NearPlane * 3.0f;
    const float halfFieldOfView = DirectX::XMConvertToRadians(CameraComponent::FieldOfViewDegrees * 0.5f);
    const float distance = (std::max)(radius / std::sin(halfFieldOfView) * FramingMargin, MinimumDistance);

    mTransform->SetWorldPosition(center - forward * distance);
}

/**
 * @details
 * - 合わせる先のワールド行列から、位置と回転を取り出す
 * - 親がいれば、ワールド回転を親の回転で打ち消してローカル回転へ直す
 * - 位置と回転をTransformへ設定し、操作用の角度を新しい回転から求め直す
 */
void SceneCameraController::MatchView(const Matrix& worldMatrix)
{
    if (!mTransform)
    {
        return;
    }

    Vector3 worldScale;
    Quaternion worldRotation;
    Vector3 worldPosition;
    // 拡大率を含んだ行列のまま回転として使うと、Transformへ設定したときに向きが歪むため、分解して回転だけを取り出す。
    // せん断を含んで分解できない行列では、誤った向きにせず今の姿勢を保つ。
    // SimpleMathのDecomposeはconstでないため、受け取った行列を写してから分解する。
    Matrix decomposedMatrix = worldMatrix;
    if (!decomposedMatrix.Decompose(worldScale, worldRotation, worldPosition))
    {
        return;
    }

    // Transformはローカル回転を保持し、world = local * parent の順で合成している。
    // シーンカメラがフォルダ用のGameObjectなどの子になっていても同じ向きになるよう、
    // 右から親のワールド回転の逆を掛けてローカル回転に直す。
    Quaternion localRotation = worldRotation;
    if (Transform* parent = mTransform->GetParent())
    {
        Quaternion parentRotation = parent->GetWorldRotation();
        parentRotation.Inverse(parentRotation);
        localRotation = worldRotation * parentRotation;
    }

    mTransform->SetWorldPosition(worldPosition);
    mTransform->SetLocalRotation(localRotation);

    // 操作中の角度（mYaw・mPitch）が古いままだと、次に右ボタンで回したときに元の向きへ飛ぶため、新しい回転から求め直す。
    InitView();
}

void SceneCameraController::DebugComponent()
{
	Component::DebugComponent();
    // 操作を受け付けない理由がInspectorから分かるようにする。
    if (IsShowingEnemyView())
    {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "Enemy View active (camera input disabled)");
    }
    ImGui::TextUnformatted("右ボタンを押しながらマウス: 視点を回す");
    ImGui::TextUnformatted("右ボタンを押しながらWASD: 移動");
    ImGui::TextUnformatted("右ボタンを押しながらQ/E: 下降/上昇");
    ImGui::TextUnformatted("右ボタンを押しながらShift: 速く移動");
}
