#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/EnemyAnimator.h"
#include "WeaponHitboxFixture.h"
#include "Enemy/EnemyMover.h"
#include "EngineTestSupport.h"
#include "Environment/BreakableTableBehaviour.h"
#include "IAnimationEventReceiver.h"
#include "System/Animation/TimeCurve.h"
#include "NavMeshAgent.h"
#include "Player/PlayerHealth.h"
#include "Prefab/PrefabUtility.h"
#include "Physics/Physics.h"
#include "Renderer.h"
#include "RuntimeTestSupport.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Animation/AnimationEventSound.h"
#include "Animation/LookAtIK.h"
#include "Animation/LimbIK.h"
#include "System/Animation/HumanoidRig.h"
#include "GameObjectReference.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

using namespace DirectX::SimpleMath;

namespace
{
	using Json = nlohmann::json;
	const std::filesystem::path Output = "../x64/AnimationBaselineTests/actual";

	/** @brief 本番の通知先で受け取った順序をフレームごとに保持する */
	class EventLog : public Component, public IAnimationEventReceiver
	{
		DECLARE_COMPONENT(EventLog)
	public:
		using Component::Component;
		Json mEvents = Json::array();

		void OnAnimationEvent(const AnimationEventInfo& info) override
		{
			const AnimationEvent& event = info.animationEvent;
			mEvents.push_back({event.name, event.time, event.stringParameter, info.weight});
		}
	};

	/** @brief カーブだけの保存・再読込と、停止区間・シーク・ループを通るイベントを確認する */
	void TestCurvedPlayback()
	{
		const std::filesystem::path path = Output.parent_path() / "curve.events.json";
		std::ofstream(path) << R"({"TimeCurve":{"Keys":[{"Input":0,"Output":0},{"Input":0.25,"Output":0.5},{"Input":0.75,"Output":0.5},{"Input":1,"Output":1}]}})";
		auto clip = std::make_shared<AnimationClip>();
		clip->durationTicks = clip->ticksPerSecond;
		clip->events = std::make_shared<AnimationEventTable>(path.string(), 1.0f);
		AnimationEventTable& table = *clip->events;
		Require(table.Load() && table.GetTimeCurve() && table.GetEvents().empty(), "Curve-only sidecar");
		for (const float point : {0.0f, 0.5f, 0.5f, 1.0f})
		{
			AnimationEvent event;
			event.time = point;
			table.GetEvents().push_back(event);
		}
		table.MarkDirty();
		Require(table.Save() && table.Load() && table.GetTimeCurve(), "Editing events preserves curve");
		AnimationBlender player;
		player.Play(clip);
		player.Update(0.25f, 1, true, false);
		Require(player.GetTime() == 0.5f && player.GetFiredEvents().size() == 3, "Warped time and simultaneous markers");
		player.SetNormalizedTime(0.5f);
		player.Update(0.5f, 1, true, false);
		Require(player.GetTime() == 0.5f && player.GetPlaybackTime() == 0.75f && player.GetFiredEvents().empty(), "Plateau after seek");
		player.Update(0.25f, 1, true, false);
		Require(player.HasTrackReachedEnd(0) && player.GetFiredEvents().size() == 1, "Natural end and terminal event");
		player.Play(clip);
		player.SetNormalizedTime(0.75f);
		player.Update(0.25f, 1, true, true);
		Require(player.GetFiredEvents().size() == 2 && player.GetFiredEvents()[0].animationEvent.time == 1 &&
			player.GetFiredEvents()[1].animationEvent.time == 0, "Loop seam event order");
		player.Update(2.5f, 1, true, true);
		Require(player.GetFiredEvents().size() == 4, "At most one loop of events");
		// 逆補間をfloatで往復すると1段階だけ手前に丸まる位置でも、シーク先の点を再通知しない。
		AnimationEvent marker;
		marker.time = 0.54f;
		table.GetEvents().push_back(marker);
		table.MarkDirty();
		player.SetNormalizedTime(marker.time);
		Require(player.GetTime() == marker.time, "Seek keeps the exact requested marker");
		player.Update(0.01f, 1, true, false);
		Require(player.GetFiredEvents().empty(), "Resuming from a marker does not repeat it");
		std::ofstream(path) << R"({"TimeCurve":{"Keys":[{"Input":"bad","Output":0}]},"Events":[{"Name":"Keep","Time":0.1}]})";
		Require(table.Load() && !table.GetTimeCurve() && table.GetEvents().size() == 1, "Invalid curve preserves valid events");
		std::ofstream(path) << R"({"TimeCurve":{"Keys":[]},"Events":[]})";
		Require(table.Load(), "Empty keys");
		player.Play(clip);
		player.Update(0.125f, 1, true, false);
		Require(player.GetTime() == 0.125f, "Empty keys preserve unwarped playback");
	}

	/**
	 * @brief 入力で配置を固定した敵に、本番と同じ個別倍率で状態機械を進めさせる
	 */
	class AttackDriver : public Component
	{
		DECLARE_COMPONENT(AttackDriver)
	public:
		using Component::Component;
		EnemyStateMachine mMachine;
		void UpdateRuntime() override { mMachine.Update(Time::GetDeltaTime()); }
	};

