#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "Camera/FirstPersonCamera.h"
#include "CapsuleCollider.h"
#include "ComponentFactory.h"
#include "EngineTestSupport.h"
#include "GameObject.h"
#include "InputAction.h"
#include "Player/PlayerMover.h"
#include "Renderer.h"
#include "Transform.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;
	constexpr float StandingHeight = 12.0f;
	// 以下はPlayerMoverの既定値。シーンに保存されていない場合はこの値でリーンする。
	constexpr float LeanDistance = 3.5f;
	constexpr float LeanRollAngle = 12.0f;
	constexpr float LeanCollisionRadius = 1.5f;
	constexpr float SkinWidth = 0.05f;
	// Castは区間を二分探索して接触距離を求めるため、その分の誤差を許容する。
	constexpr float CastTolerance = 0.05f;

	float leanInput = 0.0f;
	bool isDashHeld = false;

	bool Near(float a, float b, float tolerance = 0.001f)
	{
		return std::fabs(a - b) <= tolerance;
	}

	/**
	 * @brief カメラの上方向が、プレイヤーから見て右へどれだけ傾いているかを返す
	 *
	 * カメラはプレイヤーの子なので、ローカル回転で上方向を変換したX成分がプレイヤーの右方向への傾きになる。
	 * @param cameraTransform 調べるカメラのTransform
	 * @return 上方向ベクトルの右方向成分。正なら頭が右へ傾いている
	 */
	float GetHeadTiltToRight(Transform* cameraTransform)
	{
		const Matrix rotation = Matrix::CreateFromQuaternion(cameraTransform->GetLocalRotation());
		return Vector3::TransformNormal(Vector3::Up, rotation).x;
	}

	/**
	 * @brief 実際のゲームループと同じく、移動とカメラの更新を指定フレーム数だけ進める
	 * @param mover 更新するPlayerMover
	 * @param camera 更新するFirstPersonCamera
	 * @param frames 進めるフレーム数
	 */
	void Step(PlayerMover* mover, FirstPersonCamera* camera, int frames)
	{
		for (int i = 0; i < frames; ++i)
		{
			StepRuntime(mover, FrameTime);
			StepRuntime(camera, FrameTime);
		}
	}

	/**
	 * @brief 指定した位置と大きさの箱を壁として置き、すぐに物理判定の対象にする
	 * @param scene 壁を置くシーン
	 * @param name オブジェクト名
	 * @param center ワールド中心
	 * @param size 各軸の大きさ
	 */
	void MakeWall(Scene& scene, const std::string& name, const Vector3& center, const Vector3& size)
	{
		GameObject* wall = GameObject::Instantiate(name);
		wall->GetTransform()->SetLocalPosition(center);
		wall->AddComponent<BoxCollider>()->SetSize(size.x, size.y, size.z);
		// 実行中に生成したオブジェクトは保留リストに入り、Castの探索対象に含まれない。
		// 毎フレームのシーン更新と同じく、StartRuntimeで保留分をシーンへ移して開始させる。
		scene.StartRuntime();
	}
}

// OS入力だけを置き換え、リーンとダッシュの入力をテストから直接与える。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Triggered(Action) { return false; }
bool InputAction::Pressed(Action action) { return sIsEnabled && action == Action::Dash && isDashHeld; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action action) { return (sIsEnabled && action == Action::Lean) ? leanInput : 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return { 0.0f, 0.0f }; }

