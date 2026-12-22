#include "Component/Environment/DoorBehaviour.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "MeshCollider.h"
#include "Physics/CollisionMath.h"
#include "Physics/ITouchReceiver.h"
#include "Physics/PhysicsQuery.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;
	// シーンに置かれたドアと同じく、蝶番を原点にY軸回りに90度回して置く。
	// 板はローカルの+X方向へ伸びるため、ワールドでは蝶番から-Z方向へ伸び、板の面は±X方向を向く。
	constexpr float PlacedYaw = 90.0f;
	// 玄関から外へ出たことを判定する、AlphaSceneのクリア判定の箱
	constexpr const char* ClearTriggerId = "gameclear-exit-trigger-0001";

	/** @brief 検証に使うドアと周りのGameObjectのフィクスチャ */
	struct Fixture
	{
		GameObject* door = nullptr;
		DoorBehaviour* behaviour = nullptr;
		BoxCollider* box = nullptr;
		GameObject* pusher = nullptr;	//体でぶつかる側。位置だけを使う
		GameObject* blocker = nullptr;	//ドアの回る先に立つ人。カプセルの体を持つ
	};

	bool Near(float a, float b, float tolerance = 0.01f)
	{
		return std::fabs(a - b) <= tolerance;
	}

	/**
	 * @brief ドアを閉じた状態の配置へ戻し、閉じた向きを覚え直させる
	 * @param fixture 検証対象のフィクスチャ
	 */
	void ResetDoor(const Fixture& fixture)
	{
		fixture.behaviour->SetLocked(false);
		fixture.door->GetTransform()->SetLocalRotation(0.0f, PlacedYaw, 0.0f);
		fixture.behaviour->StartRuntime();
		// 回る先に人が居ない状態から始め、体に当たって止まる検証のときだけ近くへ置く。
		fixture.blocker->GetTransform()->SetLocalPosition(Vector3(100.0f, 0.0f, 100.0f));
	}

	/**
	 * @brief 指定した位置からドアへ体を押し当て続け、ドアの更新を進める
	 * @param fixture 検証対象のフィクスチャ
	 * @param pusherPosition ぶつかる側の位置
	 * @param seconds 押し続ける時間
	 * @param pushSpeed ぶつかる側が進もうとしている速さ。0なら勢いを伝えない
	 */
	void Push(const Fixture& fixture, const Vector3& pusherPosition, float seconds, float pushSpeed = 0.0f)
	{
		fixture.pusher->GetTransform()->SetLocalPosition(pusherPosition);
		TouchEvent touch{};
		touch.position = pusherPosition;
		touch.pushSpeed = pushSpeed;
		touch.source = fixture.pusher;
		const int frames = static_cast<int>(std::lround(seconds / FrameTime));
		for (int frame = 0; frame < frames; ++frame)
		{
			// プレイヤーの移動と同じく、当たったGameObjectへ受け取り手を探して接触を知らせる経路を通す。
			Require(ITouchReceiver::Send(fixture.door, touch), "Door must receive touches");
			StepRuntime(fixture.behaviour, FrameTime);
		}
	}

	/** @brief 押さずにドアの更新だけを進める */
	void Wait(const Fixture& fixture, float seconds)
	{
		const int frames = static_cast<int>(std::lround(seconds / FrameTime));
		for (int frame = 0; frame < frames; ++frame)
		{
			StepRuntime(fixture.behaviour, FrameTime);
		}
	}

	/** @brief 板の中央のワールド座標。押された側の反対へ動いたかを、板の位置で確かめるために使う */
	Vector3 PanelCenter(const Fixture& fixture)
	{
		return Vector3(fixture.box->GetWorldBox().Center);
	}

	/**
	 * @brief 押した側の反対へ開き、押すのをやめると惰性で止まり、開く範囲の端で止まることを確かめる
	 */
	void TestPush(const Fixture& fixture)
	{
		// 板の面の+X側から押すと、板は-X側へ回る。
		ResetDoor(fixture);
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 0.25f);
		std::cout << "pushed from +X: angle=" << fixture.behaviour->GetOpenAngle() << " panelX=" << PanelCenter(fixture).x << '\n';
		Require(PanelCenter(fixture).x < -0.3f, "Door pushed from +X must swing toward -X");

		// 反対の-X側から押すと、板は+X側へ回る。
		ResetDoor(fixture);
		Push(fixture, Vector3(-1.0f, 0.0f, -1.93f), 0.25f);
		std::cout << "pushed from -X: angle=" << fixture.behaviour->GetOpenAngle() << " panelX=" << PanelCenter(fixture).x << '\n';
		Require(PanelCenter(fixture).x > 0.3f, "Door pushed from -X must swing toward +X");

		// 押すのをやめても惰性で少し回り続け、減衰して止まる。
		ResetDoor(fixture);
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 0.1f);
		const float releasedAngle = std::fabs(fixture.behaviour->GetOpenAngle());
		Wait(fixture, 0.2f);
		const float coastingAngle = std::fabs(fixture.behaviour->GetOpenAngle());
		Require(coastingAngle > releasedAngle, "Door must keep swinging after the push ends");
		Wait(fixture, 3.0f);
		const float stoppedAngle = fixture.behaviour->GetOpenAngle();
		Wait(fixture, 0.5f);
		Require(Near(fixture.behaviour->GetOpenAngle(), stoppedAngle), "Door must come to rest after coasting");

		// 押し続けても、開く範囲の端（既定は90度）より先へは回らない。
		ResetDoor(fixture);
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 3.0f);
		Require(Near(std::fabs(fixture.behaviour->GetOpenAngle()), 90.0f), "Door must stop at the open limit");

		// 開く範囲はドアごとに設定でき、片側にしか開かないドアも作れる。
		ResetDoor(fixture);
		fixture.behaviour->LoadComponent({ {"MinOpenAngle", 0.0f}, {"MaxOpenAngle", 60.0f} });
		Push(fixture, Vector3(-1.0f, 0.0f, -1.93f), 1.0f);
		Require(Near(fixture.behaviour->GetOpenAngle(), 0.0f), "Door must not open past a zero limit");
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 3.0f);
		Require(Near(fixture.behaviour->GetOpenAngle(), 60.0f), "Door must stop at a custom limit");
		fixture.behaviour->LoadComponent({ {"MinOpenAngle", -90.0f}, {"MaxOpenAngle", 90.0f} });

		// 板の延長線上から押されても、どちらへ回すか決まらないので回さない。
		ResetDoor(fixture);
		Push(fixture, Vector3(0.0f, 0.0f, -6.0f), 0.5f);
		Require(Near(fixture.behaviour->GetOpenAngle(), 0.0f), "Push along the door edge must not rotate it");

		// 施錠中は押されても動かない。
		ResetDoor(fixture);
		fixture.behaviour->SetLocked(true);
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 0.5f);
		Require(Near(fixture.behaviour->GetOpenAngle(), 0.0f), "Locked door must not be pushed open");
	}

	/**
	 * @brief 押す勢いが強いほど速く開き、勢いが分からない接触では従来と同じ速さで開くことを確かめる
	 */
	void TestPushSpeed(const Fixture& fixture)
	{
		// 同じ時間だけ押し、開いた角度で回る速さを比べる。開く範囲の端に届かない短い時間にする。
		const Vector3 pusherPosition(1.0f, 0.0f, -1.93f);
		constexpr float PushSeconds = 0.1f;
		auto openAngleAfterPush = [&](float pushSpeed)
		{
			ResetDoor(fixture);
			Push(fixture, pusherPosition, PushSeconds, pushSpeed);
			return std::fabs(fixture.behaviour->GetOpenAngle());
		};

		// プレイヤーのしゃがみ・歩き・ダッシュの速さ（AlphaSceneでは15・18・40）で押す。
		const float unknownAngle = openAngleAfterPush(0.0f);
		const float squatAngle = openAngleAfterPush(15.0f);
		const float walkAngle = openAngleAfterPush(18.0f);
		const float dashAngle = openAngleAfterPush(40.0f);
		const float hugeAngle = openAngleAfterPush(1000.0f);
		std::cout << "push speed angles: unknown=" << unknownAngle << " squat=" << squatAngle << " walk=" << walkAngle
			<< " dash=" << dashAngle << " huge=" << hugeAngle << '\n';

		// 基準の速さ（歩き）で押すと、勢いを伝えない接触と同じ既定の速さで開く。
		Require(Near(walkAngle, unknownAngle, 0.1f), "Walking into a door must open it at the default speed");
		// 開いた角度は回す速さに比例するので、速さの比で比べる。しゃがみは歩きの15/18倍で開く。
		Require(Near(squatAngle / walkAngle, 15.0f / 18.0f, 0.05f), "Creeping into a door must open it more slowly in proportion to the speed");
		// ダッシュは比例させると約267度/秒になるが、上限の200度/秒で抑えられ、0.1秒で20度開く。
		Require(dashAngle > walkAngle, "Dashing into a door must open it faster than walking");
		Require(Near(dashAngle, 20.0f, 0.5f), "Dashing into a door must be capped at the maximum push speed");
		Require(hugeAngle <= 20.0f + 0.5f, "Door must not open faster than the maximum push speed");
	}

	/**
	 * @brief 閉じる向きへゆっくり回ると閉じた位置でぴったり止まり、勢いよく押すと通り過ぎることを確かめる
	 */
	void TestCloseSnap(const Fixture& fixture)
	{
		const Vector3 openSide(-1.0f, 0.0f, -1.93f);
		const Vector3 closeSide(1.0f, 0.0f, -1.93f);
		// 押して閉める動きで閉じた位置に止まる仕組みを確かめるため、歩いて押す速さ（120度/秒）でも止まる設定にする。
		// シーンの初期値（15度/秒）では、惰性で減速しきる直前の動きだけが止まる。
		fixture.behaviour->LoadComponent({ {"CloseSnapAngle", 8.0f}, {"CloseSnapSpeed", 150.0f} });
		// 少し開いた状態を作る。開いた後に惰性で止まるまで待つ。
		// 大きく開くと、押す位置が板の反対側に回り込み、閉める向きではなく開く向きに押してしまうため、20度ほどに留める。
		auto openDoor = [&]()
		{
			ResetDoor(fixture);
			Push(fixture, openSide, 0.1f, 9.0f);
			Wait(fixture, 2.0f);
			return fixture.behaviour->GetOpenAngle();
		};

		// 歩く速さで押し閉めると、閉じた位置を通り過ぎずにぴったり0度で止まり、押し続けても閉じたままになる。
		const float openedAngle = openDoor();
		Require(std::fabs(openedAngle) > 10.0f && std::fabs(openedAngle) < 45.0f, "Door must be slightly open before testing the close snap");
		Push(fixture, closeSide, 1.0f, 18.0f);
		std::cout << "close snap: opened=" << openedAngle << " walk-closed=" << fixture.behaviour->GetOpenAngle() << '\n';
		Require(fixture.behaviour->GetOpenAngle() == 0.0f, "Walking a door shut must keep it exactly closed while still pushing");
		Wait(fixture, 2.0f);
		Require(fixture.behaviour->GetOpenAngle() == 0.0f, "A door walked shut must stay closed");

		// 押すのを少しやめた後なら、同じ側からでも歩いて押し開けられる。
		Push(fixture, closeSide, 0.2f, 18.0f);
		std::cout << "close snap: reopened=" << fixture.behaviour->GetOpenAngle() << '\n';
		Require(openedAngle * fixture.behaviour->GetOpenAngle() < 0.0f, "A closed door must open again after the push is released");

		// 勢いよく押すと、閉じた位置を通り過ぎて反対側へ開く。
		openDoor();
		Push(fixture, closeSide, 0.3f, 40.0f);
		const float dashAngle = fixture.behaviour->GetOpenAngle();
		std::cout << "close snap: dash-through=" << dashAngle << '\n';
		Require(openedAngle * dashAngle < 0.0f, "Dashing into a door must swing it through the closed position");

		// 閉じた位置から開き始めるときは吸い付けず、ゆっくり押しても開ける。
		ResetDoor(fixture);
		Push(fixture, openSide, 0.2f, 9.0f);
		Require(std::fabs(fixture.behaviour->GetOpenAngle()) > 0.0f, "A slow push must still open a closed door");

		// 手で回しているときは、閉じた位置の近くまで回すと0度に吸い付く。
		ResetDoor(fixture);
		const Vector3 grabPosition(3.0f, 0.0f, -1.93f);
		fixture.pusher->GetTransform()->SetLocalPosition(grabPosition);
		fixture.behaviour->OnInteractStart(fixture.pusher);
		auto moveHandTo = [&](float degrees)
		{
			const Vector3 handPosition = Vector3::Transform(grabPosition, Matrix::CreateRotationY(DirectX::XMConvertToRadians(degrees)));
			fixture.pusher->GetTransform()->SetLocalPosition(handPosition);
			fixture.behaviour->OnInteracting(fixture.pusher);
		};
		moveHandTo(30.0f);
		Require(Near(fixture.behaviour->GetOpenAngle(), 30.0f, 0.1f), "Door must follow the hand outside the snap range");
		moveHandTo(5.0f);
		std::cout << "close snap: grab at 5 deg -> " << fixture.behaviour->GetOpenAngle() << '\n';
		Require(fixture.behaviour->GetOpenAngle() == 0.0f, "Door held near the closed position must snap shut");
		fixture.behaviour->OnInteractEnd(fixture.pusher);

		// シーンの初期値に戻し、ごくゆっくり閉めた場合は閉じた位置でぴったり止まることを確かめる。
		fixture.behaviour->LoadComponent({ {"CloseSnapAngle", 5.0f}, {"CloseSnapSpeed", 15.0f} });
		// 押す速さ2は、基準の18に対して約13度/秒で回り、止める上限の15度/秒を下回る。
		const float slightlyOpened = openDoor();
		Push(fixture, closeSide, 3.0f, 2.0f);
		std::cout << "close snap (scene defaults): opened=" << slightlyOpened << " slow-closed=" << fixture.behaviour->GetOpenAngle() << '\n';
		Require(fixture.behaviour->GetOpenAngle() == 0.0f, "A door eased shut must stop exactly closed with the scene settings");
	}

	/**
	 * @brief 回る先に人が立っていると、体へ食い込む手前で止まることを確かめる
	 */
	void TestBlockedByCharacter(const Fixture& fixture)
	{
		ResetDoor(fixture);
		// 板が-X側へ回っていく途中、蝶番から2ほど離れた位置に人を立たせる。
		fixture.blocker->GetTransform()->SetLocalPosition(Vector3(-2.5f, 0.0f, -2.0f));
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 3.0f);

		const float angle = fixture.behaviour->GetOpenAngle();
		std::cout << "blocked angle=" << angle << '\n';
		Require(angle > 5.0f && angle < 85.0f, "Door must stop part way when a character stands in its swing");

		Vector3 normal;
		Vector3 position;
		const bool overlaps = CollisionMath::CapsuleOverlapsBox(
			fixture.blocker->GetComponent<CapsuleCollider>()->GetWorldCapsule(), fixture.box->GetWorldBox(), normal, position);
		Require(!overlaps, "Door must not sink into the character");

		// 人がどくと、押せばまた開く。
		fixture.blocker->GetTransform()->SetLocalPosition(Vector3(100.0f, 0.0f, 100.0f));
		Push(fixture, Vector3(1.0f, 0.0f, -1.93f), 3.0f);
		Require(Near(fixture.behaviour->GetOpenAngle(), 90.0f), "Door must open again once the character moves away");
	}

	/**
	 * @brief 掴んで回す操作が、配置した向きから飛ばずに手の動きへ付いてくることを確かめる
	 */
	void TestGrab(const Fixture& fixture)
	{
		ResetDoor(fixture);
		const Quaternion closedRotation = fixture.door->GetTransform()->GetWorldRotation();

		// 掴んだだけでは向きが変わらない。以前は配置の90度を無視して0度へ飛んでいた。
		const Vector3 grabPosition(3.0f, 0.0f, -1.93f);
		fixture.pusher->GetTransform()->SetLocalPosition(grabPosition);
		fixture.behaviour->OnInteractStart(fixture.pusher);
		fixture.behaviour->OnInteracting(fixture.pusher);
		Require(std::fabs(fixture.door->GetTransform()->GetWorldRotation().Dot(closedRotation)) > 0.9999f,
			"Grabbing must not snap the door away from its placed rotation");

		// 蝶番の周りを30度回り込むと、ドアも同じだけ開く。
		const Vector3 movedPosition = Vector3::Transform(grabPosition, Matrix::CreateRotationY(DirectX::XMConvertToRadians(30.0f)));
		fixture.pusher->GetTransform()->SetLocalPosition(movedPosition);
		fixture.behaviour->OnInteracting(fixture.pusher);
		std::cout << "grab angle=" << fixture.behaviour->GetOpenAngle() << '\n';
		Require(Near(fixture.behaviour->GetOpenAngle(), 30.0f, 0.1f), "Door must follow the hand around the hinge");

		// 掴んでいる間は、体でぶつかっても押す処理は働かない。手の位置は変えずに接触だけを知らせる。
		TouchEvent touch{};
		touch.position = Vector3(-1.0f, 0.0f, -1.93f);
		touch.source = fixture.pusher;
		fixture.behaviour->OnTouched(touch);
		fixture.behaviour->OnInteracting(fixture.pusher);
		Require(Near(fixture.behaviour->GetOpenAngle(), 30.0f, 0.1f), "Touches must be ignored while the door is held");
		fixture.behaviour->OnInteractEnd(fixture.pusher);
	}

	/** @brief ポーズ中にボタンを離しても、再開後にドアが手へ付いてこないことを確認する */
	void TestGrabAcrossPause(const Fixture& fixture)
	{
		ResetDoor(fixture);
		const Vector3 grabPosition(3.0f, 0.0f, -1.93f);
		fixture.pusher->GetTransform()->SetLocalPosition(grabPosition);
		fixture.behaviour->OnInteractStart(fixture.pusher);
		const Vector3 movedPosition = Vector3::Transform(grabPosition, Matrix::CreateRotationY(DirectX::XMConvertToRadians(30.0f)));
		fixture.pusher->GetTransform()->SetLocalPosition(movedPosition);
		fixture.behaviour->OnInteracting(fixture.pusher);
		const float pausedAngle = fixture.behaviour->GetOpenAngle();
		Require(Near(pausedAngle, 30.0f, 0.1f), "The door must be held open before pause");

		Time::SetGamePaused(true);
		Time::BeginFrame(FrameTime);
		Require(Time::GetDeltaTime() == 0.0f, "The gameplay pass is skipped while paused");
		Require(Near(fixture.behaviour->GetOpenAngle(), pausedAngle), "A grabbed door must keep its angle during pause");

		// UIマップでボタンを離した場合、ドアにOnInteractEndは通知されない。
		Time::RequestGameResume();
		StepRuntime(fixture.behaviour, FrameTime);
		const float resumedAngle = fixture.behaviour->GetOpenAngle();
		Require(std::isfinite(resumedAngle), "The resumed door must keep a finite angle after zero-time frames");
		fixture.pusher->GetTransform()->SetLocalPosition(grabPosition);
		fixture.behaviour->OnInteracting(fixture.pusher);
		Require(Near(fixture.behaviour->GetOpenAngle(), resumedAngle), "A released grab must not move the door on Resume");
	}

	/**
	 * @brief 調べる箱が、プレイヤーや敵の体以外のColliderに重なるか調べる
	 * @param door 調べるドア。自身と子のColliderは除く
	 * @param probe 調べる箱を持つGameObject。自身は除く
	 * @param probeBox 調べる箱
	 * @param world 調べる箱を置くワールド行列
	 * @return 重なった相手の名前。重ならなければ空
	 */
	std::string FindWallHit(GameObject* door, GameObject* probe, BoxCollider* probeBox, const Matrix& world)
	{
		std::string hitName;
		const DirectX::BoundingOrientedBox probeWorldBox = probeBox->GetWorldBox(world);
		PhysicsQueryFilter filter{ door, probe, AllLayerMask };
		TraversePhysicsColliders(filter, [&](Collider* collider, GameObject* object, Transform*)
			{
				// 人の体はドア自身が避けるので、ここでは壁や家具だけを調べる。
				if (dynamic_cast<CapsuleCollider*>(collider))
				{
					return true;
				}
				// 玄関の外のクリア判定は見えない箱で、ドアは体以外の当たりでは止まらず素通りするため、食い込みとして扱わない。
				if (object->GetUUID() == ClearTriggerId)
				{
					return true;
				}
				bool hit = false;
				if (BoxCollider* box = dynamic_cast<BoxCollider*>(collider))
				{
					hit = probeWorldBox.Intersects(box->GetWorldBox());
				}
				else if (MeshCollider* mesh = dynamic_cast<MeshCollider*>(collider))
				{
					hit = mesh->IntersectsBox(*probeBox, world);
				}
				if (hit)
				{
					hitName = object->GetName();
				}
				return !hit;
			});
		return hitName;
	}

	/**
	 * @brief AlphaSceneのドアがすべて有効で、閉じた状態で入口に収まり、開く範囲のどこでも壁や家具に食い込まないことを確かめる
	 *
	 * ドアの板そのままの大きさで調べると、蝶番の付け根と先端が枠に接しているため、閉じた状態でも当たってしまう。
	 * そこで板の蝶番寄り20%・先端5%・上下20%ずつと厚みの半分を除いた内側の箱で、壁へ大きく食い込まないかを調べる。
	 */
	void TestAlphaSceneDoors()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		// 生成待ちのGameObjectを配置し、親子関係を復元してワールド行列を確定させてから当たりを調べる。
		scene->StartEditor();
		scene->UpdateEditor(0.0f);

		GameObject* probe = GameObject::Instantiate("DoorProbe");
		BoxCollider* probeBox = probe->AddComponent<BoxCollider>();
		scene->UpdateEditor(0.0f);

		int doorCount = 0;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			DoorBehaviour* door = object->GetComponent<DoorBehaviour>();
			if (!door || object == probe)
			{
				continue;
			}
			++doorCount;
			Require(object->IsActive(), "Every door in AlphaScene must be active: " + object->GetUUID());

			BoxCollider* box = object->GetComponent<BoxCollider>();
			Require(box != nullptr, "Door must have a box collider");
			const Vector3 center = box->GetCenter();
			const Vector3 size = box->GetSize();
			const float hingeSideX = center.x - size.x * 0.5f;
			probeBox->SetCenter(hingeSideX + size.x * 0.575f, center.y, center.z);
			probeBox->SetSize(size.x * 0.75f, size.y * 0.6f, size.z * 0.5f);

			// DoorBehaviourと同じく、閉じた向きから開き角度だけY軸回りに回したワールド行列で調べる。
			Vector3 scale;
			Quaternion rotation;
			Vector3 position;
			Matrix world = object->GetTransform()->GetWorldMatrix();
			world.Decompose(scale, rotation, position);
			const Vector3 forward = object->GetTransform()->GetForward();
			const float closedYaw = DirectX::XMConvertToDegrees(std::atan2(forward.x, forward.z));
			auto worldAt = [&](float openAngle)
			{
				return Matrix::CreateScale(scale) *
					Matrix::CreateRotationY(DirectX::XMConvertToRadians(closedYaw + openAngle)) *
					Matrix::CreateTranslation(position);
			};

			// 範囲の両端まで1度ずつ回し、どの角度でも壁や家具に当たらないことを確かめる。
			for (int angle = static_cast<int>(door->GetMinOpenAngle()); angle <= static_cast<int>(door->GetMaxOpenAngle()); ++angle)
			{
				const std::string hit = FindWallHit(object, probe, probeBox, worldAt(static_cast<float>(angle)));
				Require(hit.empty(), "Door " + object->GetUUID() + " must not hit " + hit + " at " + std::to_string(angle) + " degrees");
			}
		}
		// 普通のドア4枚と、板で打ち付けた玄関のドア1枚
		Require(doorCount == 5, "AlphaScene must contain five doors, got " + std::to_string(doorCount));
	}
}