	/**
	 * @brief 追跡の向きと別方向にいる相手へ、振りの開始時だけ向き直ることを確かめる
	 * @details
	 * - 追跡状態から横のプレイヤーへ攻撃し、水平に向き直った直後のポーズを読む
	 * - 相手が離れた後は向きを保ち、空振りで追跡へ戻った次の振りで別の方向を向く
	 */
	void TestAttackFacing(Renderer& renderer)
	{
		GameObject enemy, player;
		const Vector3 origin(0, 0, 5000);
		enemy.GetTransform()->SetWorldPosition(origin);
		enemy.AddComponent<NavMeshAgent>()->SetEnabled(false);
		EnemyMover* mover = enemy.AddComponent<EnemyMover>();
		EnemyAttack* attack = enemy.AddComponent<EnemyAttack>();
		PlayerHealth* health = player.AddComponent<PlayerHealth>();
		Animator* playback = enemy.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = enemy.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		EnemyAnimator* animator = enemy.AddComponent<EnemyAnimator>();
		enemy.StartRuntime();
		EnemyAIContext context;
		EnemyAIBlackBoard board;
		EnemyStateMachine machine;
		context.enemyAttack = attack;
		context.enemyAnimator = animator;
		context.enemyMover = mover;
		context.enemyAIBlackBoard = &board;
		context.stateMachine = &machine;
		board.mPlayer = &player;
		board.mCanSeePlayer = true;
		board.mLastKnownPlayerPosition = origin + Vector3::UnitZ * 2.0f;
		player.GetTransform()->SetWorldPosition(origin + Vector3(2, 1, 0));
		machine.Init(&context, EnemyStateType::Chase);
		// 古い経路は正面、プレイヤーは段差の上の右側。振り始めの1回で右を向く必要がある。
		animator->LoadComponent({{"AttackAnimationSpeed", 0.0f}});
		machine.Update(0.01f);
		Require(machine.GetCurrentState() == EnemyStateType::Chase, "Zero speed must keep chasing");
		animator->LoadComponent({{"AttackAnimationSpeed", 2.0f}});
		mover->LookAtDirection(Vector3::UnitZ);
		machine.Update(0.01f);
		constexpr float DirectionTolerance = 0.0001f;	// 向き直りの行列から取り出した単位ベクトルの丸めだけを許す
		Require(machine.GetCurrentState() == EnemyStateType::Attack &&
			(enemy.GetTransform()->GetForward() - Vector3::UnitX).Length() < DirectionTolerance, "Face player horizontally on attack entry");
		const int before = health->GetCurrentHealth();
		player.GetTransform()->SetWorldPosition(origin - Vector3::UnitZ * 60.0f);
		machine.Update(0.1f);
		StepRuntime(mover, 0.1f);
		Require((enemy.GetTransform()->GetForward() - Vector3::UnitX).Length() < DirectionTolerance, "Retain direction while swinging");
		StepRuntime(playback, 1.0f);
		skin->GetOwner()->LateUpdateRuntime();
		skin->Draw(&renderer);
		machine.Update(0.01f);
		Require(machine.GetCurrentState() == EnemyStateType::Attack, "Fast attack waits for follow-through");
		StepRuntime(playback, 0.4f);
		machine.Update(0.01f);
		Require(machine.GetCurrentState() == EnemyStateType::Attack, "Wait for drawn end");
		skin->GetOwner()->LateUpdateRuntime();
		skin->Draw(&renderer);
		machine.Update(0.01f);
		Require(machine.GetCurrentState() == EnemyStateType::Chase && health->GetCurrentHealth() == before, "Miss then return to chase");
		player.GetTransform()->SetWorldPosition(origin - Vector3::UnitZ * 2.0f);
		machine.Update(0.01f);
		Require(machine.GetCurrentState() == EnemyStateType::Attack &&
			(enemy.GetTransform()->GetForward() + Vector3::UnitZ).Length() < DirectionTolerance, "Re-aim only on the next swing");
		machine.Update(0.2f);
		Require(machine.GetCurrentState() == EnemyStateType::Attack && playback->GetAnimationTime() == 0, "Restart from zero, ignore preceding end pose");
		machine.Update(0.31f);
		Require(machine.GetCurrentState() == EnemyStateType::Chase, "No drawn progress returns to chase");
	}

	/**
	 * @brief 成分の並びを固定し、平行移動と回転を含むポーズ全体を比較可能にする
	 * @param matrix 保存する行列
	 * @return 行優先の16成分
	 */
	Json MatrixValues(const Matrix& matrix)
	{
		Json values = Json::array();
		for (const float (&row)[4] : matrix.m)
			for (float value : row)
			{
				Require(std::isfinite(value), "Non-finite matrix element");
				values.push_back(value);
			}
		return values;
	}

	/**
	 * @brief 読み込み失敗や途中までの書き出しを期待値として採用しないよう検出する
	 * @param path 保存先
	 * @param data 今回の実測値
	 */
	void WriteJson(const std::filesystem::path& path, const Json& data)
	{
		std::ofstream output;
		output.exceptions(std::ios::badbit | std::ios::failbit);
		output.open(path);
		output << data.dump(1) << '\n';
		output.close();
	}

	/**
	 * @brief 基準側からFBXのボーンを列挙し、描画側でボーンの一部が欠けた場合も検出する
	 * @details
	 * - 描画に使うキーから元のFBXを開く
	 * - サブメッシュ間で重複するボーン名をまとめ、ボーンが無ければ失敗にする
	 * @param model メッシュのキー
	 * @return 全サブメッシュのスキニングボーンの名前
	 */
	std::set<std::string> ReadBoneNames(const std::string& model)
	{
		Assimp::Importer importer;
		const aiScene* source = importer.ReadFile(AssetRegistry::GetInstance().GetModelPath(model), 0);
		Require(source != nullptr, "Cannot inspect " + model);
		std::set<std::string> names;
		for (unsigned int i = 0; i < source->mNumMeshes; ++i)
		{
			const aiMesh& mesh = *source->mMeshes[i];
			for (unsigned int j = 0; j < mesh.mNumBones; ++j)
				names.insert(mesh.mBones[j]->mName.C_Str());
		}
		Require(!names.empty(), "No skinning bones in " + model);
		return names;
	}

