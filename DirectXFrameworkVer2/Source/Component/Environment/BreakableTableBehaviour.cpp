#include "BreakableTableBehaviour.h"
#include "System/GameLoop/GameTime.h"
#include "GameObject.h"
#include "BoxCollider.h"
#include "MeshRenderer.h"
#include "NavMeshObstacle.h"
#include "ParticleEmitter.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include "SceneManager.h"
#include "Asset/AssetRegistry.h"
#include "ResourceManager.h"
#include "StaticMesh.h"
#include "Physics/MathUtility.h"
#include "Physics/RandomUtility.h"
#include <array>
#include <cmath>
#include <filesystem>
#include <imgui.h>
#include <string>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Quaternion;
using DirectX::SimpleMath::Vector3;

namespace
{
	// 天板12片と、脚を1本につき6分割した24片。元の机と同じ原点・向きで組み合わさる。
	constexpr std::array FragmentModels{
		"GEO_RusticShelfTableTop1_009", "GEO_RusticShelfTableTop2_009", "GEO_RusticShelfTableTop3_009",
		"GEO_RusticShelfTableTop4_009", "GEO_RusticShelfTableTop5_009", "GEO_RusticShelfTableTop6_009",
		"GEO_RusticShelfTableTop7_009", "GEO_RusticShelfTableTop8_009", "GEO_RusticShelfTableTop9_009",
		"GEO_RusticShelfTableTop10_009", "GEO_RusticShelfTableTop11_009", "GEO_RusticShelfTableTop12_009",
		"GEO_RusticShelfTableLeg1_009", "GEO_RusticShelfTableLeg2_009", "GEO_RusticShelfTableLeg3_009",
		"GEO_RusticShelfTableLeg4_009", "GEO_RusticShelfTableLeg5_009", "GEO_RusticShelfTableLeg6_009",
		"GEO_RusticShelfTableLeg7_009", "GEO_RusticShelfTableLeg8_009", "GEO_RusticShelfTableLeg9_009",
		"GEO_RusticShelfTableLeg10_009", "GEO_RusticShelfTableLeg11_009", "GEO_RusticShelfTableLeg12_009",
		"GEO_RusticShelfTableLeg13_009", "GEO_RusticShelfTableLeg14_009", "GEO_RusticShelfTableLeg15_009",
		"GEO_RusticShelfTableLeg16_009", "GEO_RusticShelfTableLeg17_009", "GEO_RusticShelfTableLeg18_009",
		"GEO_RusticShelfTableLeg19_009", "GEO_RusticShelfTableLeg20_009", "GEO_RusticShelfTableLeg21_009",
		"GEO_RusticShelfTableLeg22_009", "GEO_RusticShelfTableLeg23_009", "GEO_RusticShelfTableLeg24_009" };
	constexpr char DustEffectName[] = "TableBreakDust";
	constexpr char SplinterEffectName[] = "TableWoodSplinter";
	constexpr int DustCount = 26;
	constexpr int SplinterCount = 36;
	constexpr float DustSpreadRadius = 3.0f;
	constexpr float SplinterSpreadRadius = 2.6f;

	// 破片の動き。速さは机の拡大率が1のときのメートルの感覚で決め、使うときに机の拡大率を掛ける。
	constexpr float FragmentLifetime = 6.0f;		//破片が残る秒数。残し続けると描画の負担が増えるため、落ちて少し見せたら消す
	constexpr float FragmentGravity = 9.8f;			//破片にかかる重力加速度
	constexpr float FragmentMinOutwardSpeed = 3.5f;
	constexpr float FragmentMaxOutwardSpeed = 5.0f;
	constexpr float FragmentSpeedPerHeight = 0.55f;	//床から1メートル高くなるごとに加える外向きの速さ
	constexpr float FragmentPushSpeed = 2.1f;		//殴られた向きへ押し出される速さ
	constexpr float FragmentMinLiftSpeed = 6.8f;		//脚元の木片も打撃の瞬間に強く跳ね上がるよう、上向きの初速に下限を設ける
	constexpr float FragmentMaxLiftSpeed = 8.8f;
	constexpr float FragmentSpreadAngle = DirectX::XM_PI / 5.0f;	//外向きから左右に散らす最大角度
	constexpr float FragmentMinSpinSpeed = 7.0f;
	constexpr float FragmentMaxSpinSpeed = 12.0f;
	constexpr float FragmentSpinAxisTilt = 0.65f;	//水平な回転軸に加える上下成分の上限
	constexpr float FragmentBounceRestitution = 0.22f;	//床への衝突で上向きに戻す速さの割合
	constexpr float FragmentBounceFriction = 0.38f;		//床との接触後に残す水平速度の割合
	constexpr float FragmentBounceSpinRetention = 0.45f;	//床との接触後に残す角速度の割合

