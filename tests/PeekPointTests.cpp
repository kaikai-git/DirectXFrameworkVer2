#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "Enemy/PeekPointComponent.h"
#include "GameObject.h"
#include "IBreakable.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

using namespace DirectX::SimpleMath;

namespace
{
	// 位置と向きの許容誤差。行列の掛け算と正規化の丸め誤差だけを許す。
	constexpr float Tolerance = 1.0e-3f;

	// AlphaSceneの家具の拡大率。子のローカル座標がこの倍率を受けても、見る位置の距離が変わらないことを確かめる。
	constexpr float FurnitureScale = 5.3f;

	/**
	 * @brief 壊れたかどうかをテストから切り替えられる、壊せる家具の代わり
	 *
	 * 実際の机（BreakableTableBehaviour）は破片や音の準備が要るため、覗き場所が尋ねる CanBreak だけを持つ。
	 */
	class BreakableStub : public Component, public IBreakable
	{
		DECLARE_COMPONENT(BreakableStub)

	public:
		explicit BreakableStub(GameObject* owner) : Component(owner) {}

		bool CanBreak() const override { return !mIsBroken; }

		bool TryBreak(GameObject*) override
		{
			const bool wasIntact = !mIsBroken;
			mIsBroken = true;
			return wasIntact;
		}

	private:
		bool mIsBroken = false;
	};

	/** @brief テスト用の家具と、その子の覗き場所 */
	struct Furniture
	{
		GameObject* body = nullptr;
		GameObject* point = nullptr;
		PeekPointComponent* peek = nullptr;
	};

	/**
	 * @brief 2つの位置や向きが誤差の範囲で一致するか調べる
	 * @param actual 計算結果
	 * @param expected 期待値
	 * @return 差の長さが許容誤差以内ならtrue
	 */
	bool IsNear(const Vector3& actual, const Vector3& expected)
	{
		return (actual - expected).Length() <= Tolerance;
	}

	/**
	 * @brief 家具を作り、その子に覗き場所を置く
	 * @param position 家具の位置
	 * @param yawDegrees 家具の左右の向き（度）
	 * @param scale 家具の拡大率
	 * @param pointLocal 家具から見た覗き場所の位置（家具の拡大率を受ける）
	 * @return 作った家具と覗き場所
	 */
	Furniture CreateFurniture(const Vector3& position, float yawDegrees, float scale, const Vector3& pointLocal)
	{
		Furniture furniture;
		furniture.body = GameObject::Instantiate("Furniture");
		Transform* body = furniture.body->GetTransform();
		body->SetLocalPosition(position);
		body->SetLocalRotation(Quaternion::CreateFromYawPitchRoll(DirectX::XMConvertToRadians(yawDegrees), 0.0f, 0.0f));
		body->SetLocalScale(scale, scale, scale);

		furniture.point = GameObject::Instantiate("PeekPoint");
		furniture.point->GetTransform()->SetParent(body, false);
		furniture.point->GetTransform()->SetLocalPosition(pointLocal);
		furniture.peek = furniture.point->AddComponent<PeekPointComponent>();
		return furniture;
	}

	/**
	 * @brief 家具の行列から、覗き場所があるべき位置と向きを求める
	 *
	 * 覗き場所の計算をそのまま書き写すと同じ間違いを見逃すため、家具のTransformから独立に求める。
	 * @param furniture 家具と覗き場所
	 * @param pointLocal 家具から見た覗き場所の位置
	 * @param palm 掌の点の期待値の格納先
	 * @param facing 水平な向きの期待値の格納先
	 */
	void CalculateExpectedPose(const Furniture& furniture, const Vector3& pointLocal, Vector3& palm, Vector3& facing)
	{
		const Matrix bodyWorld = furniture.body->GetTransform()->GetWorldMatrix();
		palm = Vector3::Transform(pointLocal, bodyWorld);
		// 覗き場所は家具と同じ向きなので、家具の正面（ローカルの+Z）を水平にそろえたものが向きになる。
		facing = Vector3::TransformNormal(Vector3::UnitZ, bodyWorld);
		facing.y = 0.0f;
		facing.Normalize();
	}

