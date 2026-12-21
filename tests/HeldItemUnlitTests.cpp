// 手に持ったアイテムだけがUnlitで描かれ、インベントリへしまったりワールドへ戻したりすると
// 通常のライティングに戻ることを確かめるテスト
#include "Component/Common/MeshRenderer.h"
#include "Component/Item/ItemComponent.h"
#include "Asset/AssetRegistry.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "EngineTestSupport.h"
#include "GameObject.h"
#include "Prefab/PrefabUtility.h"
#include "RenderTestSupport.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Transform.h"
#include <ScreenGrab.h>
#include <wincodec.h>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	constexpr UINT Width = 640;
	constexpr UINT Height = 360;

	/** @brief 投擲と同じワールドへ戻す経路を、テストから呼べるようにしたアイテム */
	class ReleasableItem : public ItemComponent
	{
		DECLARE_COMPONENT(ReleasableItem)
	public:
		explicit ReleasableItem(GameObject* owner) : ItemComponent(owner) {}
		using ItemComponent::ReleaseToWorld;
	};

	/**
	 * @brief 本番のパス順でシーンを1フレーム描いて保存し、各ピクセルの明るさを返す
	 * @param renderer 描画先のRenderer
	 * @param scene 描画するシーン
	 * @param view ビュー行列
	 * @param projection 投影行列
	 * @param file 目視確認用に保存する画像のパス
	 * @return 画面左上から行ごとに並べた、0から1の明るさ
	 */
	std::vector<float> CaptureLuminance(
		Renderer& renderer,
		Scene* scene,
		Matrix& view,
		Matrix& projection,
		const std::filesystem::path& file)
	{
		RenderScenePasses(renderer, scene, view, projection);
		const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
			GUID_ContainerFormatPng, file.c_str())), "Save image");

		std::vector<float> luminance(static_cast<std::size_t>(Width) * Height);
		ForEachReadbackRow(target.Get(), [&](UINT y, const std::uint8_t* row)
		{
			for (UINT x = 0; x < Width; ++x)
			{
				luminance[static_cast<std::size_t>(y) * Width + x] =
					(row[x * 4] + row[x * 4 + 1] + row[x * 4 + 2]) / (3.0f * 255.0f);
			}
		});
		return luminance;
	}

	/**
	 * @brief ライトの届かない場所で、手に持ったバールがUnlitによって通常のライティングより明るく描かれることを確かめる
	 * @param scene テストシーン
	 * @param outputDir 画像の保存先
	 */
	void TestHeldItemIsDrawnUnlit(Scene* scene, const std::filesystem::path& outputDir)
	{
		GameObject* camera = GameObject::Instantiate("Camera");
		GameObject* crowbarObject = PrefabUtility::InstantiatePrefab("CrowbarPrefab");
		Require(crowbarObject != nullptr, "Crowbar prefab must load");
		ItemComponent* crowbar = crowbarObject->GetComponent<ItemComponent>();
		MeshRenderer* crowbarRenderer = crowbarObject->GetComponent<MeshRenderer>();
		Require(crowbar && crowbarRenderer, "Crowbar must have an item and a mesh renderer");
		Require(!crowbarRenderer->IsUnlit(), "Crowbar in the world must be lit");

		crowbar->SetInventoryState(true, camera->GetTransform());
		Require(crowbar->IsHeld(), "Crowbar must be in hand");
		Require(crowbarRenderer->IsUnlit(), "Held crowbar must be drawn unlit");

		scene->StartEditor();
		scene->UpdateEditor(0.0f);

		HWND window = CreateWindowExW(0, L"STATIC", L"Held item unlit test", WS_OVERLAPPEDWINDOW,
			0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		// 手持ちのアイテムはカメラの子なので、ゲームと同じ視野角でカメラから見れば画面右下に映る。
		const Vector3 eye = camera->GetTransform()->GetWorldPosition();
		Matrix view = DirectX::XMMatrixLookAtLH(eye, eye + camera->GetTransform()->GetForward(), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(CameraComponent::FieldOfViewDegrees),
			static_cast<float>(Width) / Height, 0.1f, 1000.0f);

		const std::vector<float> unlit = CaptureLuminance(renderer, scene, view, projection, outputDir / "held_crowbar_unlit.png");
		crowbarRenderer->SetUnlit(false);
		const std::vector<float> lit = CaptureLuminance(renderer, scene, view, projection, outputDir / "held_crowbar_lit.png");
		crowbarRenderer->SetUnlit(true);

		// ライトの届かない場所はゲームと同じLightSettingsの環境光だけで照らされ、通常のライティングでは素材の色より暗くなる。
		// Unlitなら素材の色のまま映るので、バールの形の範囲だけが明るくなる。
		// 環境光を調整しても判定が崩れにくいよう、見た目で分かる程度の差があるピクセルだけを数える。
		int brighterWhenUnlit = 0;
		for (std::size_t index = 0; index < unlit.size(); ++index)
		{
			if (unlit[index] - lit[index] > 0.05f)
			{
				++brighterWhenUnlit;
			}
		}
		std::cout << "Pixels brighter when unlit: " << brighterWhenUnlit << "\n";
		Require(brighterWhenUnlit > 500, "Unlit held crowbar must be clearly brighter than the lit one where no light reaches");

		renderer.UninitWindow();
		DestroyWindow(window);

		// インベントリへしまった後は非表示になるが、次にワールドへ出たとき光らないよう通常のライティングに戻す。
		crowbar->SetInventoryState(false, camera->GetTransform());
		Require(!crowbar->IsHeld(), "Stowed crowbar must leave the hand");
		Require(!crowbarRenderer->IsUnlit(), "Stowed crowbar must be lit again");
	}

	/**
	 * @brief 投擲と同じくワールドへ戻したアイテムが、通常のライティングに戻ることを確かめる
	 */
	void TestReleasedItemIsLit()
	{
		GameObject* camera = GameObject::Instantiate("ReleaseCamera");
		GameObject* itemObject = GameObject::Instantiate("ReleasableItem");
		MeshRenderer* itemRenderer = itemObject->AddComponent<MeshRenderer>();
		itemRenderer->SetModel("crowbar_GEO", "crowbar_GEO");
		ReleasableItem* item = itemObject->AddComponent<ReleasableItem>();

		item->SetInventoryState(true, camera->GetTransform());
		Require(itemRenderer->IsUnlit(), "Held releasable item must be drawn unlit");
		item->ReleaseToWorld(Vector3(0.0f, 0.0f, 5.0f));
		Require(!item->IsHeld(), "Released item must leave the hand");
		Require(!itemRenderer->IsUnlit(), "Released item must be lit again");
	}
}

int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");

		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/HeldItemUnlitTests";
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::DebugScene);
		TestHeldItemIsDrawnUnlit(scene, outputDir);
		TestReleasedItemIsLit();

		manager.Uninit();
		std::cout << "PASS: held item unlit rendering, stow and release restore lighting\n";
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