	/** @brief 破片のモデルを先に共有キャッシュへ読み込む 汎用関数にするべきかも*/
	void PreloadFragmentModels()
	{
		const auto& assets = AssetRegistry::GetInstance();
		for (const char* model : FragmentModels)
		{
			const std::string path = assets.GetModelPath(model);
			if (path.empty())
			{
				continue;
			}
		
			const std::string textureDirectory = std::filesystem::path(path).parent_path().generic_string();
			ResourceManager::LoadStaticMesh(path, textureDirectory);
		}
	}
}

BreakableTableBehaviour::BreakableTableBehaviour(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 攻撃が当たったフレームにFBXを解析して止まって見えないよう、机が作られた時点で破片のモデルを読み込んでおく。
	PreloadFragmentModels();

	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			// E壊れた後は押しても何も起きないので、押せない表示にする。
			ImGui::BeginDisabled(!SceneManager::GetInstance().IsRuntimeSession() || !CanBreak());
			if (ImGui::Button("破壊"))
			{
				TryBreak(nullptr);
			}
			ImGui::EndDisabled();
		});
}

bool BreakableTableBehaviour::CanBreak() const
{
	return !mIsBroken;
}

bool BreakableTableBehaviour::TryBreak(GameObject* attacker)
{
	// 壊れた後にもう一度呼ばれても壊さない
	if (!CanBreak())
	{
		return false;
	}

	mIsBroken = true;

	// 音を出す位置。机の原点は脚の下（床）にあるので、箱の当たり判定があればその中心（机のまん中）を使う。
	Vector3 impactCenter = mTransform ? mTransform->GetWorldPosition() : Vector3::Zero;

	// 壊れた机にプレイヤーや敵がぶつからず、敵の攻撃のレイも当たらないよう、箱の当たり判定を外す。
	if (auto* collider = mOwner->GetComponent<BoxCollider>())
	{
		impactCenter = collider->GetWorldBox().Center;
		collider->SetEnabled(false);
	}

	// 障害物のあった場所を通る経路を取り直して通れるようにする
	if (auto* obstacle = mOwner->GetComponent<NavMeshObstacle>())
	{
		obstacle->ReleaseBlock();
	}

	// 元の机を見えなくする。GameObjectごと消さないのは、壊れた後もこのコンポーネントで破片を動かし続けるため
	if (auto* mesh = mOwner->GetComponent<MeshRenderer>())
	{
		mesh->SetEnabled(false);
	}

	// 破片を殴られた方向へ飛ばすため、攻撃者から机のまん中へ向かう水平な向きを求める。
	// 敵の原点と机の中心の高さの差で、破片が上や下へ押されないようにするため高さを除く。
	// 攻撃者が分からない場合や位置が重なっている場合は、0のまま押し出す向きを足さない。
	Vector3 awayFromAttacker = Vector3::Zero;
	if (attacker && attacker->GetTransform())
	{
		MathUtility::TryGetHorizontalDirection(impactCenter - attacker->GetTransform()->GetWorldPosition(), awayFromAttacker);
	}

	// 消した元の机の代わりに破片を出し、殴られた方へ崩れるように飛ばす。
	SpawnFragments(awayFromAttacker);

	// 粉じんは机のまん中から広がり、割れた木の細片は打撃の方向へ先に抜ける。
	ParticleEmitter::SpawnBurst(DustEffectName, impactCenter, Vector3::Up, DustCount, DustSpreadRadius);
	ParticleEmitter::SpawnBurst(SplinterEffectName, impactCenter, Vector3::Up + awayFromAttacker, SplinterCount, SplinterSpreadRadius, mOwner);

	//音の発信者を敵にして鳴らす
	SoundEmitRequest sound;
	sound.position = impactCenter;
	sound.seLabel = SELabel::TableBreak;
	sound.source = attacker;
	SoundEventSystem::GetInstance().Emit(sound);
	return true;
}