	/** @brief 家具を動かしたり回したりすると、掌の点と向きが付いてくることを確かめる */
	void TestPointFollowsFurniture()
	{
		const Vector3 pointLocal(0.0f, 0.15f, -0.1f);
		Furniture furniture = CreateFurniture(Vector3(10.0f, 2.0f, 5.0f), 90.0f, FurnitureScale, pointLocal);

		Vector3 expectedPalm;
		Vector3 expectedFacing;
		CalculateExpectedPose(furniture, pointLocal, expectedPalm, expectedFacing);
		Vector3 facing;
		Require(furniture.peek->TryGetFacingDirection(facing), "A level peek point must have a facing direction");
		Require(IsNear(furniture.peek->GetPalmPosition(), expectedPalm), "The palm point must follow the furniture's transform");
		Require(IsNear(facing, expectedFacing), "The facing must follow the furniture's rotation");
		// Wardenは床に立つため、向きは水平な単位ベクトルでなければならない。
		Require(std::fabs(facing.y) <= Tolerance && std::fabs(facing.Length() - 1.0f) <= Tolerance, "The facing must be a level unit vector");

		// 家具を別の場所へ動かして回しても、子の覗き場所は家具に対して同じ所に付いてくる。
		Transform* body = furniture.body->GetTransform();
		body->SetLocalPosition(Vector3(-30.0f, 0.0f, 40.0f));
		body->SetLocalRotation(Quaternion::CreateFromYawPitchRoll(DirectX::XMConvertToRadians(200.0f), 0.0f, 0.0f));
		CalculateExpectedPose(furniture, pointLocal, expectedPalm, expectedFacing);
		Require(furniture.peek->TryGetFacingDirection(facing), "A moved peek point must have a facing direction");
		Require(IsNear(furniture.peek->GetPalmPosition(), expectedPalm), "The palm point must follow a moved furniture");
		Require(IsNear(facing, expectedFacing), "The facing must follow a rotated furniture");
	}

	/**
	 * @brief 見る位置は、覗き場所の向きから見た右・上・前でずらし、家具の拡大率を受けないことを確かめる
	 *
	 * 子のローカル座標でずらすと、拡大率5.3の家具では見る位置が5.3倍遠くなってしまう。
	 */
	void TestLookOffsetIgnoresScale()
	{
		// 正面が+Zの家具では、右が+X・上が+Y・前が+Zなので、見る位置のずれは LookOffset そのものになる。
		const Furniture front = CreateFurniture(Vector3(0.0f, 0.0f, 0.0f), 0.0f, FurnitureScale, Vector3::Zero);
		Vector3 look;
		Require(front.peek->TryGetLookPosition(look), "A level peek point must have a look position");
		const Vector3 defaultOffset(6.0f, -9.0f, 20.0f);
		Require(IsNear(look - front.peek->GetPalmPosition(), defaultOffset), "LookOffset must be right, up and forward from the palm point");

		// 拡大率が違っても、回っていても、ずれの長さはゲーム内の同じ長さになる。
		const Furniture unscaled = CreateFurniture(Vector3(50.0f, 0.0f, 0.0f), 135.0f, 1.0f, Vector3::Zero);
		const Furniture scaled = CreateFurniture(Vector3(80.0f, 0.0f, 0.0f), 135.0f, FurnitureScale, Vector3::Zero);
		Vector3 unscaledLook;
		Vector3 scaledLook;
		Require(unscaled.peek->TryGetLookPosition(unscaledLook) && scaled.peek->TryGetLookPosition(scaledLook), "Rotated peek points must have look positions");
		const Vector3 unscaledOffset = unscaledLook - unscaled.peek->GetPalmPosition();
		const Vector3 scaledOffset = scaledLook - scaled.peek->GetPalmPosition();
		Require(IsNear(scaledOffset, unscaledOffset), "The furniture scale must not change the look offset");
		Require(std::fabs(scaledOffset.Length() - defaultOffset.Length()) <= Tolerance, "The look offset must keep its length in game units");

		// 右・前の成分は、覗き場所の向きで回っている。前の成分は向きとのDot積、右の成分は右方向とのDot積で取り出せる。
		Vector3 facing;
		Require(scaled.peek->TryGetFacingDirection(facing), "The scaled peek point must have a facing direction");
		const Vector3 right = Vector3::Up.Cross(facing);
		Require(std::fabs(scaledOffset.Dot(facing) - defaultOffset.z) <= Tolerance, "The forward part must follow the facing");
		Require(std::fabs(scaledOffset.Dot(right) - defaultOffset.x) <= Tolerance, "The right part must follow the facing");
		Require(std::fabs(scaledOffset.y - defaultOffset.y) <= Tolerance, "The up part must stay vertical");
	}