	/**
	 * @brief ループ境界とフェードを通る再生で、描画済みの全ボーンと実際に届いた点イベントを保存する
	 * @details
	 * - 対象のモデルとクリップを読み、ボーン名と再生開始位置をそろえる
	 * - 固定入力で更新し、腕と視線の指定を反映したポーズを描画する
	 * - 各フレームのポーズ・体の配置・通知を倍率別のファイルに保存する
	 * @param renderer 描画先
	 * @param scale オブジェクトの時間倍率
	 * @param warden Wardenを使う場合は真、Captiveを使う場合は偽
	 */
	void RecordPose(Renderer& renderer, int scale, bool warden)
	{
		const std::string model = warden ? "Warden_Mesh" : "Captive_Mesh";
		const std::set<std::string> bones = ReadBoneNames(model);
		GameObject body;
		body.SetTimeScale(static_cast<float>(scale));
		body.GetTransform()->SetLocalScale(0.17f, 0.17f, 0.17f);
		body.GetTransform()->SetLocalRotation(0.0f, 0.4f, 0.0f);
		Animator* playback = body.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = body.AddComponent<SkeletalMeshRenderer>(0, model);
		playback->SetAnimation(warden ? "Warden_DragWalk_v30" : "Captive_Walk_v01");
		EventLog* events = body.AddComponent<EventLog>(10);
		playback->SetAnimationPhase(0.85f);
		LimbIK* limbIK = body.AddComponent<LimbIK>();
		LookAtIK* lookAt = body.AddComponent<LookAtIK>();
		const std::shared_ptr<const HumanoidRig> rig = playback->GetHumanoidRig();
		Require(rig != nullptr, "Saved rig for the pose baseline");
		const std::string* headName = rig->FindNodeName(HumanBone::Head);
		Require(headName != nullptr, "Head role for the pose baseline");
		Json frames = Json::array();
		size_t eventCount = 0;
		for (int frame = 0; frame < 12; ++frame)
		{
			// 同じ入力フレームで切り替えると、倍率ごとに異なる位相からフェードが始まる。
			if (frame == 6)
				playback->BlendToAnimation(warden ? "Warden_DragStride_v30" : "Captive_Run_v01", 0.3f, 1.25f);
			body.GetTransform()->SetWorldPosition(Vector3(2.0f + frame, -3.0f, 5.0f));
			StepRuntime(body, 0.1f);
			LimbIKRequest request;
			request.space = LimbIKTargetSpace::ClipHandOffset;
			request.wristOffset = Vector3(0.0f, -2.0f, 1.0f);
			request.weight = 0.75f;
			request.requester = playback;
			limbIK->Request(request);
			lookAt->SetTarget(Vector3(50.0f, 20.0f, 30.0f), 0.5f);
			body.LateUpdateRuntime();
			skin->Draw(&renderer);

			const Matrix world = body.GetTransform()->GetWorldMatrix();
			// テストのモデル補正は単位行列。描画済みのボーンから配置だけを取り除くとモデル空間になる。
			const Matrix worldToModel = world.Invert();
			Json sample = {{"body", MatrixValues(world)}, {"time", playback->GetAnimationTime()}, {"events", events->mEvents}};
			for (const std::string& bone : bones)
			{
				Matrix node;
				Require(playback->TryGetNodeWorldMatrix(bone, node), "Missing drawn bone: " + model + "/" + bone);
				sample["bones"][bone] = MatrixValues(node * worldToModel);
			}
			// 頭と左右の手首は、配置とIKの両方を含むワールド空間でも比較する。
			const char* leftHand = warden ? "hand.L" : "Hand.L";
			const char* rightHand = warden ? "hand.R" : "Hand.R";
			for (const char* name : {headName->c_str(), leftHand, rightHand})
			{
				Matrix node;
				Require(playback->TryGetNodeWorldMatrix(name, node), std::string("Missing IK node: ") + name);
				sample["world"][name] = MatrixValues(node);
			}
			frames.push_back(std::move(sample));
			eventCount += events->mEvents.size();
			events->mEvents.clear();
		}
		Require(!warden || eventCount > 0, "Warden walk must dispatch footsteps");
		WriteJson(Output / (model + "-" + std::to_string(scale) + ".json"), frames);
	}