void BreakableTableBehaviour::SpawnFragments(const Vector3& awayFromAttacker)
{
	// 破片のモデルは元の机と同じ原点・向きで作られているので、机と同じ位置・回転・拡大率を与えれば、壊れる直前の机とぴったり重なる位置に並ぶ
	Matrix world = mTransform->GetWorldMatrix();
	Vector3 scale;
	Quaternion rotation;
	Vector3 position;
	if (!world.Decompose(scale, rotation, position))
	{
		return;
	}
	// 机の原点は脚の下端（床に接する所）にあるので、その高さを床とみなして破片を止める。
	mFloorY = position.y;
	mFragmentScale = scale;

	//机の拡大率を掛けて、机の大きさと動きの大きさを比例させる
	const float motionScale = std::abs(scale.y);

	const auto& assets = AssetRegistry::GetInstance();
	mFragments.reserve(FragmentModels.size());
	for (const char* model : FragmentModels)
	{
		// モデルが見つからない破片だけを飛ばし、残りの破片は出せるようにする。
		if (assets.GetModelPath(model).empty())
		{
			continue;
		}

		// 破片には共通の名前を付ける
		GameObject* piece = GameObject::Instantiate("TableFragment");
		MeshRenderer* renderer = piece->AddComponent<MeshRenderer>(0, model, model);
		// 壊した後に通れる場所なので、散らばった木片を経路探索用の地形に含めない。
		renderer->SetIncludedInNavMeshBake(false);

		const auto mesh = renderer->GetStaticMesh();
		// 床に置く計算に箱の大きさを使うので、大きさが取れない破片は出さない。
		if (!mesh || !mesh->GetBounds().IsValid())
		{
			piece->Destroy();
			continue;
		}

		Transform* transform = piece->GetTransform();
		transform->SetLocalPosition(position);
		transform->SetLocalRotation(rotation);
		transform->SetLocalScale(scale);

		//破片リストにUUIDと、動かすのに使う値を登録
		const MeshBounds& bounds = mesh->GetBounds();
		Fragment fragment;
		fragment.object.Set(piece);
		fragment.localCenter = bounds.GetCenter();
		fragment.localExtents = bounds.GetSize() * 0.5f;
		// 壊れる直前にその破片があった場所から動き出させるため、破片の中心をワールド座標へ変換しておく。
		fragment.center = Vector3::Transform(fragment.localCenter, world);
		fragment.rotation = rotation;

		// 同じ脚の破片が重なって飛ばないよう、外向きから左右に散らす。
		// 机の真ん中にある破片は外向きが定まらないため、水平面の全方向から選ぶ。
		Vector3 outward;
		const bool hasOutward = MathUtility::TryGetHorizontalDirection(fragment.center - position, outward);
		const float spreadAngle = hasOutward ? FragmentSpreadAngle : DirectX::XM_PI;
		const float yaw = RandomUtility::Between(-spreadAngle, spreadAngle);
		const Vector3 launchDirection = Vector3::Transform(
			hasOutward ? outward : Vector3::Right, Quaternion::CreateFromAxisAngle(Vector3::Up, yaw));

		// 高い位置の破片を遠くへ飛ばし、跳ね上がる速さもばらつかせて、着地する場所とタイミングをずらす。
		// 攻撃の向きに押す成分を足し、机の大きさに合わせて全体の速さを調整する。
		const float outwardSpeed = RandomUtility::Between(FragmentMinOutwardSpeed, FragmentMaxOutwardSpeed)
			+ fragment.localCenter.y * FragmentSpeedPerHeight;
		const float liftSpeed = RandomUtility::Between(FragmentMinLiftSpeed, FragmentMaxLiftSpeed);
		fragment.velocity = (launchDirection * outwardSpeed + awayFromAttacker * FragmentPushSpeed + Vector3::Up * liftSpeed) * motionScale;

		// 飛ぶ向きに直交する水平軸で縦に回しつつ、軸を少し傾けて破片ごとに違う面を見せる。
		// 軸を単位ベクトルにそろえ、傾きが変わっても指定した角速度で回るようにする。
		fragment.spinAxis = launchDirection.Cross(Vector3::Up)
			+ Vector3::Up * RandomUtility::Between(-FragmentSpinAxisTilt, FragmentSpinAxisTilt);
		fragment.spinAxis.Normalize();
		fragment.spinSpeed = RandomUtility::Between(FragmentMinSpinSpeed, FragmentMaxSpinSpeed);
		mFragments.push_back(fragment);
	}
}