int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/DoorPushTests/fixture", SceneName::Title);

		// シーンのHouseDoor_Standardと同じ寸法のColliderを持つドア。拡大率は1にしている。
		Fixture fixture;
		fixture.door = GameObject::Instantiate("Door");
		fixture.box = fixture.door->AddComponent<BoxCollider>();
		fixture.box->SetSize(3.86f, 6.44f, 0.67f);
		fixture.box->SetCenter(1.93f, 3.28f, 0.0f);
		GameObject* hinge = GameObject::Instantiate("DoorHinge");
		hinge->GetTransform()->SetParent(fixture.door->GetTransform(), false);
		fixture.behaviour = fixture.door->AddComponent<DoorBehaviour>();
		fixture.behaviour->LoadComponent({ {"HingeObject", hinge->GetUUID()} });
		fixture.door->GetTransform()->SetLocalRotation(0.0f, PlacedYaw, 0.0f);

		fixture.pusher = GameObject::Instantiate("Pusher");
		fixture.blocker = GameObject::Instantiate("Blocker");
		CapsuleCollider* capsule = fixture.blocker->AddComponent<CapsuleCollider>();
		capsule->SetRadius(0.5f);
		capsule->SetHeight(2.0f);
		capsule->SetCenter(0.0f, 1.0f, 0.0f);

		// 後から生成したGameObjectはシーンの開始処理で配置されるため、ここで開始してから検証する。
		scene->StartRuntime();

		TestPush(fixture);
		TestPushSpeed(fixture);
		TestCloseSnap(fixture);
		TestBlockedByCharacter(fixture);
		TestGrab(fixture);
		TestGrabAcrossPause(fixture);
		TestAlphaSceneDoors();

		manager.Uninit();
		std::cout << "PASS: push direction both sides, coasting, open limits, edge push, locked door, push speed, close snap, character blocking, grab without snapping, AlphaScene door placement\n";
		// _Exitは出力をバッファへ残したまま終わるため、結果を書き出してから終える。
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
