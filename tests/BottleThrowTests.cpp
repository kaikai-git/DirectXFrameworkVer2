#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyHearing.h"
#include "Component/Enemy/EnemyMover.h"
#include "Component/Enemy/EnemyTouch.h"
#include "Component/Item/BottleItem.h"
#include "Component/NavMesh/NavMeshAgent.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/Animation/Animator.h"
#include "Component/Player/PlayerMover.h"
#include "CapsuleCollider.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "InputAction.h"
#include "ISoundObserver.h"
#include "MeshCollider.h"
#include "NavigationSystem.h"
#include "Physics/Physics.h"
#include "Physics/ProjectileMath.h"
#include "RenderTestSupport.h"
#include "Renderer.h"
#include "ResolvedSoundEvent.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include "TrajectoryRibbonRenderer.h"
#include "EngineTestSupport.h"
#include <ScreenGrab.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <wincodec.h>
#include "RuntimeTestSupport.h"
#pragma comment(lib, "windowscodecs.lib")

// テスト中は構えボタンを押し続け、PlayerInventoryが投擲モーションを途中で取り消さないようにする。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Pressed(Action action)
{
	return sIsEnabled && sCurrentActionMap == ActionMap::Player && action == Action::AimItem;
}
bool InputAction::Triggered(Action) { return false; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return { 0.0f, 0.0f }; }

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	// AlphaSceneの瓶と同じ設定で検証し、シーンの調整値のままで成り立つことを確かめる。
	constexpr float SceneThrowForce = 130.0f;
	constexpr float SceneThrowAngle = 10.0f;
	constexpr float SceneGravity = 150.0f;

	constexpr float CeilingHeight = 40.0f;
	constexpr float WallFaceZ = 49.0f;
	constexpr float TableTopHeight = 12.0f;
	constexpr float SurfaceTolerance = 0.6f;
	// 視線が軸と完全に平行だと、DirectXMathのOBB判定は大きな箱に対して誤差で重なりを見逃すことがある。
	// 実際の操作ではまず起きない状況なので、わずかに斜めへ向けて判定の不具合と切り分ける。
	constexpr float AimSkew = 0.03f;

	/** @brief 検証で発生した音を受け取る */
	class SoundRecorder : public ISoundObserver
	{
	public:
		std::vector<ResolvedSoundEvent> events;
		void OnSoundEmitted(const ResolvedSoundEvent& soundEvent) override { events.push_back(soundEvent); }
	};

	/**
	 * @brief 指定した場所に箱型のColliderを持つ障害物を作る
	 * @param name 名前
	 * @param center 中心のワールド座標
	 * @param size 大きさ
	 * @return 作成したGameObject
	 */
	GameObject* MakeBlock(const std::string& name, const Vector3& center, const Vector3& size)
	{
		GameObject* block = GameObject::Instantiate(name);
		block->GetTransform()->SetLocalPosition(center);
		block->AddComponent<BoxCollider>()->SetSize(size.x, size.y, size.z);
		return block;
	}

	/**
	 * @brief 三角形を2枚並べた水平な四角形を、NavMeshの入力形状へ追加する
	 * @param minimum X・Zの最小側の角
	 * @param maximum X・Zの最大側の角
	 * @param height 面の高さ
	 * @param vertices 頂点の追加先
	 * @param indices インデックスの追加先
	 */
	void AppendNavQuad(const Vector2& minimum, const Vector2& maximum, float height, std::vector<float>& vertices, std::vector<int>& indices)
	{
		const int first = static_cast<int>(vertices.size() / 3);
		const float corners[4][2] = { { minimum.x, minimum.y }, { minimum.x, maximum.y }, { maximum.x, maximum.y }, { maximum.x, minimum.y } };
		for (const float (&corner)[2] : corners)
		{
			vertices.insert(vertices.end(), { corner[0], height, corner[1] });
		}
		// Recastは上向きの面だけを歩行可能とするため、上から見て法線が+Yになる順に並べる。
		indices.insert(indices.end(), { first, first + 1, first + 2, first, first + 2, first + 3 });
	}

	/**
	 * @brief 点から折れ線までの最短距離を求める
	 * @param points 折れ線の頂点
	 * @param position 調べる点
	 * @return 最短距離
	 */
	float DistanceToPolyline(const std::vector<Vector3>& points, const Vector3& position)
	{
		float nearest = FLT_MAX;
		for (std::size_t index = 0; index + 1 < points.size(); ++index)
		{
			const Vector3 segment = points[index + 1] - points[index];
			const float lengthSquared = segment.LengthSquared();
			// 線分上で最も近い点の割合を、線分方向への射影から求める。
			const float rate = lengthSquared > 0.0f ? std::clamp((position - points[index]).Dot(segment) / lengthSquared, 0.0f, 1.0f) : 0.0f;
			nearest = (std::min)(nearest, (position - (points[index] + segment * rate)).Length());
		}
		return nearest;
	}

	/** @brief 刻み幅を変えても飛行計算が同じ放物線上の点を返すことを確認する */
	void TestFlightStepIndependence()
	{
		const ProjectileMath::ProjectileData start{ Vector3(1.0f, 20.0f, -3.0f), Vector3(30.0f, 60.0f, 80.0f) };
		const ProjectileMath::ProjectileData direct = ProjectileMath::AdvanceFlight(start, SceneGravity, 1.0f);

		// フレーム時間が変動する実投擲を模して、不揃いな刻みで同じ時間だけ進める。
		ProjectileMath::ProjectileData stepped = start;
		float elapsed = 0.0f;
		const std::array<float, 5> steps = { 1.0f / 60.0f, 1.0f / 30.0f, 1.0f / 144.0f, 1.0f / 20.0f, 1.0f / 75.0f };
		for (std::size_t index = 0; elapsed + steps[index % steps.size()] < 1.0f; ++index)
		{
			stepped = ProjectileMath::AdvanceFlight(stepped, SceneGravity, steps[index % steps.size()]);
			elapsed += steps[index % steps.size()];
		}
		stepped = ProjectileMath::AdvanceFlight(stepped, SceneGravity, 1.0f - elapsed);

		Require((stepped.position - direct.position).Length() < 0.001f, "Flight position must not depend on the step size");
		Require((stepped.velocity - direct.velocity).Length() < 0.001f, "Flight velocity must not depend on the step size");
		Require(std::fabs(direct.position.y - (20.0f + 60.0f - 0.5f * SceneGravity)) < 0.001f, "Flight must follow constant gravity");
	}

	/** @brief リボンの断面の幅・向き・不透明度と、着弾点の光の形を確認する */
	void TestRibbonGeometry()
	{
		const Vector3 camera = Vector3::Zero;
		std::vector<Vector3> points;
		for (int index = 0; index <= 20; ++index)
		{
			const float time = static_cast<float>(index) / 20.0f;
			points.emplace_back(1.0f + time * 8.0f, -0.5f + time * 30.0f - time * time * 25.0f, 2.0f + time * 90.0f);
		}

		constexpr float StartWidth = 0.02f;
		constexpr float EndWidth = 0.003f;
		const Color color(0.9f, 0.9f, 0.9f, 0.8f);
		std::vector<Vertex2D> vertices;
		TrajectoryRibbonRenderer::AppendRibbonVertices(points, camera, StartWidth, EndWidth, color, false, vertices);

		// 1区間は断面の4頂点の間に3枚の四角形を持ち、四角形は6頂点からなる。
		constexpr std::size_t VerticesPerSegment = 18;
		const std::size_t segmentCount = points.size() - 1;
		Require(vertices.size() == segmentCount * VerticesPerSegment, "Ribbon must cover every segment");

		float previousRatio = FLT_MAX;
		Vector3 previousSide = Vector3::Zero;
		for (std::size_t segment = 0; segment < segmentCount; ++segment)
		{
			// AppendQuadの並びから、区間の手前側の断面の両端を取り出す。
			const Vertex2D& left = vertices[segment * VerticesPerSegment];
			const Vertex2D& right = vertices[segment * VerticesPerSegment + 13];
			const Vector3 side = right.position - left.position;
			const Vector3 toCamera = camera - points[segment];
			const float ratio = side.Length() / toCamera.Length();

			Require(ratio < previousRatio, "Ribbon must get thinner on screen toward the impact point");
			Require(std::fabs(side.Dot(toCamera)) < 0.0001f * side.Length() * toCamera.Length(), "Ribbon must face the camera");
			Require(segment == 0 || side.Dot(previousSide) > 0.0f, "Ribbon must not twist");
			Require(left.color.A() == 0.0f && right.color.A() == 0.0f, "Ribbon edges must be transparent to look smooth");
			previousRatio = ratio;
			previousSide = side;
		}
		const float firstRatio = (vertices[13].position - vertices[0].position).Length() / (camera - points[0]).Length();
		Require(std::fabs(firstRatio - StartWidth) < 0.0001f, "Ribbon must start with the start width");
		const Vector3 lastLeft = vertices[(segmentCount - 1) * VerticesPerSegment + 2].position;
		const Vector3 lastRight = vertices[(segmentCount - 1) * VerticesPerSegment + 16].position;
		Require(std::fabs((lastRight - lastLeft).Length() / (camera - points.back()).Length() - EndWidth) < 0.0001f, "Ribbon must end with the end width");

		// 手元では徐々に現れ、途中は指定の濃さになる。
		Require(vertices[1].color.A() == 0.0f, "Ribbon must fade in from the hand");
		Require(std::fabs(vertices[segmentCount / 2 * VerticesPerSegment + 1].color.A() - color.A()) < 0.0001f, "Ribbon body must use the opacity");

		// 着弾点が無い軌道は終端を消して、そこで止まるように見せない。
		std::vector<Vertex2D> fadedVertices;
		TrajectoryRibbonRenderer::AppendRibbonVertices(points, camera, StartWidth, EndWidth, color, true, fadedVertices);
		Require(fadedVertices[(segmentCount - 1) * VerticesPerSegment + 4].color.A() == 0.0f, "Ribbon without an impact must fade out");
		Require(vertices[(segmentCount - 1) * VerticesPerSegment + 4].color.A() > 0.0f, "Ribbon with an impact must stay visible up to the end");

		// カメラから一直線に離れる軌道ではリボンを広げる向きが定まらないが、不正な値を出さない。
		std::vector<Vertex2D> straightVertices;
		TrajectoryRibbonRenderer::AppendRibbonVertices({ Vector3(0, 0, 2), Vector3(0, 0, 50), Vector3(0, 0, 100) }, camera, StartWidth, EndWidth, color, false, straightVertices);
		for (const Vertex2D& vertex : straightVertices)
		{
			Require(std::isfinite(vertex.position.x) && std::isfinite(vertex.position.y) && std::isfinite(vertex.position.z), "Ribbon must stay finite when seen head-on");
		}

		// 着弾点の光は中心が最も明るく、外周で消える正円になる。
		const Vector3 center(3.0f, 4.0f, 50.0f);
		std::vector<Vertex2D> glowVertices;
		TrajectoryRibbonRenderer::AppendImpactGlowVertices(center, Vector3::UnitX, Vector3::UnitY, 10.0f, color, glowVertices);
		Require(!glowVertices.empty(), "Impact glow must be generated");
		float brightest = 0.0f;
		for (const Vertex2D& vertex : glowVertices)
		{
			const float radius = (vertex.position - center).Length();
			Require(radius <= 5.001f, "Impact glow must stay within its size");
			Require(std::fabs(vertex.position.z - center.z) < 0.0001f, "Impact glow must be parallel to the screen");
			Require(radius < 4.999f || vertex.color.A() == 0.0f, "Impact glow must vanish at its rim");
			brightest = (std::max)(brightest, vertex.color.A());
		}
		Require(std::fabs(brightest - color.A()) < 0.0001f, "Impact glow must be brightest at its center");
	}

	/** @brief 検証用の部屋にあるプレイヤーと敵 */
	struct RoomFixture
	{
		GameObject* player = nullptr;
		GameObject* camera = nullptr;
		GameObject* enemy = nullptr;
		EnemyAIController* enemyAI = nullptr;
		EnemyMover* enemyMover = nullptr;
		NavMeshAgent* enemyAgent = nullptr;
		EnemyHearing* enemyHearing = nullptr;
		Vector3 enemyStart;
	};

	/**
	 * @brief 音に反応する敵を開始位置へ新しく作る。AIの状態を投擲ごとに初期状態へ戻すために使う
	 * @param room 敵の参照の設定先
	 * @param scene テストシーン
	 */
	void SpawnEnemy(RoomFixture& room, Scene* scene)
	{
		room.enemyStart = Vector3(40.0f, 0.0f, -60.0f);
		room.enemy = GameObject::Instantiate("Enemy");
		room.enemy->GetTransform()->SetLocalPosition(room.enemyStart);
		room.enemyAgent = room.enemy->AddComponent<NavMeshAgent>();
		room.enemyMover = room.enemy->AddComponent<EnemyMover>();
		room.enemyHearing = room.enemy->AddComponent<EnemyHearing>();
		room.enemyAI = room.enemy->AddComponent<EnemyAIController>();
		// 検証を短くするため歩く速さだけを上げる。経路や状態遷移には影響しない。
		room.enemyMover->LoadComponent({ { "WalkSpeed", 40.0f } });
		scene->StartEditor();
		room.enemy->StartRuntime();
	}

	/**
	 * @brief 床・天井・壁・テーブルのある部屋とNavMesh、プレイヤー、音に反応する敵を作る
	 * @param scene テストシーン
	 * @return 作成した部屋の参照をまとめたフィクスチャ
	 */
	RoomFixture MakeRoom(Scene* scene)
	{
		MakeBlock("Floor", Vector3(0.0f, -1.0f, 0.0f), Vector3(200.0f, 2.0f, 200.0f));
		MakeBlock("Ceiling", Vector3(0.0f, CeilingHeight + 1.0f, 0.0f), Vector3(200.0f, 2.0f, 200.0f));
		MakeBlock("Wall", Vector3(0.0f, 20.0f, WallFaceZ + 1.0f), Vector3(200.0f, 40.0f, 2.0f));
		MakeBlock("Table", Vector3(-40.0f, TableTopHeight * 0.5f, 0.0f), Vector3(20.0f, TableTopHeight, 20.0f));

		// テーブルの上面も歩行可能な面として焼かれ、床とはつながらない孤立した領域になる。
		std::vector<float> vertices;
		std::vector<int> indices;
		AppendNavQuad(Vector2(-90.0f, -90.0f), Vector2(90.0f, 48.0f), 0.0f, vertices, indices);
		AppendNavQuad(Vector2(-50.0f, -10.0f), Vector2(-30.0f, 10.0f), TableTopHeight, vertices, indices);
		NavigationBuildSetting settings{};
		settings.cellSize = 0.5f;
		settings.cellHeight = 0.2f;
		Require(NavigationSystem::GetInstance().Build(vertices, indices, settings), "Fixture navigation must build");

		RoomFixture room;
		// 目の高さをAlphaSceneと同じにし、床から20以上離れた所で投げる状況を再現する。
		room.player = GameObject::Instantiate("Player");
		room.player->LoadGameObject({ { "Name", "Player" }, { "Tag", 1 } });
		room.player->GetTransform()->SetLocalPosition(0.0f, 12.0f, 0.0f);
		room.camera = GameObject::Instantiate("PlayerCamera");
		room.camera->AddComponent<CameraComponent>();
		room.camera->GetTransform()->SetParent(room.player->GetTransform(), false);
		room.camera->GetTransform()->SetLocalPosition(0.0f, 12.0f, 0.0f);
		SpawnEnemy(room, scene);
		return room;
	}

	/**
	 * @brief シーンの瓶と同じ設定の瓶を作り、カメラの手元に持たせる
	 * @param room 部屋の参照をまとめたフィクスチャ
	 * @param scene テストシーン
	 * @return 作成した瓶
	 */
	BottleItem* MakeHeldBottle(const RoomFixture& room, Scene* scene)
	{
		GameObject* bottleObject = GameObject::Instantiate("Bottle");
		BoxCollider* collider = bottleObject->AddComponent<BoxCollider>();
		// プレハブと同じく基点が底にあり、ワールドでの高さが8の瓶にする。
		collider->SetSize(2.2f, 8.0f, 2.2f);
		collider->SetCenter(0.0f, 4.0f, 0.0f);
		BottleItem* bottle = bottleObject->AddComponent<BottleItem>();
		bottle->LoadComponent({
			{ "ThrowForce", SceneThrowForce },
			{ "ThrowAngle", SceneThrowAngle },
			{ "Gravity", SceneGravity },
			{ "HeldPosition", { { "x", 1.15f }, { "y", -0.45f }, { "z", 2.0f } } },
			{ "HeldScale", { { "x", 0.05f }, { "y", 0.05f }, { "z", 0.05f } } } });
		scene->StartEditor();
		bottleObject->StartRuntime();
		bottle->SetInventoryState(true, room.camera->GetTransform());
		Require(bottle->IsHeld(), "Bottle must be in hand");
		bottle->SetAiming(true);
		return bottle;
	}

	/** @brief 投げ先ごとの検証条件 */
	struct ThrowCase
	{
		const char* name;
		Vector3 aimDirection;
		std::function<bool(const Vector3&)> isOnSurface;	//着弾点が狙った面の上か
		std::function<bool(const Vector3&)> isBeforeSurface;	//予測線の点が面の手前にあるか
		float enemyReach;	//敵がたどり着くべき着弾点からの水平距離
	};

	/**
	 * @brief 瓶を1回投げ、予測線と実際の飛行の一致、音の発生、敵の調査までを検証する
	 * @param room 部屋の参照をまとめたフィクスチャ
	 * @param scene テストシーン
	 * @param recorder 発生した音の記録先
	 * @param throwCase 投げ先ごとの検証条件
	 */
	void CheckThrow(RoomFixture& room, Scene* scene, SoundRecorder& recorder, const ThrowCase& throwCase)
	{
		const std::string name = throwCase.name;
		BottleItem* bottle = MakeHeldBottle(room, scene);
		Transform* cameraTransform = room.camera->GetTransform();
		const Vector3 eye = cameraTransform->GetWorldPosition();
		cameraTransform->LookAt(eye + throwCase.aimDirection);

		// 間隔以上の時間を渡し、この構えで衝突判定を行わせる。
		StepRuntime(bottle, 1.0f);
		Require(bottle->HasPredictedImpact(), name + ": prediction must find the impact");
		const std::vector<Vector3> predictedPoints = bottle->GetTrajectoryPoints();
		const Vector3 predictedBreak = bottle->GetPredictedBreakPosition();
		Require(predictedPoints.size() >= 2, name + ": prediction must have a path");
		Require((predictedPoints.front() - bottle->GetOwner()->GetTransform()->GetWorldPosition()).Length() < 0.001f, name + ": path must start at the bottle");
		Require(throwCase.isOnSurface(predictedPoints.back()), name + ": path must stop on the hit surface");
		for (const Vector3& point : predictedPoints)
		{
			Require(throwCase.isBeforeSurface(point), name + ": path must not go beyond the first contact");
		}

		// 天井のように基点から当たる面までが大きく離れていても、予測線は全体が重力どおり下向きに曲がる。
		// 上向きに曲がる区間があると予測線が裏返って見える。
		for (std::size_t index = 1; index + 1 < predictedPoints.size(); ++index)
		{
			const float bend = predictedPoints[index - 1].y - 2.0f * predictedPoints[index].y + predictedPoints[index + 1].y;
			Require(bend <= 0.0001f, name + ": path must curve downward like gravity");
		}

		// 予測線は進み具合に比例して着弾点の方へずらしてあるので、そのずれを戻すと瓶の基点の経路になる。
		// 点は飛行時間を等分した時刻で作られているため、点の番号がそのまま進み具合を表す。
		const Vector3 contactOffset = predictedPoints.back() - predictedBreak;
		std::vector<Vector3> basePath;
		for (std::size_t index = 0; index < predictedPoints.size(); ++index)
		{
			const float progress = static_cast<float>(index) / static_cast<float>(predictedPoints.size() - 1);
			basePath.push_back(predictedPoints[index] - contactOffset * progress);
		}

		// 予測に使った構えのまま、実際のUseで投げる。
		ItemUseContext context{};
		context.user = room.player;
		context.useOrigin = bottle->GetOwner()->GetTransform()->GetWorldPosition();
		context.useDirection = cameraTransform->GetForward();
		Require(bottle->Use(context) == ItemUseResult::Released, name + ": throw must start");
		Require(!bottle->IsHeld(), name + ": thrown bottle must leave the hand");
		StepRuntime(bottle, 0.0f);
		Require(bottle->GetTrajectoryPoints().empty(), name + ": prediction must disappear after the throw");

		// フレーム時間が変動しても、実際の飛行は予測線の上を通って同じ位置で割れる。
		recorder.events.clear();
		const std::array<float, 5> steps = { 1.0f / 60.0f, 1.0f / 30.0f, 1.0f / 144.0f, 1.0f / 40.0f, 1.0f / 75.0f };
		for (int frame = 0; frame < 2000 && recorder.events.empty(); ++frame)
		{
			const Vector3 position = bottle->GetOwner()->GetTransform()->GetWorldPosition();
			Require(DistanceToPolyline(basePath, position) <= 0.1f, name + ": actual flight must follow the predicted path");
			StepRuntime(bottle, steps[frame % steps.size()]);
		}
		Require(recorder.events.size() == 1, name + ": hit must emit one sound");
		const ResolvedSoundEvent crackSound = recorder.events.front();
		Require(crackSound.seLabel == SELabel::GlassCrack, name + ": hit must emit the glass sound");
		Require((crackSound.position - predictedBreak).Length() < 0.2f, name + ": bottle must break where it was predicted");

		// 音を聞いた敵は調査へ移り、経路を失わずに音源の近くまで歩いて行く。
		StepRuntime(room.enemyAI, 0.0f);
		Require(room.enemyAI->GetCurrentState() == EnemyStateType::Investigate, name + ": enemy must start investigating");
		Require(room.enemyMover->HasPath(), name + ": enemy must find a path toward the sound");

		constexpr float FrameTime = 1.0f / 30.0f;
		for (int frame = 0; frame < 600 && !room.enemyMover->HasArrived(); ++frame)
		{
			StepRuntime(room.enemyAI, FrameTime);
			Require(room.enemyAI->GetCurrentState() == EnemyStateType::Investigate, name + ": enemy must keep investigating on the way");
			StepRuntime(room.enemyMover, FrameTime);
			StepRuntime(room.enemyAgent, FrameTime);
		}
		Require(room.enemyMover->HasArrived(), name + ": enemy must arrive");
		Vector3 horizontalGap = room.enemy->GetTransform()->GetWorldPosition() - crackSound.position;
		horizontalGap.y = 0.0f;
		Require(horizontalGap.Length() <= throwCase.enemyReach, name + ": enemy must walk up to the sound, distance " + std::to_string(horizontalGap.Length())
			+ " sound x=" + std::to_string(crackSound.position.x) + " z=" + std::to_string(crackSound.position.z));

		// 次の投擲に備えて割れた瓶を片付け、敵を初期状態で作り直す。
		room.enemy->Destroy();
		scene->UpdateEditor(0.0f);
		SpawnEnemy(room, scene);
	}

	/** @brief 床・壁・天井・家具のすべてで、予測線が止まり、実際の飛行と一致し、敵が反応することを確認する */
	void TestThrowsOnEverySurface(Scene* scene)
	{
		RoomFixture room = MakeRoom(scene);
		SoundRecorder recorder;
		SoundEventSystem::GetInstance().AddObserver(&recorder);

		const Vector3 eye = room.camera->GetTransform()->GetWorldPosition();
		Require(std::fabs(eye.y - 24.0f) < 0.001f, "Fixture eye height must match AlphaScene");

		// 修正前の失敗の原因を固定する。床から離れた音源は通常の経路探索では最寄りの床を見つけられない。
		NavigationSystem& navigation = NavigationSystem::GetInstance();
		std::vector<Vector3> path;
		const Vector3 enemyStart = room.enemyStart;
		Require(!navigation.FindPath(enemyStart, Vector3(0.0f, 32.0f, 20.0f), path), "Point near the ceiling must stay out of the normal search");
		Require(navigation.FindPathToClosestReachablePoint(enemyStart, Vector3(0.0f, 32.0f, 20.0f), path) && !path.empty(), "Point near the ceiling must have a reachable point");
		Require(!navigation.FindPath(enemyStart, Vector3(-40.0f, TableTopHeight + 0.5f, 0.0f), path), "Table top must be unreachable by the normal search");
		Require(navigation.FindPathToClosestReachablePoint(enemyStart, Vector3(-40.0f, TableTopHeight + 0.5f, 0.0f), path) && !path.empty(), "Table top must have a reachable point");
		Require(std::fabs(path.back().y) < 0.5f, "Closest reachable point must be on the connected floor");

		const auto isBelowCeiling = [](const Vector3& point) { return point.y <= CeilingHeight + SurfaceTolerance; };
		const auto isAboveFloor = [](const Vector3& point) { return point.y >= -SurfaceTolerance; };

		const std::array<ThrowCase, 4> throwCases = { {
			{ "floor", Vector3(AimSkew, -1.0f, 0.4f),
				[](const Vector3& point) { return std::fabs(point.y) <= SurfaceTolerance; },
				isAboveFloor, 8.0f },
			// 水平に構えると投擲角度の分だけ少し上へ投げ出され、床へ落ちきる前に壁へ当たる。
			{ "wall", Vector3(AimSkew, 0.0f, 1.0f),
				[](const Vector3& point) { return std::fabs(point.z - WallFaceZ) <= SurfaceTolerance && point.y > 10.0f; },
				[](const Vector3& point) { return point.z <= WallFaceZ + SurfaceTolerance; }, 8.0f },
			{ "ceiling", Vector3(AimSkew, 1.0f, 1.0f),
				[](const Vector3& point) { return std::fabs(point.y - CeilingHeight) <= SurfaceTolerance; },
				isBelowCeiling, 8.0f },
			// 浅く見下ろして投げ、テーブルの手前の縁を越えてから上面へ落ちるようにする。
			{ "furniture", Vector3(-1.0f, -0.35f, AimSkew),
				[](const Vector3& point) { return std::fabs(point.y - TableTopHeight) <= SurfaceTolerance && point.x <= -29.0f && point.x >= -51.0f; },
				// テーブルの上面へは上がれないので、経路の最後のポリゴン上で音源に近い床まで進む。ポリゴンの大きさの分だけ離れてよい。
				[](const Vector3& point) { return point.x >= -30.0f || point.y >= TableTopHeight - SurfaceTolerance; }, 25.0f },
		} };

		for (const ThrowCase& throwCase : throwCases)
		{
			CheckThrow(room, scene, recorder, throwCase);
		}

		SoundEventSystem::GetInstance().RemoveObserver(&recorder);
	}

	/** @brief 敵に瓶を当てると、足元で割れた音を調べに行かず、瓶が飛んできた方向へ振り向くことを確認する */
	void TestBottleHitsEnemy(Scene* scene)
	{
		RoomFixture room = MakeRoom(scene);
		// 部屋に最初から居る敵は触覚も当たり判定も持たないので、瓶を当てる相手として作り直す。
		room.enemy->Destroy();
		scene->UpdateEditor(0.0f);

		const Vector3 enemyPosition(0.0f, 0.0f, 30.0f);
		room.enemy = GameObject::Instantiate("Enemy");
		room.enemy->GetTransform()->SetLocalPosition(enemyPosition);
		// プレイヤーへ背を向けさせ、振り向かなければ検証を通らないようにする。
		room.enemy->GetTransform()->LookAt(enemyPosition + Vector3::UnitZ);
		BoxCollider* body = room.enemy->AddComponent<BoxCollider>();
		body->SetSize(8.0f, 30.0f, 8.0f);
		body->SetCenter(0.0f, 15.0f, 0.0f);
		room.enemyAgent = room.enemy->AddComponent<NavMeshAgent>();
		room.enemyMover = room.enemy->AddComponent<EnemyMover>();
		room.enemyHearing = room.enemy->AddComponent<EnemyHearing>();
		room.enemy->AddComponent<EnemyTouch>();
		room.enemyAI = room.enemy->AddComponent<EnemyAIController>();
		scene->StartEditor();
		room.enemy->StartRuntime();
		Require(room.enemy->GetTransform()->GetForward().Dot(Vector3::UnitZ) > 0.99f, "Enemy must start with its back to the player");

		SoundRecorder recorder;
		SoundEventSystem::GetInstance().AddObserver(&recorder);

		BottleItem* bottle = MakeHeldBottle(room, scene);
		Transform* cameraTransform = room.camera->GetTransform();
		const Vector3 eye = cameraTransform->GetWorldPosition();
		cameraTransform->LookAt(eye + Vector3(AimSkew, -0.1f, 1.0f));

		ItemUseContext context{};
		context.user = room.player;
		context.useOrigin = bottle->GetOwner()->GetTransform()->GetWorldPosition();
		context.useDirection = cameraTransform->GetForward();
		Require(bottle->Use(context) == ItemUseResult::Released, "Throw at the enemy must start");

		StepRuntime(room.enemyAI, 0.0f);
		Require(room.enemyAI->GetCurrentState() != EnemyStateType::Touched, "Enemy must not react before the bottle arrives");

		// 実際の更新順と同じく、瓶を進めてから敵のAIを更新する。割れる音は当たった次の更新で鳴る。
		constexpr float FlightFrameTime = 1.0f / 60.0f;
		for (int frame = 0; frame < 2000 && recorder.events.empty(); ++frame)
		{
			StepRuntime(bottle, FlightFrameTime);
			StepRuntime(room.enemyAI, FlightFrameTime);
		}
		Require(recorder.events.size() == 1 && recorder.events.front().seLabel == SELabel::GlassCrack, "Bottle must break once");
		Vector3 breakGap = recorder.events.front().position - enemyPosition;
		breakGap.y = 0.0f;
		Require(breakGap.Length() < 12.0f, "Bottle must break on the enemy, distance " + std::to_string(breakGap.Length()));

		// 割れた音は敵の足元で鳴るが、調査へは移らずに立ち止まって振り向く。
		Require(room.enemyAI->GetCurrentState() == EnemyStateType::Touched, "Hit enemy must turn instead of investigating the crack at its feet");
		Require(!room.enemyMover->HasPath(), "Hit enemy must stop walking");

		Vector3 toThrower = eye - enemyPosition;
		toThrower.y = 0.0f;
		toThrower.Normalize();

		constexpr float FrameTime = 1.0f / 30.0f;
		for (int frame = 0; frame < 120 && room.enemyMover->IsTurning(); ++frame)
		{
			StepRuntime(room.enemyAI, FrameTime);
			StepRuntime(room.enemyMover, FrameTime);
			StepRuntime(room.enemyAgent, FrameTime);
		}
		Require(!room.enemyMover->IsTurning(), "Hit enemy must finish turning");
		Require(room.enemyAI->GetCurrentState() == EnemyStateType::Touched, "Enemy must keep looking after it finished turning");
		const float facing = room.enemy->GetTransform()->GetForward().Dot(toThrower);
		Require(facing > 0.99f, "Hit enemy must face where the bottle came from, dot " + std::to_string(facing));

		// しばらく見ても誰も見えなければ、足元の音を調べ直すことなく巡回へ戻る。
		for (int frame = 0; frame < 300 && room.enemyAI->GetCurrentState() == EnemyStateType::Touched; ++frame)
		{
			StepRuntime(room.enemyAI, FrameTime);
		}
		const EnemyStateType finalState = room.enemyAI->GetCurrentState();
		// 巡回地点を決められなかった場合は、巡回の開始時に待機へ移る。
		Require(finalState == EnemyStateType::Patrol || finalState == EnemyStateType::Idle, "Enemy must go back to patrolling after looking around");

		SoundEventSystem::GetInstance().RemoveObserver(&recorder);
	}

	/** @brief プレイヤーが敵の体へ歩いて触れると、敵がプレイヤーのいる方向へ振り向くことを確認する */
	void TestPlayerBumpsEnemy(Scene* scene)
	{
		RoomFixture room = MakeRoom(scene);
		// 部屋に最初から居る敵は触覚も当たり判定も持たないので、触れる相手として作り直す。
		room.enemy->Destroy();
		scene->UpdateEditor(0.0f);

		const Vector3 enemyPosition(0.0f, 0.0f, 30.0f);
		room.enemy = GameObject::Instantiate("Enemy");
		room.enemy->GetTransform()->SetLocalPosition(enemyPosition);
		// プレイヤーへ背を向けさせ、振り向かなければ検証を通らないようにする。
		room.enemy->GetTransform()->LookAt(enemyPosition + Vector3::UnitZ);
		BoxCollider* body = room.enemy->AddComponent<BoxCollider>();
		body->SetSize(8.0f, 30.0f, 8.0f);
		body->SetCenter(0.0f, 15.0f, 0.0f);
		room.enemyAgent = room.enemy->AddComponent<NavMeshAgent>();
		room.enemyMover = room.enemy->AddComponent<EnemyMover>();
		room.enemy->AddComponent<EnemyTouch>();
		room.enemyAI = room.enemy->AddComponent<EnemyAIController>();

		// 床に触れない高さのカプセルにし、敵の体だけが移動を止める相手になるようにする。
		CapsuleCollider* playerCapsule = room.player->AddComponent<CapsuleCollider>();
		playerCapsule->SetRadius(3.0f);
		playerCapsule->SetHeight(12.0f);
		PlayerMover* playerMover = room.player->AddComponent<PlayerMover>();
		scene->StartEditor();
		room.enemy->StartRuntime();
		// カメラの参照は設定していないので警告が出るが、衝突解決に使うカプセルは取得される。
		playerMover->StartRuntime();

		StepRuntime(room.enemyAI, 0.0f);
		Require(room.enemyAI->GetCurrentState() != EnemyStateType::Touched, "Enemy must not react before the player touches it");

		// 敵の斜め後ろから、敵の体を突き抜ける距離だけ進もうとする。
		const Vector3 playerStart(6.0f, 12.0f, 10.0f);
		room.player->GetTransform()->SetWorldPosition(playerStart);
		const Vector3 stoppedPosition = playerMover->ResolveCollision(playerStart, Vector3(-6.0f, 0.0f, 40.0f));
		Require(stoppedPosition.z < enemyPosition.z, "Player must be stopped by the enemy's body, z " + std::to_string(stoppedPosition.z));
		room.player->GetTransform()->SetWorldPosition(stoppedPosition);

		StepRuntime(room.enemyAI, 0.0f);
		Require(room.enemyAI->GetCurrentState() == EnemyStateType::Touched, "Touched enemy must turn toward the player");

		Vector3 toPlayer = stoppedPosition - enemyPosition;
		toPlayer.y = 0.0f;
		toPlayer.Normalize();

		constexpr float FrameTime = 1.0f / 30.0f;
		for (int frame = 0; frame < 120 && room.enemyMover->IsTurning(); ++frame)
		{
			StepRuntime(room.enemyAI, FrameTime);
			StepRuntime(room.enemyMover, FrameTime);
			StepRuntime(room.enemyAgent, FrameTime);
		}
		Require(!room.enemyMover->IsTurning(), "Touched enemy must finish turning");
		const float facing = room.enemy->GetTransform()->GetForward().Dot(toPlayer);
		Require(facing > 0.99f, "Touched enemy must face the player, dot " + std::to_string(facing));

		// 壁のように受け取り手の居ない物へ当たっても、敵は反応しない。
		for (int frame = 0; frame < 300 && room.enemyAI->GetCurrentState() == EnemyStateType::Touched; ++frame)
		{
			StepRuntime(room.enemyAI, FrameTime);
		}
		const Vector3 nearWall(60.0f, 12.0f, 40.0f);
		const Vector3 wallStop = playerMover->ResolveCollision(nearWall, Vector3(0.0f, 0.0f, 30.0f));
		Require(wallStop.z < WallFaceZ, "Player must be stopped by the wall");
		StepRuntime(room.enemyAI, 0.0f);
		Require(room.enemyAI->GetCurrentState() != EnemyStateType::Touched, "Enemy must not react when the player touches a wall");
	}

	/** @brief 予測線が構えている間だけ出ること、衝突判定の間隔に関係なく視点へ追従することを確認する */
	void TestHeldVisibilityAndFollow(Scene* scene)
	{
		RoomFixture room = MakeRoom(scene);
		BottleItem* bottle = MakeHeldBottle(room, scene);
		Transform* cameraTransform = room.camera->GetTransform();
		const Vector3 eye = cameraTransform->GetWorldPosition();

		cameraTransform->LookAt(eye + Vector3(AimSkew, -1.0f, 0.4f));
		StepRuntime(bottle, 1.0f);
		Require(!bottle->GetTrajectoryPoints().empty() && bottle->HasPredictedImpact(), "Held bottle must show the prediction");

		// 構えを変えた直後は衝突判定の間隔内でも、予測線の向きは同じフレームで新しい視点へ追従する。
		cameraTransform->LookAt(eye + Vector3(1.0f, -1.0f, AimSkew));
		StepRuntime(bottle, 0.0f);
		const std::vector<Vector3>& followed = bottle->GetTrajectoryPoints();
		Require(followed.size() >= 2, "Prediction must stay visible while turning");
		Vector3 startDirection = followed[1] - followed[0];
		startDirection.y = 0.0f;
		startDirection.Normalize();
		Require(startDirection.Dot(Vector3::UnitX) > 0.99f, "Prediction must follow the view without waiting for the next physics update");
		Require((followed.front() - bottle->GetOwner()->GetTransform()->GetWorldPosition()).Length() < 0.001f, "Prediction must start at the moved bottle");

		// 別のアイテムへ持ち替えて手元から外すと消える。
		bottle->SetInventoryState(false, cameraTransform);
		StepRuntime(bottle, 1.0f);
		Require(bottle->GetTrajectoryPoints().empty() && !bottle->HasPredictedImpact(), "Stowed bottle must hide the prediction");

		// 持ち直すと、すぐに新しい構えの予測線が出る。
		bottle->SetInventoryState(true, cameraTransform);
		StepRuntime(bottle, 0.0f);
		Require(!bottle->GetTrajectoryPoints().empty() && bottle->HasPredictedImpact(), "Prediction must return immediately when the bottle is held again");

		// 表示設定を切ると計算もしない。
		bottle->LoadComponent({ { "DrawTrajectory", false } });
		StepRuntime(bottle, 1.0f);
		Require(bottle->GetTrajectoryPoints().empty(), "DrawTrajectory false must hide the prediction");
		bottle->LoadComponent({ { "DrawTrajectory", true } });

		// 壁の目の前で水平に構えても、着弾点が瓶の中心の高さへずれて画面の上へ外れず、照準の近くの壁に出ることを確認する。
		const float halfFieldOfView = DirectX::XMConvertToRadians(CameraComponent::FieldOfViewDegrees * 0.5f);
		for (float wallDistance : { 10.0f, 6.0f, 4.0f })
		{
			room.player->GetTransform()->SetLocalPosition(0.0f, 12.0f, WallFaceZ - wallDistance);
			const Vector3 nearEye = cameraTransform->GetWorldPosition();
			cameraTransform->LookAt(nearEye + Vector3(AimSkew, 0.0f, 1.0f));
			StepRuntime(bottle, 1.0f);
			Require(bottle->HasPredictedImpact(), "Throw at a close wall must hit it");
			const Vector3 impact = bottle->GetTrajectoryPoints().back();
			Require(std::fabs(impact.z - WallFaceZ) <= SurfaceTolerance, "Throw at a close wall must stop on the wall");
			const float elevation = std::atan2(impact.y - nearEye.y, impact.z - nearEye.z);
			Require(std::fabs(elevation) < halfFieldOfView, "Impact on a close wall must stay on screen, distance " + std::to_string(wallDistance));
		}
		room.player->GetTransform()->SetLocalPosition(0.0f, 12.0f, 0.0f);

		// 衝突しない軌道は予測時間で打ち切り、そこを着弾点として示さない。
		room.camera->GetTransform()->LookAt(eye + Vector3(AimSkew, 0.0f, -1.0f));
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (object->GetName() == "Floor" || object->GetName() == "Ceiling")
			{
				object->SetActive(false);
			}
		}
		StepRuntime(bottle, 1.0f);
		Require(!bottle->GetTrajectoryPoints().empty() && !bottle->HasPredictedImpact(), "Path in open space must have no impact point");
		bottle->GetOwner()->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief 本番のAlphaSceneで、天井へ当たること、各面の音へ敵が向かえること、暗い場面で予測線が見えることを確認する
	 * @param outputDir 確認用の画像の保存先
	 * @details
	 * - 屋内の投擲地点で床と天井の位置を調べ、周辺から各面に投げた場合の経路を検証する
	 * - 天井に瓶を投げ、敵が割れた音を調べに向かうことを確認する
	 * - 2本目の瓶を構えて予測線と着弾位置を確認する
	 */
	void TestAlphaScene(const std::filesystem::path& outputDir)
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		// 起床演出中はインベントリの操作が止まるため、投擲の検証では演出を再生しない。
		scene->FindGameObject("WakeUpCutscene")->SetActive(false);
		// 巡回中に瓶の音を聞いた場合を確かめる。調理中の反応はEnemyCookingTestsで検証する。
		GameObject* sceneEnemy = scene->FindGameObject("Enemy");
		Require(sceneEnemy && sceneEnemy->GetComponent<EnemyAIController>(), "AlphaScene must contain the enemy");
		sceneEnemy->GetComponent<EnemyAIController>()->LoadComponent({ { "StartCooking", false } });
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		// 屋根はPlay開始時に有効になり、次の開始処理でColliderが構築される。
		StepRuntime(scene, 0.0f);
		StepRuntime(scene, 0.0f);

		NavigationSystem& navigation = NavigationSystem::GetInstance();
		Require(navigation.IsReady(), "AlphaScene navigation must load");
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		GameObject* enemy = scene->FindGameObject("Enemy");
		GameObject* roof = scene->FindGameObject("HouseRoof");
		GameObject* camera = scene->FindGameObject("Camera0");
		Require(player && enemy && roof && camera, "AlphaScene must contain the player, enemy, roof and camera");
		EnemyMover* enemyMover = enemy->GetComponent<EnemyMover>();
		EnemyAIController* enemyAI = enemy->GetComponent<EnemyAIController>();
		NavMeshAgent* enemyAgent = enemy->GetComponent<NavMeshAgent>();
		Require(enemyMover && enemyAI && enemyAgent, "Enemy must be able to investigate sounds");
		Require(roof->IsActive() && roof->GetComponent<MeshCollider>(), "Ceiling must block thrown bottles during play");

		// 開始演出の場所に左右されず屋根への投擲を調べるため、NPCTestSceneと同じ屋内の位置から構える。
		const Vector3 playerStart(42.518f, 1.65f, 146.178f);
		player->GetTransform()->SetWorldPosition(playerStart);
		Transform* cameraTransform = camera->GetTransform();
		cameraTransform->SetLocalPosition(0.0f, 12.0f, 0.0f);
		const Physics::RaycastHit floorHit = Physics::Raycast({ playerStart, Vector3::Down, 100.0f }, player);
		const Physics::RaycastHit ceilingHit = Physics::Raycast({ playerStart, Vector3::Up, 100.0f }, player);
		Require(floorHit.isHit && ceilingHit.isHit && ceilingHit.hitObject == roof, "Throw location must have a floor and a ceiling");
		const float floorY = playerStart.y - floorHit.distance;
		const float ceilingY = playerStart.y + ceilingHit.distance;
		const float playerHeightAboveFloor = floorHit.distance;

		std::vector<BottleItem*> bottles;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (BottleItem* bottle = object->GetComponent<BottleItem>())
			{
				bottles.push_back(bottle);
			}
		}
		Require(bottles.size() >= 2, "AlphaScene must contain the bottles");
		BottleItem* bottle = bottles[0];
		bottle->OnInteracted(player);
		Require(bottle->IsHeld(), "Scene bottle must be in hand");
		player->GetComponent<PlayerInventory>()->UpdateUnscaled();

		// 通常の経路探索を実データで確かめ、この検証が修正前の失敗を確実に捉えることを保証する。
		std::vector<Vector3> path;
		int checkedThrows = 0;
		int ceilingImpacts = 0;
		int wallImpacts = 0;
		int floorImpacts = 0;
		int failuresWithoutFix = 0;
		srand(20261105);
		for (int positionIndex = 0; positionIndex < 6; ++positionIndex)
		{
			Vector3 feet = playerStart;
			feet.y = floorY;
			if (positionIndex > 0)
			{
				Require(navigation.FindRandomPointAround(playerStart, 200.0f, feet), "Sample position must be on the navigation mesh");
			}
			player->GetTransform()->SetWorldPosition(feet + Vector3(0.0f, playerHeightAboveFloor, 0.0f));
			for (int yawIndex = 0; yawIndex < 8; ++yawIndex)
			{
				// 投擲角度の上乗せは小さいので、天井へ届く投擲も含まれるよう大きく見上げた構えまで試す。
				for (float pitch : { -60.0f, -25.0f, 0.0f, 30.0f, 60.0f })
				{
					const float yaw = yawIndex * DirectX::XM_2PI / 8.0f;
					const float pitchRadians = DirectX::XMConvertToRadians(pitch);
					const Vector3 aim(std::sin(yaw) * std::cos(pitchRadians), std::sin(pitchRadians), std::cos(yaw) * std::cos(pitchRadians));
					cameraTransform->LookAt(cameraTransform->GetWorldPosition() + aim);
					StepRuntime(bottle, 1.0f);
					if (!bottle->HasPredictedImpact())
					{
						continue;
					}

					const Vector3 soundPosition = bottle->GetPredictedBreakPosition();
					const float impactHeight = bottle->GetTrajectoryPoints().back().y;
					++checkedThrows;
					if (impactHeight > ceilingY - 1.0f)
					{
						++ceilingImpacts;
					}
					else if (impactHeight > floorY + 1.0f)
					{
						++wallImpacts;
					}
					else
					{
						++floorImpacts;
					}

					failuresWithoutFix += navigation.FindPath(enemy->GetTransform()->GetWorldPosition(), soundPosition, path) ? 0 : 1;
					Require(enemyMover->SetDestinationNear(soundPosition) && enemyMover->HasPath(),
						"Enemy must find a path to every impact point at height " + std::to_string(impactHeight - floorY));
				}
			}
		}
		std::cout << "AlphaScene throws: " << checkedThrows << " (ceiling " << ceilingImpacts << ", wall/furniture " << wallImpacts
			<< ", floor " << floorImpacts << "), normal path search would fail " << failuresWithoutFix << "\n";
		Require(ceilingImpacts > 0 && wallImpacts > 0 && floorImpacts > 0, "AlphaScene throws must include ceiling, wall and floor impacts");
		Require(failuresWithoutFix > 0, "AlphaScene must keep impacts the normal path search cannot reach");
		enemyMover->Stop();

		// 本番の処理で天井へ投げ、実際のシーンのデータベース設定で敵が音を聞いて向かうことを確認する。
		player->GetTransform()->SetWorldPosition(playerStart);
		cameraTransform->LookAt(cameraTransform->GetWorldPosition() + Vector3(0.0f, 1.0f, 1.0f));
		StepRuntime(bottle, 1.0f);
		Require(bottle->HasPredictedImpact() && bottle->GetTrajectoryPoints().back().y > ceilingY - 1.0f, "Throw at the ceiling must be predicted to hit it");

		// ゲーム中と同じくインベントリの使用操作から投げる。
		SoundRecorder recorder;
		SoundEventSystem::GetInstance().AddObserver(&recorder);
		Require(player->GetComponent<PlayerInventory>()->UseSelectedItem(), "Scene bottle throw must start");
		Require(bottle->IsHeld(), "Using the bottle must begin the wind-up");
		for (int frame = 0; frame < 120 && bottle->IsHeld(); ++frame)
		{
			Time::BeginFrame(1.0f / 60.0f);
			player->GetComponent<PlayerInventory>()->UpdateRuntime();
			player->GetComponent<Animator>()->LateUpdateRuntime(1.0f / 60.0f);
			player->GetComponent<PlayerInventory>()->LateUpdateRuntime(1.0f / 60.0f);
		}
		Require(!bottle->IsHeld(), "Thrown scene bottle must leave the hand at useTime");
		for (int frame = 0; frame < 600 && recorder.events.empty(); ++frame)
		{
			StepRuntime(bottle, 1.0f / 60.0f);
		}
		Require(!recorder.events.empty() && recorder.events.front().seLabel == SELabel::GlassCrack, "Scene bottle must break on the ceiling");
		SoundEventSystem::GetInstance().RemoveObserver(&recorder);

		StepRuntime(enemyAI, 0.0f);
		Require(enemyAI->GetCurrentState() == EnemyStateType::Investigate, "Enemy must investigate the ceiling hit");
		for (int frame = 0; frame < 30; ++frame)
		{
			StepRuntime(enemyMover, 1.0f / 30.0f);
			StepRuntime(enemyAgent, 1.0f / 30.0f);
			StepRuntime(enemyAI, 1.0f / 30.0f);
			Require(enemyAI->GetCurrentState() == EnemyStateType::Investigate, "Enemy must keep walking toward the ceiling hit");
		}
		Require(enemyMover->HasPath() || enemyMover->HasArrived(), "Enemy must keep its path toward the ceiling hit");
		enemyMover->Stop();

		// 2本目を構え、本番のパス順で暗い場面の見え方を確認する。
		BottleItem* heldBottle = bottles[1];
		heldBottle->OnInteracted(player);
		Require(heldBottle->IsHeld(), "Second scene bottle must be in hand");
		player->GetComponent<PlayerInventory>()->UpdateUnscaled();

		constexpr UINT Width = 1280;
		constexpr UINT Height = 720;
		HWND window = CreateWindowExW(0, L"STATIC", L"Bottle throw test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		const auto readPixels = [&](ID3D11Texture2D* target)
		{
			std::vector<float> luminance(static_cast<std::size_t>(Width) * Height);
			ForEachReadbackRow(target, [&](UINT y, const std::uint8_t* row)
			{
				for (UINT x = 0; x < Width; ++x)
				{
					luminance[static_cast<std::size_t>(y) * Width + x] = (row[x * 4] + row[x * 4 + 1] + row[x * 4 + 2]) / (3.0f * 255.0f);
				}
			});
			return luminance;
		};

		/** @brief 本番のパス順で1フレーム描いて保存し、明るさを返す。clearToBlackでは画面を黒くしてから予測線を重ねる */
		const auto capture = [&](const std::wstring& fileName, Matrix& view, Matrix& projection, bool clearToBlack)
		{
			// シーン全体を更新するとFPSカメラや起床演出が視点を動かすので、瓶の予測だけを更新する。
			StepRuntime(heldBottle, 1.0f);
			RenderScenePasses(renderer, scene, view, projection);
			renderer.ApplyPostProcess(true);
			renderer.BeginWorldUIPass();
			if (clearToBlack)
			{
				ComPtr<ID3D11RenderTargetView> targetView;
				Renderer::GetDeviceContext()->OMGetRenderTargets(1, targetView.GetAddressOf(), nullptr);
				const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
				Renderer::GetDeviceContext()->ClearRenderTargetView(targetView.Get(), black);
			}
			scene->DrawWorldUI(&renderer);
			renderer.EndWorldUIPass();
			const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
				GUID_ContainerFormatPng, (outputDir / fileName).c_str())), "Save image");
			return readPixels(target.Get());
		};

		// 起床演出の暗転はUI Passなので描かれない。視点は床の見える斜め下へ向け、投げた先が画面内に入るようにする。
		player->GetTransform()->SetWorldPosition(playerStart);
		cameraTransform->SetLocalPosition(0.0f, 12.0f, 0.0f);
		cameraTransform->LookAt(cameraTransform->GetWorldPosition() + Vector3(0.0f, -0.6f, 1.0f));
		StepRuntime(heldBottle, 1.0f);
		const Vector3 eye = cameraTransform->GetWorldPosition();
		Matrix view = DirectX::XMMatrixLookAtLH(eye, eye + cameraTransform->GetForward(), Vector3::UnitY);
		// 予測線が画面に収まるかはカメラの視野角で変わるため、ゲームのカメラと同じ視野角で描く。
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(CameraComponent::FieldOfViewDegrees), static_cast<float>(Width) / Height, 0.1f, 1000.0f);

		heldBottle->LoadComponent({ { "DrawTrajectory", false } });
		const std::vector<float> withoutRibbon = capture(L"bottle_trajectory_off.png", view, projection, false);
		heldBottle->LoadComponent({ { "DrawTrajectory", true } });
		const std::vector<float> withRibbon = capture(L"bottle_trajectory_on.png", view, projection, false);
		Require(heldBottle->HasPredictedImpact(), "Rendered throw must have an impact point");

		// ポストプロセス後に重ねるので、シーンの明るさに関係なく見える。実際のシーンの上で背景より明るいことを確認する。
		int brightened = 0;
		for (std::size_t index = 0; index < withRibbon.size(); ++index)
		{
			brightened += withRibbon[index] - withoutRibbon[index] > 0.25f ? 1 : 0;
		}
		std::cout << "Ribbon brightened pixels: " << brightened << "\n";
		Require(brightened > 300, "Ribbon and impact glow must stand out from the scene");

		// 真っ暗な画面でもリボンと光の明るさが保たれ、光源が無くても視認できることを確認する。
		const std::vector<float> inDarkness = capture(L"bottle_trajectory_dark.png", view, projection, true);
		int visibleInDarkness = 0;
		for (const float luminance : inDarkness)
		{
			visibleInDarkness += luminance > 0.25f ? 1 : 0;
		}
		std::cout << "Ribbon pixels visible in darkness: " << visibleInDarkness << "\n";
		Require(visibleInDarkness > 300, "Ribbon and impact glow must be clearly visible in the dark");

		// 着弾点の光の中心を画面へ投影し、周囲より明るいことを確認する。
		const Vector3 impactPoint = heldBottle->GetTrajectoryPoints().back();
		const Vector3 projected = Vector3::Transform(Vector3::Transform(impactPoint, view), projection);
		const int impactX = static_cast<int>((projected.x * 0.5f + 0.5f) * Width);
		const int impactY = static_cast<int>((0.5f - projected.y * 0.5f) * Height);
		Require(impactX >= 0 && impactX < static_cast<int>(Width) && impactY >= 0 && impactY < static_cast<int>(Height), "Impact point must be on screen for this view");
		const std::size_t impactIndex = static_cast<std::size_t>(impactY) * Width + impactX;
		Require(withRibbon[impactIndex] - withoutRibbon[impactIndex] > 0.4f, "Impact point must glow");
		Require(withRibbon[impactIndex] > 0.5f, "Impact glow must stay bright after post processing");
		Require(inDarkness[impactIndex] > 0.5f, "Impact glow must stay bright in the dark");

		// 廊下を水平に見て構えても、投げた先が天井や画面外へ逃げず、着弾点が画面内に見えることを確認する。
		cameraTransform->LookAt(cameraTransform->GetWorldPosition() + Vector3(0.0f, 0.0f, 1.0f));
		StepRuntime(heldBottle, 1.0f);
		const Vector3 levelEye = cameraTransform->GetWorldPosition();
		Matrix levelView = DirectX::XMMatrixLookAtLH(levelEye, levelEye + cameraTransform->GetForward(), Vector3::UnitY);
		capture(L"bottle_trajectory_level.png", levelView, projection, false);
		Require(heldBottle->HasPredictedImpact(), "Level throw must have an impact point");
		const Vector3 levelImpact = heldBottle->GetTrajectoryPoints().back();
		Require(levelImpact.y < ceilingY - 1.0f, "Level throw must not hit the ceiling");
		const Vector3 levelProjected = Vector3::Transform(Vector3::Transform(levelImpact, levelView), projection);
		Require(std::fabs(levelProjected.x) <= 1.0f && std::fabs(levelProjected.y) <= 1.0f, "Level throw must land on screen");

		// 見上げて天井へ投げると、瓶の高さの分だけ基点が天井から離れる。それでも予測線が裏返らず、重力どおりに曲がることを画像と形で確かめる。
		cameraTransform->LookAt(cameraTransform->GetWorldPosition() + Vector3(0.0f, 1.2f, 1.0f));
		StepRuntime(heldBottle, 1.0f);
		const Vector3 upEye = cameraTransform->GetWorldPosition();
		Matrix upView = DirectX::XMMatrixLookAtLH(upEye, upEye + cameraTransform->GetForward(), Vector3::UnitY);
		capture(L"bottle_trajectory_ceiling.png", upView, projection, false);
		const std::vector<Vector3>& upPoints = heldBottle->GetTrajectoryPoints();
		Require(heldBottle->HasPredictedImpact() && upPoints.back().y > ceilingY - 1.0f, "Upward throw must be predicted to hit the ceiling");
		for (std::size_t index = 1; index + 1 < upPoints.size(); ++index)
		{
			Require(upPoints[index - 1].y - 2.0f * upPoints[index].y + upPoints[index + 1].y <= 0.0001f, "Upward throw path must curve downward like gravity");
		}

		// 比較用の画像は、予測の構えと描画の視点がずれないよう最初と同じ見下ろした向きへ戻して描く。
		cameraTransform->LookAt(cameraTransform->GetWorldPosition() + Vector3(0.0f, -0.6f, 1.0f));

		// 放物線の見え方の比較用に、シーンとは別の重力と投擲角度にした場合の画像も残す。
		heldBottle->LoadComponent({ { "Gravity", 100.0f }, { "ThrowAngle", 20.0f } });
		capture(L"bottle_trajectory_arc_sample.png", view, projection, false);
		capture(L"bottle_trajectory_arc_sample_dark.png", view, projection, true);

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}
}

/** @brief 瓶の飛行計算、予測線の形と表示条件、各面での投擲とNPCの反応、本番シーンでの動作と描画を検証する */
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

		TestFlightStepIndependence();
		TestRibbonGeometry();

		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/BottleThrowTests";
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestThrowsOnEverySurface(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestHeldVisibilityAndFollow(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestBottleHitsEnemy(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestPlayerBumpsEnemy(scene);

		TestAlphaScene(outputDir);

		manager.Uninit();
		std::cout << "PASS: flight step independence, ribbon geometry, floor/wall/ceiling/furniture throws with enemy reaction, enemy turning toward a bottle that hit it and toward a player who bumped into it, "
			"held visibility and view follow, AlphaScene ceiling collision, path reachability and dark scene rendering\n";
		return 0;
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