/**
 * @brief リーンの横移動・傾きの向き・直立への復帰・ダッシュ中の解除・壁際での制限を、実際のPlayerMoverとCastで検証する
 * @return すべての検証が成功した場合は0、失敗した場合は1
 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/PlayerLeanTests/fixture", SceneName::DebugScene);

		// AlphaSceneと同じ寸法のプレイヤーと、その子の一人称カメラを作る。
		GameObject* player = GameObject::Instantiate("Player");
		player->AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 2.5f}, {"z", 0.0f}}}, {"Height", 15.0f}, {"Radius", 2.0f}});
		GameObject* cameraObject = GameObject::Instantiate("Camera");
		cameraObject->GetTransform()->SetParent(player->GetTransform(), false);
		FirstPersonCamera* camera = cameraObject->AddComponent<FirstPersonCamera>();
		PlayerMover* mover = player->AddComponent<PlayerMover>();
		mover->LoadComponent({{"PlayerCamera", cameraObject->GetUUID()}, {"standingHeight", StandingHeight}});
		scene->StartRuntime();

		Transform* cameraTransform = cameraObject->GetTransform();
		Transform* playerTransform = player->GetTransform();
		const Vector3 playerStart = playerTransform->GetWorldPosition();
		const float maxTilt = std::sin(DirectX::XMConvertToRadians(LeanRollAngle));

		// 押した直後は途中までしか動かず、視点が瞬間移動しない。
		leanInput = 1.0f;
		Step(mover, camera, 3);
		const float earlyX = cameraTransform->GetLocalPosition().x;
		Require(earlyX > 0.0f && earlyX < LeanDistance * 0.5f, "Lean must start gradually");

		// 押し続けると右へ最大までずれ、頭も右へ傾く。体（コライダー）は動かない。
		Step(mover, camera, 60);
		Require(Near(cameraTransform->GetLocalPosition().x, LeanDistance), "Right lean must reach the full distance");
		Require(Near(cameraTransform->GetLocalPosition().y, StandingHeight), "Lean must keep the eye height");
		Require(Near(GetHeadTiltToRight(cameraTransform), maxTilt), "Right lean must tilt the head to the right");
		Require(Vector3::Distance(playerTransform->GetWorldPosition(), playerStart) < 0.0001f, "Lean must not move the body");

		// 離すと直立へ戻る。
		leanInput = 0.0f;
		Step(mover, camera, 60);
		Require(Near(cameraTransform->GetLocalPosition().x, 0.0f) && Near(GetHeadTiltToRight(cameraTransform), 0.0f), "Release must return upright");

		// 左は右と対称になる。
		leanInput = -1.0f;
		Step(mover, camera, 60);
		Require(Near(cameraTransform->GetLocalPosition().x, -LeanDistance), "Left lean must reach the full distance");
		Require(Near(GetHeadTiltToRight(cameraTransform), -maxTilt), "Left lean must tilt the head to the left");
		leanInput = 0.0f;
		Step(mover, camera, 60);

		// ダッシュ中はリーン入力があっても直立のまま。
		isDashHeld = true;
		leanInput = 1.0f;
		Step(mover, camera, 60);
		Require(Near(cameraTransform->GetLocalPosition().x, 0.0f) && Near(GetHeadTiltToRight(cameraTransform), 0.0f), "Dash must cancel the lean");
		isDashHeld = false;
		leanInput = 0.0f;
		Step(mover, camera, 60);

		// 右の壁際では、カメラを包む球が壁の手前で止まる位置までしか傾かない。左側は制限されない。
		constexpr float WallFaceX = 4.0f;
		MakeWall(*scene, "RightWall", Vector3(WallFaceX + 1.0f, StandingHeight, 0.0f), Vector3(2.0f, 40.0f, 40.0f));
		leanInput = 1.0f;
		Step(mover, camera, 60);
		const float blockedX = cameraTransform->GetLocalPosition().x;
		const float expectedBlockedX = WallFaceX - LeanCollisionRadius - SkinWidth;
		Require(Near(blockedX, expectedBlockedX, CastTolerance),
			"Wall must stop the lean in front of it: " + std::to_string(blockedX));
		Require(blockedX + LeanCollisionRadius <= WallFaceX, "Camera sphere must not enter the wall");
		// 制限した分だけ傾きも小さくし、位置と傾きの比率を保つ。
		Require(Near(GetHeadTiltToRight(cameraTransform) / maxTilt, blockedX / LeanDistance, 0.01f), "Tilt must follow the blocked lean");
		leanInput = -1.0f;
		Step(mover, camera, 120);
		Require(Near(cameraTransform->GetLocalPosition().x, -LeanDistance), "Wall on the right must not block the left lean");
		leanInput = 0.0f;
		Step(mover, camera, 60);

		// プレイヤーを90度回すとリーン方向もワールドの-Zへ向き、その側の壁で止まる。
		// 正面になった右の壁とは平行に動くだけなので、リーンを妨げない。
		playerTransform->SetLocalRotation(0.0f, 90.0f, 0.0f);
		camera->SyncLookAnglesFromTransform();
		constexpr float SideWallFaceZ = -4.0f;
		MakeWall(*scene, "SideWall", Vector3(0.0f, StandingHeight, SideWallFaceZ - 1.0f), Vector3(40.0f, 40.0f, 2.0f));
		leanInput = 1.0f;
		Step(mover, camera, 60);
		const Vector3 rotatedCamera = cameraTransform->GetWorldPosition();
		Require(Near(rotatedCamera.x, 0.0f, CastTolerance), "Rotated lean must not move forward");
		Require(Near(rotatedCamera.z, SideWallFaceZ + LeanCollisionRadius + SkinWidth, CastTolerance),
			"Rotated lean must stop at the side wall: " + std::to_string(rotatedCamera.z));
		leanInput = 0.0f;
		Step(mover, camera, 60);
		Require(Near(cameraTransform->GetLocalPosition().x, 0.0f), "Rotated lean must return upright");

		SceneManager::GetInstance().Uninit();
		std::cout << "PASS: gradual start, right/left offset and tilt, body stays, release, dash cancel, wall clamp, rotated wall clamp\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