/**
 * @brief 破片を空中で回転させ、床で一度跳ね返った後に寿命が来るまで残す
 */
void BreakableTableBehaviour::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	// 壊れていない机では、毎フレームすぐ抜ける
	if (mFragments.empty())
	{
		return;
	}

	mFragmentAge += deltaTime;
	// 速さと同じく、重力も机の拡大率に合わせる。机が大きいほど、同じ見た目の速さで落ちるには大きな重力がいる。
	const float gravity = FragmentGravity * std::abs(mFragmentScale.y);
	for (Fragment& fragment : mFragments)
	{
		GameObject* piece = fragment.object.Get();
		if (!piece)
		{
			continue;
		}

		//一定時間立てばオブジェクト破壊
		if (mFragmentAge >= FragmentLifetime)
		{
			piece->Destroy();
			continue;
		}
		// 床に着いた破片はもう動かさない。
		if (fragment.isSettled)
		{
			continue;
		}

		//フレームの最初の速度に加えて、その間に重力で変わる分（½gt²）も引く。
		fragment.center += fragment.velocity * deltaTime - Vector3::Up * (0.5f * gravity * deltaTime * deltaTime);
		fragment.velocity.y -= gravity * deltaTime;

		// 発射時に決めた軸で回し続け、破片ごとに違う向きへ転がるようにする。
		fragment.rotation *= Quaternion::CreateFromAxisAngle(fragment.spinAxis, fragment.spinSpeed * deltaTime);

		// 回転・拡大した箱が縦にどれだけ広がるかを求め、破片の中心ではなく下端を床に合わせる。
		const Matrix pose = Matrix::CreateScale(mFragmentScale) * Matrix::CreateFromQuaternion(fragment.rotation);

		//現状の回転における床からの高さを求める
		const float halfHeight = std::abs(pose._12) * fragment.localExtents.x + std::abs(pose._22) * fragment.localExtents.y + std::abs(pose._32) * fragment.localExtents.z;

		// 上向きに動いている間は着地にしない。脚の破片は最初から下端が床の高さにあるので、
		// この条件が無いと、跳ね上がる前の最初のフレームで着地したことになって動かなくなる。
		if (fragment.velocity.y <= 0.0f && fragment.center.y - halfHeight <= mFloorY)
		{
			fragment.center.y = mFloorY + halfHeight;
			// 初回の着地では短く跳ね返り、摩擦で横滑りと回転を抑えて木片の重さを出す。
			// 二度目は床で止め、細かい跳ね返りを繰り返すのを防ぐ。
			if (!fragment.hasBounced)
			{
				fragment.hasBounced = true;
				fragment.velocity.x *= FragmentBounceFriction;
				fragment.velocity.y *= -FragmentBounceRestitution;
				fragment.velocity.z *= FragmentBounceFriction;
				fragment.spinSpeed *= FragmentBounceSpinRetention;
			}
			else
			{
				fragment.isSettled = true;
			}
		}

		// 破片のモデルの原点は机全体の原点にあるので、原点のまま回すと、机の原点のまわりを大きく振り回される。
		// 中心から原点までのずれ（回転・拡大の後）を引いた所を原点の位置にして、破片が自分の中心で回るようにする。
		piece->GetTransform()->SetLocalPosition(fragment.center - Vector3::TransformNormal(fragment.localCenter, pose));
		piece->GetTransform()->SetLocalRotation(fragment.rotation);
	}

	// 寿命が来た破片はすべて消したので、次のフレームからは先頭の判定ですぐ抜けるようにする。
	if (mFragmentAge >= FragmentLifetime)
	{
		mFragments.clear();
	}
}