	/** @brief 外す設定・無効化・非アクティブ・向きが定まらない・家具が壊れた、のどれでも使えなくなることを確かめる */
	void TestUsability()
	{
		Furniture furniture = CreateFurniture(Vector3(0.0f, 0.0f, -50.0f), 30.0f, FurnitureScale, Vector3(0.0f, 0.15f, 0.0f));
		PeekPointComponent* peek = furniture.peek;
		Require(peek->IsUsable(), "A new peek point must be usable");

		peek->SetPeekEnabled(false);
		Require(!peek->IsUsable(), "PeekEnabled false must make the point unusable");
		peek->SetPeekEnabled(true);

		peek->SetEnabled(false);
		Require(!peek->IsUsable(), "A disabled component must make the point unusable");
		peek->SetEnabled(true);

		// 家具ごと非表示にした場合も、子の覗き場所は非アクティブになって使えない。
		furniture.body->SetActive(false);
		Require(!peek->IsUsable(), "An inactive furniture must make the point unusable");
		furniture.body->SetActive(true);
		Require(peek->IsUsable(), "Reactivating the furniture must make the point usable again");

		// 正面が真上を向くと水平な向きが決まらず、立ち位置も見る位置も求められない。
		Transform* point = furniture.point->GetTransform();
		point->SetLocalRotation(Quaternion::CreateFromYawPitchRoll(0.0f, DirectX::XMConvertToRadians(-90.0f), 0.0f));
		Vector3 look;
		Require(!peek->IsUsable() && !peek->TryGetLookPosition(look), "A vertical peek point must be unusable");
		point->SetLocalRotation(Quaternion::Identity);
		Require(peek->IsUsable(), "Restoring the rotation must make the point usable again");

		// 壊せる家具は、壊れても元のGameObjectが残るため、壊れたかどうかで使えなくなる。
		BreakableStub* breakable = furniture.body->AddComponent<BreakableStub>();
		Require(peek->IsUsable(), "An intact breakable furniture must keep the point usable");
		breakable->TryBreak(nullptr);
		Require(!peek->IsUsable(), "A broken furniture must make the point unusable");
	}

	/** @brief 作った覗き場所が一覧に載り、外すと一覧から消えることを確かめる */
	void TestInstanceList()
	{
		Furniture furniture = CreateFurniture(Vector3(0.0f, 0.0f, 90.0f), 0.0f, 1.0f, Vector3::Zero);
		const std::vector<PeekPointComponent*>& instances = PeekPointComponent::GetInstances();
		Require(std::find(instances.begin(), instances.end(), furniture.peek) != instances.end(), "A new peek point must be in the list");

		// 外したComponentを一覧に残すと、捜索AIが解放済みのメモリを読んでしまう。
		PeekPointComponent* removed = furniture.peek;
		Require(furniture.point->RemoveComponent(removed), "The peek point must be removable");
		Require(std::find(instances.begin(), instances.end(), removed) == instances.end(), "A removed peek point must leave the list");
	}
}

/** @brief 覗き場所の位置・向き・見る位置・使える条件・一覧を検証する */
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

		// 本番シーンの家具や敵を読み込まないよう、シーンJSONの無い場所で空のシーンを開く。
		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/PeekPointTests";
		OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);

		TestPointFollowsFurniture();
		TestLookOffsetIgnoresScale();
		TestUsability();
		TestInstanceList();

		manager.Uninit();
		std::cout << "PASS: following the furniture, look offset without scale, usability, instance list\n";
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