	/**
	 * @brief プレイヤーと机を別々に狙い、命中と追跡復帰を状態と対象の変化から実測する
	 * @details
	 * - 敵と標的を他のコライダーから離れた位置に配置し、追跡から始める
	 * - 標的を近づけ、攻撃に入った位置と命中した時刻を採る
	 * - 追跡へ戻ったら記録を返す。制限フレームを超えた場合は失敗にする
	 * @param renderer 計算済みの攻撃ポーズを描く描画先
	 * @param scene テスト用のシーン
	 * @param scale 敵の個別倍率
	 * @param useTable 机をプレイヤーの手前に置く場合は真
	 * @param settings AlphaSceneに保存された攻撃設定
	 * @return 振り始めの距離と命中・追跡復帰のフレームおよび時刻
	 */
	Json RecordAttack(Renderer& renderer, Scene& scene, int scale, bool useTable, const Json& settings)
	{
		const Vector3 origin(1000.0f * scale, 0.0f, useTable ? 2000.0f : 1000.0f);
		GameObject* enemy = GameObject::Instantiate("BaselineEnemy");
		enemy->SetTimeScale(static_cast<float>(scale));
		enemy->GetTransform()->SetWorldPosition(origin);
		GameObject* player = GameObject::Instantiate("BaselinePlayer");
		PlayerHealth* health = player->AddComponent<PlayerHealth>();
		// 基準の足元座標を保ったまま、プレイヤーと同じ高さ・半径の移動カプセルを置く。
		player->AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0}, {"y", 9.0f}, {"z", 0}}}, {"Height", 18.0f}, {"Radius", 3.2f}});
		Animator* playback = enemy->AddComponent<Animator>();
		SkeletalMeshRenderer* skin = enemy->AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		playback->SetAnimation("Warden_DragWalk_v30");
		// 選択用の敵の原点は基準入力と同じにして、描画する鉈に実シーンの縮尺と正面補正を掛ける。
		skin->SetLocalRenderMatrix(Matrix::CreateScale(0.1694f) * Matrix::CreateRotationY(DirectX::XM_PI));
		AttachTestBlade(*enemy, *GameObject::Instantiate("TestBlade"));
		EnemyAttack* attack = enemy->AddComponent<EnemyAttack>();
		attack->LoadComponent(settings);
		EnemyAIContext context;
		EnemyAIBlackBoard board;
		context.enemyAIBlackBoard = &board;
		// 追跡の目的地を受け取るエージェントは本番どおり用意し、距離の入力は試験側で固定する。
		enemy->AddComponent<NavMeshAgent>()->SetEnabled(false);
		context.enemyMover = enemy->AddComponent<EnemyMover>();
		context.enemyAttack = attack;
		context.enemyAnimator = enemy->AddComponent<EnemyAnimator>();
		AttackDriver* driver = enemy->AddComponent<AttackDriver>(40);
		context.stateMachine = &driver->mMachine;
		BreakableTableBehaviour* table = nullptr;
		if (useTable)
		{
			GameObject* prop = PrefabUtility::InstantiatePrefab("TablePrefab");
			Require(prop != nullptr, "Missing TablePrefab");
			prop->GetTransform()->SetWorldPosition(origin + Vector3(0, 0, 3.2f));
			prop->GetTransform()->SetLocalRotation(0, 0, 0);
			prop->GetTransform()->SetLocalScale(1, 1, 1);
			table = prop->GetComponent<BreakableTableBehaviour>();
			Require(table && table->CanBreak(), "Missing intact table");
		}
		scene.UpdateEditor(0.0f);
		enemy->StartRuntime();
		board.mPlayer = player;
		board.mCanSeePlayer = true;
		board.mLastKnownPlayerPosition = origin + Vector3(0, 0, 13.0f);
		driver->mMachine.Init(&context, EnemyStateType::Chase);
		Json record;
		int startFrame = -1;
		const int initialHealth = health->GetCurrentHealth();
		constexpr float FrameSeconds = 1.0f / 60.0f;
		for (int frame = 0; frame < 240; ++frame)
		{
			// 追跡中だけ一定の刻みで近づけ、実際に攻撃へ遷移したフレームの距離を採る。
			if (startFrame < 0)
			{
				board.mLastKnownPlayerPosition = origin + Vector3(0, 0, 13.0f - 0.1f * frame);
				player->GetTransform()->SetWorldPosition(board.mLastKnownPlayerPosition);
			}
			StepRuntime(*enemy, FrameSeconds);
			if (startFrame < 0 && driver->mMachine.GetCurrentState() == EnemyStateType::Attack)
			{
				startFrame = frame;
				record["startFrame"] = frame;
				record["startDistance"] = (player->GetTransform()->GetWorldPosition() - enemy->GetTransform()->GetWorldPosition()).Length();
				Require((context.breakTarget.Get() != nullptr) == useTable, "Incorrect swing target");
			}
			enemy->LateUpdateRuntime();
			enemy->Draw(&renderer);
			// 攻撃開始からの描画フレームとゲーム内秒を両方残し、倍率による丸めの差を検出する。
			const int elapsed = frame - startFrame;
			const Json stamp = {{"frame", frame}, {"swingSeconds", elapsed * FrameSeconds * scale}};
			bool hit = health->GetCurrentHealth() < initialHealth;
			if (table) hit = !table->CanBreak();
			if (!record.contains("hit") && hit)
				record["hit"] = stamp;
			if (startFrame >= 0 && driver->mMachine.GetCurrentState() == EnemyStateType::Chase)
			{
				if (!record.contains("hit")) record["hit"] = nullptr;
				Require(playback->GetPoseRecord().currentClipTime->hasReachedEnd, "Only the naturally completed swing resumes chase");
				record["chase"] = stamp;
				// 状態機械が参照するこの試験の黒板を破棄する前に、敵から状態機械を外す。
				enemy->RemoveComponent(driver);
				return record;
			}
		}
		throw std::runtime_error("Attack did not complete");
	}

	/**
	 * @brief 実クリップで振りを進め、対象の位置・遮蔽・個別倍率で被害が変わる条件を確かめる
	 * @details
	 * - Wardenとプレイヤーの移動カプセルを実シーンと同じ大きさで配置する
	 * - 正面・背後・壁の前をそれぞれ一振りし、実際に重なった候補だけを攻撃側へ渡す
	 * - 区間を一度に通り過ぎる更新と、描画後に体を動かしたときの胸の原点も確認する
	 * @param renderer 攻撃ポーズの描画先
	 * @param scene 遮蔽物を登録するシーン
	 * @param scale ゲームオブジェクトの個別倍率
	 */
	void TestWeaponDamage(Renderer& renderer, Scene& scene, int scale)
	{
		const Vector3 origin(3000.0f + scale * 100.0f, 0, 4000.0f);
		GameObject enemy, player;
		enemy.SetTimeScale(static_cast<float>(scale));
		enemy.GetTransform()->SetWorldPosition(origin);
		enemy.GetTransform()->SetLocalScale(0.1694f, 0.1694f, 0.1694f);
		Animator* playback = enemy.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = enemy.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		playback->SetAnimation("Warden_Player_Overhead_v26");
		skin->SetLocalRenderMatrix(Matrix::CreateRotationY(DirectX::XM_PI));
		playback->SetLoop(false);
		GameObject bladeChild;
		WeaponHitbox* weapon = AttachTestBlade(enemy, bladeChild);
		Vector3 contactPosition;
		EnemyAttack* attack = enemy.AddComponent<EnemyAttack>();
		CapsuleCollider* capsule = player.AddComponent<CapsuleCollider>();
		capsule->SetHeight(18.0f);
		capsule->SetRadius(3.2f);
		capsule->SetCenter(0, 9.0f, 0);
		PlayerHealth* health = player.AddComponent<PlayerHealth>();
		GameObject* wall = GameObject::Instantiate("WeaponDamageWall");
		wall->GetTransform()->SetWorldPosition(origin + Vector3(0, 15, 10));
		BoxCollider* barrier = wall->AddComponent<BoxCollider>();
		barrier->SetSize(12, 60, 1);
		scene.UpdateEditor(0.0f);
		Require(!weapon->TryGetContact(&player, contactPosition), "No contact before drawing the first pose");
		for (int scenario = 0; scenario < 3; ++scenario)
		{
			const bool behind = scenario == 1;
			const bool blocked = scenario == 2;
			barrier->SetEnabled(blocked);
			player.GetTransform()->SetWorldPosition(origin + Vector3(0, 0, behind ? -20.0f : 20.0f));
			playback->SetAnimation("Warden_Player_Overhead_v26");
			weapon->ResetSwing();
			attack->BeginSwing();
			const int before = health->GetCurrentHealth();
			int overlaps = 0;
			int applications = 0;
			// 倍率2でも描画はフレームに一度。実際の更新入口から同じクリップ秒まで進める。
			for (int frame = 0; frame < 180 / scale && playback->GetAnimationTime() < 82.0f / 60.0f; ++frame)
			{
				StepRuntime(enemy, 1.0f / 60.0f);
				enemy.LateUpdateRuntime();
				enemy.Draw(&renderer);
				if (weapon->TryGetContact(&player, contactPosition))
				{
					++overlaps;
					if (attack->TryApplyWeaponHit(&player, contactPosition)) ++applications;
				}
			}
			const int expected = !behind && !blocked ? 1 : 0;
			Require((overlaps > 0) == !behind && applications == expected && health->GetCurrentHealth() == before - expected,
				"Front, behind and wall damage at scale " + std::to_string(scale) + ", case " + std::to_string(scenario));
		}
		barrier->SetEnabled(false);
		wall->Destroy();
		// 大きな相手でも、区間内のポーズを一度も描かなければ空振りになる。
		capsule->SetRadius(60);
		capsule->SetHeight(120);
		capsule->SetCenter(0, 0, 0);
		player.GetTransform()->SetWorldPosition(origin);
		weapon->ResetSwing();
		attack->BeginSwing();
		playback->SetAnimation("Warden_Player_Overhead_v26");
		playback->SetAnimationPhase(52.0f / 150.0f);
		enemy.LateUpdateRuntime();
		enemy.Draw(&renderer);
		Require(!weapon->TryGetContact(&player, contactPosition), "No contact before the downswing");
		const PosedClipTime& beforeSkip = playback->GetPoseRecord().currentClipTime.value();
		const float secondsPastEnd = beforeSkip.hitboxRange.value().end - beforeSkip.clipTime + 1.0f / 60.0f;
		StepRuntime(enemy, secondsPastEnd / scale);
		enemy.LateUpdateRuntime();
		enemy.Draw(&renderer);
		Vector3 chest;
		// 描画用の縮尺を一度だけ掛けた胸の高さになることを、ワールド座標の丸め誤差以内で確かめる。
		Require(weapon->TryGetPosedChest(146, chest) &&
			(chest - (origin + Vector3::Up * (146.0f * 0.1694f))).Length() < 0.001f, "Chest height under Warden's render transform");
		enemy.GetTransform()->SetWorldPosition(origin + Vector3(100, 0, 0));
		Vector3 movedChest;
		Require(weapon->TryGetPosedChest(146, movedChest) && movedChest == chest, "Occlusion origin stays with the drawn pose");
		Require(!weapon->TryGetContact(&player, contactPosition), "A whole skipped interval misses");
		Require(attack->TryApplyWeaponHit(&player, chest) && !attack->TryApplyWeaponHit(&player, chest),
			"A swing applies damage at most once");
		// 胸と接触点が重なる場合は光線の正規化を避ける。体力が尽きた後は次の振りも消費しない。
		attack->BeginSwing();
		Require(attack->TryApplyWeaponHit(&player, chest) && health->IsDead(), "Coincident endpoints are unobstructed");
		attack->BeginSwing();
		Require(!attack->TryApplyWeaponHit(&player, chest), "Dead targets take no further damage");
		skin->SetModel("Captive_Mesh");
		Require(!weapon->TryGetContact(&player, contactPosition) && !weapon->TryGetPosedChest(146, chest), "No stale contact immediately after replacing the model");
	}

	/**
	 * @brief 個別倍率ごとに、床の机だけを狙い、対象が消えた場合はそのまま空振りにすることを確かめる
	 * @details
	 * - 実シーン寸法の机と、その鉈が届く位置にプレイヤーを置いて追跡から攻撃に入る
	 * - 対象が残る場合と振り上げ中に消える場合を、描画済みのポーズを使って比較する
	 * @param renderer 攻撃ポーズの描画先
	 * @param scene 家具と攻撃者を配置するシーン
	 * @param settings 配布シーンの攻撃設定
	 * @param scale 敵の個別倍率
	 */
	void TestSelectedFurniture(Renderer& renderer, Scene& scene, const Json& settings, int scale)
	{
		for (bool removeTable : {false, true})
		{
			const Vector3 origin(4000.0f + scale * 100.0f, 0, removeTable ? 3000.0f : 3500.0f);
			GameObject* enemy = GameObject::Instantiate("FurnitureSwingEnemy");
			enemy->SetTimeScale(static_cast<float>(scale));
			enemy->GetTransform()->SetWorldPosition(origin);
			Animator* playback = enemy->AddComponent<Animator>();
			SkeletalMeshRenderer* skin = enemy->AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
			playback->SetAnimation("Warden_Player_Overhead_v26");
			skin->SetLocalRenderMatrix(Matrix::CreateScale(0.1694f) * Matrix::CreateRotationY(DirectX::XM_PI));
			playback->SetLoop(false);
			EnemyAttack* attack = enemy->AddComponent<EnemyAttack>();
			attack->LoadComponent(settings);
			AttachTestBlade(*enemy, *GameObject::Instantiate("TestBlade"));
			enemy->AddComponent<NavMeshAgent>()->SetEnabled(false);
			GameObject* table = PrefabUtility::InstantiatePrefab("TablePrefab");
			Require(table != nullptr, "Floor table fixture");
			// 配布Prefabの縮尺を保ち、床面の高さを敵の足元に合わせる。
			table->GetTransform()->SetLocalRotation(0, 0, 0);
			table->GetTransform()->SetWorldPosition(origin + Vector3(0, 0, 16));
			BreakableTableBehaviour* breakable = table->GetComponent<BreakableTableBehaviour>();
			GameObject* player = GameObject::Instantiate("FurnitureSwingPlayer");
			// 机とプレイヤーが互いの遮蔽物にならないよう、台所の実シーンと同じく机の奥に立たせる。
			player->GetTransform()->SetWorldPosition(origin + Vector3(0, 0, 32));
			PlayerHealth* health = player->AddComponent<PlayerHealth>();
			player->AddComponent<CapsuleCollider>()->LoadComponent({
				{"Center", {{"x", 0}, {"y", 9}, {"z", 0}}}, {"Height", 18.0f}, {"Radius", 3.2f}});
			EnemyAIContext context;
			EnemyAIBlackBoard board;
			context.enemyMover = enemy->AddComponent<EnemyMover>();
			AttackDriver* driver = enemy->AddComponent<AttackDriver>(40);
			context.stateMachine = &driver->mMachine;
			context.enemyAttack = attack;
			context.enemyAnimator = enemy->AddComponent<EnemyAnimator>();
			context.enemyAIBlackBoard = &board;
			board.mPlayer = player;
			board.mCanSeePlayer = true;
			board.mLastKnownPlayerPosition = player->GetTransform()->GetWorldPosition();
			scene.UpdateEditor(0.0f);
			enemy->StartRuntime();
			driver->mMachine.Init(&context, EnemyStateType::Chase);
			// 経過時間0では通常更新が止まるため、実フレームを一度進めて追跡から攻撃に入る。
			StepRuntime(*enemy, 1.0f / 60.0f);
			Require(driver->mMachine.GetCurrentState() == EnemyStateType::Attack && context.breakTarget.Get() == table,
				"Furniture must be chosen before the swing");
			if (removeTable)
			{
				table->Destroy();
				scene.UpdateEditor(0.0f);
				Require(!context.breakTarget.Get(), "Removed target must no longer resolve");
				// 家具の消失後は鉈が実際に通る位置へ入り、この振りでプレイヤーに切り替わらないことを確かめる。
				player->GetTransform()->SetWorldPosition(origin + Vector3(0, 0, 20));
			}
			const int before = health->GetCurrentHealth();
			bool broken = false;
			for (int frame = 0; frame < 180 && driver->mMachine.GetCurrentState() == EnemyStateType::Attack; ++frame)
			{
				const float sampledSeconds = playback->GetAnimationTime();
				StepRuntime(*enemy, 1.0f / 60.0f);
				if (!removeTable && !broken && !breakable->CanBreak())
				{
					broken = true;
					Require(sampledSeconds >= 53.0f / 60.0f && sampledSeconds < 75.0f / 60.0f,
						"Only the drawn downswing breaks the floor table");
				}
				enemy->LateUpdateRuntime();
				enemy->Draw(&renderer);
			}
			Require(driver->mMachine.GetCurrentState() == EnemyStateType::Chase, "Furniture swing must return to chase");
			Require(broken == !removeTable, "Floor table outcome at object scale " + std::to_string(scale));
			Require(health->GetCurrentHealth() == before, "A furniture swing never switches to damaging the player");
			enemy->RemoveComponent(driver);
			enemy->Destroy();
			player->Destroy();
			if (!removeTable) table->Destroy();
			scene.UpdateEditor(0.0f);
		}
	}

	/**
	 * @brief 実シーンから復元したWardenの刃を保存し直し、許された追加1件だけを基準との比較から外す
	 * @details
	 * - 編集用と同じシーン読み込みで保存結果を再読込し、登録されたコンポーネントの値を調べる
	 * - 保存時の全内容を残し、基準との比較用コピーから同じWardenの確認済みの1件だけを取り除く
	 * @param name 調べるシーン名
	 * @param saved 初回の保存結果。比較用に確認済みのコンポーネントだけを取り除く
	 */
	void CheckWardenWeapon(const std::string& name, Json& saved)
	{
		Json& objects = saved.at("Objects");
		const auto child = std::find_if(objects.begin(), objects.end(), [](const Json& o) { return o.at("Name") == "CleaverHitbox"; });
		Require(child != objects.end(), "Saved attack collider child: " + name);
		const Json& components = child->at("Components");
		const auto find = [&](const char* type) -> const Json& {
			for (const Json& component : components)
				if (component.at("Type") == type) return component;
			throw std::runtime_error(type);
		};
		const Json ownerId = find("Transform").at("ParentUUID");
		const Json& weapon = find("WeaponHitbox");
		Require(weapon.at("BoneName") == "prop_cleaver" && weapon.at("Enable") &&
			!find("BoxCollider").at("Enable"), "Saved bone, attack switch and dedicated box: " + name);
		const std::filesystem::path full = Output.parent_path() / "serialization";
		std::filesystem::create_directories(full);
		WriteJson(full / (name + ".json"), saved);
		objects.erase(child);
		for (const Json& object : objects)
			if (object.at("Name") == "Enemy" && object.at("Uuid") == ownerId)
				for (const Json& component : object.at("Components"))
					if (component.at("Type") == "EnemyAttack" && component.at("AttackRange") == 20.0f &&
						component.at("ChestHeight") == 146.0f && !component.contains("HitTiming")) return;
		throw std::runtime_error("Missing saved Warden or attack settings: " + name);
	}

	/**
	 * @brief 配布データの再生設定を、コンポーネントの読み込み順を逆にしても復元できることを確かめる
	 * @details
	 * - モデルごとに描画設定と再生設定の保存先を確認する
	 * - 保存された2コンポーネントを両方の並び順で読み直し、クリップと保存値を比較する
	 * @param document シーンまたはプレハブの保存結果
	 */
	void CheckPlaybackRoundTrip(const Json& document)
	{
		for (const Json& object : document.at("Objects"))
		{
			const Json* renderer = nullptr;
			const Json* animator = nullptr;
			for (const Json& entry : object.at("Components"))
			{
				if (entry.at("Type") == "SkeletalMeshRenderer") renderer = &entry;
				if (entry.at("Type") == "Animator") animator = &entry;
			}
			if (!renderer) continue;
			Require(animator != nullptr, "Saved renderer has an Animator");
			for (const char* key : {"AnimationPass", "Playing", "Loop", "PlaybackSpeed"})
			{
				Require(animator->contains(key) && !renderer->contains(key), "Animator owns playback settings");
			}
			for (bool animatorFirst : {false, true})
			{
				Json data = object;
				if (animatorFirst) data["Components"] = Json::array({*animator, *renderer});
				else data["Components"] = Json::array({*renderer, *animator});
				GameObject restored;
				restored.LoadGameObject(data);
				Animator* playback = restored.GetComponent<Animator>();
				const AnimationClip* clip = playback->GetBlender().GetClip();
				const std::string& key = animator->at("AnimationPass").get_ref<const std::string&>();
				if (!key.empty()) Require(clip && clip->key == key, "Restored clip key");
				const Json values = playback->SaveComponent();
				for (const char* key : {"AnimationPass", "Playing", "Loop", "PlaybackSpeed"})
					Require(values.at(key) == animator->at(key), "Playback setting round trip");
			}
		}
	}

	/**
	 * @brief 配布データを本番の型登録と保存処理へ通し、元ファイルを保ったまま結果を記録する
	 * @details
	 * - 各シーンを復元し、シーン保存と同じシリアライズ結果を採る
	 * - 一般女性のプレハブを保存し、その設定でインスタンスを更新して参照とクリップを確認する
	 * - 次の攻撃試験に使う敵の設定を返す
	 * @param scene プレハブを展開するテスト用のシーン
	 * @return AlphaSceneの敵に設定された攻撃パラメーター
	 */
	Json RecordSerialization(Scene& scene)
	{
		Json attackSettings;
		for (const std::string name : {"AlphaScene", "NPCTestScene", "DebugScene", "ParticleScene"})
		{
			const Json source = Json::parse(std::ifstream("Json/" + name + ".json"));
			Json saved;
			{
				Scene copy;
				copy.LoadSceneFromJson(source);
				saved = copy.SerializeScene();
			}
			Require(saved.at("Objects").size() == source.at("Objects").size(), "Object count: " + name);
			CheckPlaybackRoundTrip(saved);
			if (name == "AlphaScene" || name == "NPCTestScene" || name == "DebugScene")
			{
				Scene restored;
				restored.LoadSceneFromJson(saved);
				Require(restored.SerializeScene() == saved, "Scene round trip with LookAtIK: " + name);
				GameObject* enemy = restored.FindGameObject("Enemy");
				Require(enemy != nullptr, "Restored Warden: " + name);
				const LookAtIK* lookAt = enemy->GetComponent<LookAtIK>();
				Require(lookAt && lookAt->IsEnabled(), "Restored Warden LookAtIK: " + name);
				if (name != "DebugScene")
				{
					const AnimationEventSound* sound = enemy->GetComponent<AnimationEventSound>();
					Require(sound && sound->IsEnabled(), "Restored Warden event sound: " + name);
					const LimbIK* limb = LimbIK::Find(*enemy, LimbRole::LeftArm);
					Require(limb && limb->IsEnabled(), "Restored Warden left-arm LimbIK: " + name);
				}
			}
			if (name == "AlphaScene" || name == "NPCTestScene" || name == "DebugScene") CheckWardenWeapon(name, saved);
			WriteJson(Output / (name + ".json"), saved);
			if (name == "AlphaScene")
				for (const Json& object : saved.at("Objects"))
					for (const Json& component : object.at("Components"))
						if (object.at("Name") == "Enemy" && component.at("Type") == "EnemyAttack")
							attackSettings = component;
		}
		Require(!attackSettings.empty(), "Missing AlphaScene enemy attack settings");
		const std::string prefab = "CivilianWomanPrefab";
		GameObject* woman = PrefabUtility::InstantiatePrefab(prefab);
		Require(woman != nullptr, "Missing CivilianWomanPrefab");
		scene.UpdateEditor(0.0f);
		// 保存先にある表示名を引き継ぐ本番経路も、作業用コピーで検証する。
		const std::filesystem::path project = std::filesystem::current_path();
		const std::filesystem::path scratch = std::filesystem::absolute(Output.parent_path() / "serialization");
		const std::filesystem::path relative = std::filesystem::path("Json/Prefabs") / (prefab + ".prefab.json");
		std::filesystem::create_directories((scratch / relative).parent_path());
		std::filesystem::copy_file(relative, scratch / relative, std::filesystem::copy_options::overwrite_existing);
		std::filesystem::current_path(scratch);
		Require(PrefabUtility::SavePrefab(woman, prefab), "Prefab save failed");
		std::filesystem::current_path(project);
		const Json savedPrefab = Json::parse(std::ifstream(scratch / relative));
		CheckPlaybackRoundTrip(savedPrefab);
		GameObjectReference reference;
		reference.Set(woman);
		GameObject* replacement = PrefabUtility::UpdateInstanceFromJson(woman, savedPrefab);
		scene.UpdateEditor(0.0f);
		Require(replacement && reference.Get() == replacement, "Updated prefab preserves object reference");
		const Animator* playback = replacement->GetComponent<Animator>();
		Require(playback && playback->GetBlender().GetClip() &&
			playback->GetBlender().GetClip()->key == "CivilianWoman_HuddleShiver_v01",
			"Updated prefab restores animation");
		WriteJson(Output / (prefab + ".json"), savedPrefab);
		return attackSettings;
	}
}

