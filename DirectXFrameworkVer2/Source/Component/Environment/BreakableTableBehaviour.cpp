#include "BreakableTableBehaviour.h"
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
	// 壊れたとき用に分割した机のモデル（天板2つと脚4つ）。どれも元の机のモデルと同じ原点・向きで作られている。
	constexpr std::array FragmentModels{
		"GEO_RusticShelfTableTop1_007", "GEO_RusticShelfTableTop2_007",
		"GEO_RusticShelfTableLeg1_007", "GEO_RusticShelfTableLeg2_007",
		"GEO_RusticShelfTableLeg3_007", "GEO_RusticShelfTableLeg4_007" };
	constexpr char DustEffectName[] = "DustPuff";	//机が崩れたときに出す土ぼこりのパーティクル設定
	constexpr int DustCount = 12;					//一度に出す土ぼこりの粒の数
	constexpr float DustSpreadRadius = 2.0f;		//土ぼこりを出す位置を散らす球の半径

	// 破片の動き。速さは机の拡大率が1のときのメートルの感覚で決め、使うときに机の拡大率を掛ける。
	constexpr float FragmentLifetime = 6.0f;		//破片が残る秒数。残し続けると描画の負担が増えるため、落ちて少し見せたら消す
	constexpr float FragmentGravity = 9.8f;			//破片にかかる重力加速度
	constexpr float FragmentOutwardSpeed = 1.2f;	//机の中心から外へ散る速さ
	constexpr float FragmentPushSpeed = 0.9f;		//殴られた向きへ押し出される速さ
	constexpr float FragmentLiftSpeed = 1.6f;		//上へ跳ね上がる速さ
	constexpr float FragmentSpinSpeed = 3.0f;		//X軸まわりに転がる速さ（1秒あたりのラジアン）
	constexpr float FragmentYawSpeed = 1.0f;		//Y軸まわりに回る速さ（1秒あたりのラジアン）
	constexpr float FragmentRollSpeed = 1.4f;		//Z軸まわりに回る速さ（1秒あたりのラジアン）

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
			if (ImGui::Button("Break"))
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

	//机のまん中から上向きに土ぼこりを出す
	ParticleEmitter::SpawnBurst(DustEffectName, impactCenter, Vector3::Up, DustCount, DustSpreadRadius);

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
		// 左右の破片で回る向きを逆にする。全部が同じ向きに回ると、机がまとまったまま回っているように見えるため。
		fragment.spin = fragment.localCenter.x < 0.0f ? -FragmentSpinSpeed : FragmentSpinSpeed;

		// 机の中心から外へ散る向きと殴られた向きを足し、「殴られた方へ崩れつつ、ばらける」動きにする。
		// 上向きも足して、少し跳ね上がってから落ちるようにする。最後に机の拡大率を掛けて、机の大きさに合わせる。
		Vector3 outward;
		MathUtility::TryGetHorizontalDirection(fragment.center - position, outward);
		fragment.velocity = (outward * FragmentOutwardSpeed + awayFromAttacker * FragmentPushSpeed + Vector3::Up * FragmentLiftSpeed) * motionScale;
		mFragments.push_back(fragment);
	}
}

/**
 * @brief 破片を回転させながら落とし、床に着いた後も寿命が来るまで残す
 * @param deltaTime シミュレーションの経過秒数
 */
void BreakableTableBehaviour::UpdateRuntime(float deltaTime)
{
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

		// 3つの軸を違う速さで回し、単調でない転がり方にする
		fragment.rotation *= Quaternion::CreateFromYawPitchRoll(FragmentYawSpeed * deltaTime, fragment.spin * deltaTime, FragmentRollSpeed * deltaTime);

		// 回転・拡大した箱が縦にどれだけ広がるかを求め、破片の中心ではなく下端を床に合わせる。
		const Matrix pose = Matrix::CreateScale(mFragmentScale) * Matrix::CreateFromQuaternion(fragment.rotation);

		//現状の回転における床からの高さを求める
		const float halfHeight = std::abs(pose._12) * fragment.localExtents.x + std::abs(pose._22) * fragment.localExtents.y + std::abs(pose._32) * fragment.localExtents.z;

		// 上向きに動いている間は着地にしない。脚の破片は最初から下端が床の高さにあるので、
		// この条件が無いと、跳ね上がる前の最初のフレームで着地したことになって動かなくなる。
		if (fragment.velocity.y <= 0.0f && fragment.center.y - halfHeight <= mFloorY)
		{
			//固定させる
			fragment.center.y = mFloorY + halfHeight;
			fragment.isSettled = true;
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
