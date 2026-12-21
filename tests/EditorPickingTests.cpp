#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "EditorPicking.h"
#include "GameObject.h"
#include "MeshRenderer.h"
#include "StaticMesh.h"
#include "Renderer.h"
#include "TestSupport.h"
#include "Transform.h"
#include <DirectXMath.h>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector2;
using DirectX::SimpleMath::Vector3;

namespace
{
	// 逆行列とwでの除算を通るため、位置と方向の最後の桁の誤差を許す。
	constexpr float Tolerance = 0.001f;

	// テストの画面とカメラ。カメラはz=-10から+z方向を向く。
	const Vector2 ScreenSize(1280.0f, 720.0f);
	const Vector3 CameraPosition(0.0f, 0.0f, -10.0f);
	constexpr float NearPlane = 0.1f;
	constexpr float FarPlane = 100.0f;

	/** @brief テストのカメラのビュー行列を作る */
	Matrix MakeView()
	{
		return DirectX::XMMatrixLookAtLH(CameraPosition, Vector3(0.0f, 0.0f, 0.0f), Vector3::UnitY);
	}

	/** @brief CameraComponentと同じ左手系の透視投影で、テストの画面に合わせた射影行列を作る */
	Matrix MakeProjection()
	{
		return DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), ScreenSize.x / ScreenSize.y, NearPlane, FarPlane);
	}

	/**
	 * @brief 画面上の位置からレイを作り、作れたことを確かめて返す
	 * @param screenPosition 画面の左上を原点としたピクセル座標
	 * @return 作ったレイ
	 */
	Physics::Ray MakeRay(const Vector2& screenPosition)
	{
		const std::optional<Physics::Ray> ray = EditorPicking::MakeRayFromScreen(MakeView(), MakeProjection(), screenPosition, ScreenSize);
		Require(ray.has_value(), "A ray must be made from a valid camera and screen");
		return *ray;
	}

	/**
	 * @brief ピッキングの判定に使う一辺2の立方体を指定の位置と拡大率で配置する
	 * @param object モデルを付けるGameObject
	 * @param position 立方体の中心
	 * @param scale 立方体の拡大率
	 * @details
	 * - 原点を中心とする直方体のメッシュを読み込み、各軸の長さを求める
	 * - 各辺が基準の長さになるように拡大率を補正して配置する
	 */
	void SetupCube(GameObject& object, const Vector3& position, const Vector3& scale)
	{
		MeshRenderer* renderer = object.AddComponent<MeshRenderer>();
		renderer->SetModel("GEO_WallSwitchButton", "GEO_WallSwitchButton");
		const std::shared_ptr<StaticMesh> mesh = renderer->GetStaticMesh();
		Require(mesh != nullptr, "The box model must load");
		const MeshBounds& bounds = mesh->GetBounds();
		// 各軸の半幅を1にそろえてから、テストで指定する反転や縮小を適用する。
		const Vector3 halfSize = (bounds.max - bounds.min) * 0.5f;
		Require(halfSize.x > 0 && halfSize.y > 0 && halfSize.z > 0, "The box needs three nonzero dimensions");
		object.GetTransform()->SetLocalPosition(position);
		object.GetTransform()->SetLocalScale(scale.x / halfSize.x, scale.y / halfSize.y, scale.z / halfSize.z);
	}

	/**
	 * @brief 画面の中央と左上から作ったレイが、カメラの位置と視線に沿っていることを確かめる
	 */
	void CheckScreenRay()
	{
		const Physics::Ray center = MakeRay(ScreenSize * 0.5f);
		// 画面の中央はカメラの正面なので、レイはニアクリップ面から+z方向へ、ファークリップ面まで伸びる。
		Require((center.origin - Vector3(0.0f, 0.0f, CameraPosition.z + NearPlane)).Length() < Tolerance,
			"The center ray must start on the near plane in front of the camera");
		Require(center.direction.z > 1.0f - Tolerance, "The center ray must point straight ahead");
		Require(std::fabs(center.distance - (FarPlane - NearPlane)) < 0.01f, "The center ray must reach the far plane");

		// ピクセル座標は下へ行くほどyが増えるため、左上のレイはワールド空間で左（-x）かつ上（+y）へ向く。
		const Physics::Ray topLeft = MakeRay(Vector2(0.0f, 0.0f));
		Require(topLeft.direction.x < -0.1f && topLeft.direction.y > 0.1f, "The top-left ray must point left and up");

		Require(!EditorPicking::MakeRayFromScreen(MakeView(), MakeProjection(), ScreenSize * 0.5f, Vector2(0.0f, 0.0f)).has_value(),
			"A zero-sized screen must not make a ray");
	}

	/**
	 * @brief 手前と奥に並べた立方体のうち、見えている面や状態に応じた物が選ばれることを確かめる
	 */
	void CheckPickObject()
	{
		GameObject nearCube;
		GameObject farCube;
		SetupCube(nearCube, Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 1.0f, 1.0f));
		SetupCube(farCube, Vector3(0.0f, 0.0f, 5.0f), Vector3(1.0f, 1.0f, 1.0f));
		const std::vector<GameObject*> objects = { &farCube, &nearCube };

		const Physics::Ray center = MakeRay(ScreenSize * 0.5f);
		Require(EditorPicking::PickObject(objects, center) == &nearCube, "The nearer cube must be picked regardless of list order");

		// 手前の立方体の正面（z=-1）までの距離は、ニアクリップ面（z=-9.9）から8.9になる。
		float distance = 0.0f;
		Require(nearCube.GetComponent<MeshRenderer>()->RaycastMesh(center, distance), "The center ray must hit the near cube");
		Require(std::fabs(distance - 8.9f) < Tolerance, "The hit distance must reach the front face (got " + std::to_string(distance) + ")");

		// 立方体の横を通るレイは、どちらにも当たらない。
		Require(EditorPicking::PickObject(objects, MakeRay(Vector2(0.0f, 0.0f))) == nullptr, "A ray that misses both cubes must pick nothing");

		// 立方体の内側から見ると、手前の立方体の面はすべて裏向きで、描画でも裏面カリングで消えるため、奥の立方体が選ばれる。
		Physics::Ray insideRay{};
		insideRay.origin = Vector3(0.0f, 0.0f, 0.0f);
		insideRay.direction = Vector3(0.0f, 0.0f, 1.0f);
		insideRay.distance = 100.0f;
		Require(EditorPicking::PickObject(objects, insideRay) == &farCube, "Back faces seen from inside a cube must not be picked");

		// 非アクティブなオブジェクトは描画されないため選ばれない。
		nearCube.SetActive(false);
		Require(EditorPicking::PickObject(objects, center) == &farCube, "An inactive object must not be picked");
		nearCube.SetActive(true);

		// 無効なRendererは描画されないため選ばれない。
		nearCube.GetComponent<MeshRenderer>()->SetEnabled(false);
		Require(EditorPicking::PickObject(objects, center) == &farCube, "An object with a disabled renderer must not be picked");
		nearCube.GetComponent<MeshRenderer>()->SetEnabled(true);
	}

	/**
	 * @brief 負の拡大率で反転した立方体は、描画と同じく正面が消えて奥の面で選ばれることを確かめる
	 */
	void CheckMirroredCube()
	{
		GameObject mirroredCube;
		SetupCube(mirroredCube, Vector3(0.0f, 0.0f, 0.0f), Vector3(-1.0f, 1.0f, 1.0f));

		// x軸で反転すると画面上の頂点の並び順が逆になり、描画では外側の面が裏面カリングで消えて内側の面が残る。
		// そのためレイは正面（z=-1）を通り抜け、内側から見える奥の面（z=1）に当たる。
		float distance = 0.0f;
		Require(mirroredCube.GetComponent<MeshRenderer>()->RaycastMesh(MakeRay(ScreenSize * 0.5f), distance), "The center ray must hit the mirrored cube");
		Require(std::fabs(distance - 10.9f) < Tolerance, "The mirrored cube must be hit on its far face (got " + std::to_string(distance) + ")");
	}

	/**
	 * @brief 0.01倍に縮めたモデルも、行列式が小さいことで判定から漏れずに選べることを確かめる
	 */
	void CheckSmallScaleCube()
	{
		GameObject smallCube;
		SetupCube(smallCube, Vector3(0.0f, 0.0f, 0.0f), Vector3(0.01f, 0.01f, 0.01f));

		// 拡大率0.01の立方体の正面はz=-0.01にあり、ニアクリップ面（z=-9.9）からの距離は9.89になる。
		float distance = 0.0f;
		Require(smallCube.GetComponent<MeshRenderer>()->RaycastMesh(MakeRay(ScreenSize * 0.5f), distance), "The center ray must hit the small cube");
		Require(std::fabs(distance - 9.89f) < Tolerance, "The small cube must be hit on its front face (got " + std::to_string(distance) + ")");
	}
}

int main()
{
	try
	{
		const std::filesystem::path projectDir = std::filesystem::current_path();
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");

		CheckScreenRay();
		CheckPickObject();
		CheckMirroredCube();
		CheckSmallScaleCube();

		std::cout << "PASS: screen ray, nearest pick, back-face culling, inactive and disabled objects, mirrored and small-scale meshes\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