/**
 * @brief 実アセットを同じ入力で更新・描画し、比較ランナーが読む基準を生成する
 * @details
 * - 共通リソースと検証用シーンを準備して保存結果を採る
 * - 個別倍率を切り替え、両モデルの描画・通知・敵の攻撃結果を記録する
 * - 描画先とシーンを閉じ、採取の成否をランナーに返す
 * @return 全項目を採取できた場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		const std::filesystem::path project = std::filesystem::current_path();
		AssetRegistry::GetInstance().Init(project / "assets");
		SoundDataBase::GetInstance().Init();
		std::filesystem::create_directories(Output);
		Scene* scene = OpenEmptyScene(project, std::filesystem::absolute(Output.parent_path() / "empty"), SceneName::DebugScene);
		const Json attack = RecordSerialization(*scene);
		HWND window = CreateWindowExW(0, L"STATIC", L"Animation baseline", WS_OVERLAPPEDWINDOW, 0, 0, 320, 180, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden render window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(320, 180, window)), "Window renderer");
		Time::SetTimeScale(1.0f);
		std::string curveError;
		const std::optional<TimeCurve> curve = TimeCurve::Create({{0,0}, {0.25f,0.5f}, {0.75f,0.5f}, {1,1}}, curveError);
		Require(curve && curve->Evaluate(0.5f) == 0.5f && curve->InverseEvaluate(0.5f) == 0.25f &&
			curve->Evaluate(0.875f) == 0.75f && curve->InverseEvaluate(0.75f) == 0.875f, "Time curve plateau and inverse");
		Require(!TimeCurve::Create({{0,0},{0,0.5f},{1,1}}, curveError) &&
			!TimeCurve::Create({{0,0},{0.3f,0.8f},{0.5f,0.2f},{1,1}}, curveError) &&
			!TimeCurve::Create({{0,0},{1,0.5f}}, curveError), "Invalid time curves");
		TestCurvedPlayback();
		TestAttackFacing(renderer);
		for (int scale : {1, 2})
		{
			TestSelectedFurniture(renderer, *scene, attack, scale);
			TestWeaponDamage(renderer, *scene, scale);
			RecordPose(renderer, scale, true);
			RecordPose(renderer, scale, false);
			Json swings;
			swings["player"] = RecordAttack(renderer, *scene, scale, false, attack);
			swings["table"] = RecordAttack(renderer, *scene, scale, true, attack);
			WriteJson(Output / ("Attack-" + std::to_string(scale) + ".json"), swings);
		}
		renderer.UninitWindow();
		DestroyWindow(window);
		SceneManager::GetInstance().Uninit();
		std::cout << "PASS: animation baseline capture" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
