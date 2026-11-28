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
#include <array>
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

	// 元の机を見えなくする。GameObjectは消さずに残し、作った破片の一覧と壊れた状態をこのコンポーネントで持ち続ける
	if (auto* mesh = mOwner->GetComponent<MeshRenderer>())
	{
		mesh->SetEnabled(false);
	}

	// 消した元の机の代わりに、同じ形に並べた破片を出す。
	SpawnFragments();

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

void BreakableTableBehaviour::SpawnFragments()
{
	// 破片のGameObjectは今のシーンに作る。GameObject::Instantiateはシーンの有無を確かめないので、ここで確かめる。
	if (!SceneManager::GetInstance().GetCurrentScene() || !mTransform)
	{
		return;
	}

	// 破片のモデルは元の机と同じ原点・向きで作られているので、机と同じ位置・回転・拡大率を与えれば、
	// 壊れる直前の机とぴったり重なる位置に並ぶ。破片は親を持たないので、ワールド行列を分解した値をそのまま使う。
	// DirectXTKのDecomposeはconstの付いていない関数なので、constで返される行列をコピーしてから分解する。
	Matrix world = mTransform->GetWorldMatrix();
	Vector3 scale;
	Quaternion rotation;
	Vector3 position;
	if (!world.Decompose(scale, rotation, position))
	{
		return;
	}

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
		auto* renderer = piece->AddComponent<MeshRenderer>(0, model, model);
		if (!renderer->GetStaticMesh())
		{
			piece->Destroy();
			continue;
		}
		Transform* transform = piece->GetTransform();
		transform->SetLocalPosition(position);
		transform->SetLocalRotation(rotation);
		transform->SetLocalScale(scale);

		//破片リストにUUIDで登録
		Fragment fragment;
		fragment.object.Set(piece);
		mFragments.push_back(fragment);
	}
}
