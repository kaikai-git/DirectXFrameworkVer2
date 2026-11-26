#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "MeshCollider.h"
#include "MeshRenderer.h"
#include "Renderer.h"
#include "TestSupport.h"
#include "Transform.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

using DirectX::SimpleMath::Vector3;

namespace
{
    // 押し出し深さは、距離の2乗の平方根を取ってから半径との差を求めるため、最後の桁の誤差を許す。
    constexpr float DepthTolerance = 0.0001f;

    /**
     * @brief 一辺2の立方体（上面がy=1）のモデルを持つMeshColliderを、指定した拡大率で用意する
     * @param floor モデルと当たり判定を付けるGameObject
     * @param scale 立方体の拡大率。上面の高さはこの値になる
     * @return 当たり判定を組み立て終えたMeshCollider
     */
    MeshCollider* CreateCubeCollider(GameObject& floor, float scale)
    {
        floor.GetTransform()->SetLocalScale(scale, scale, scale);
        floor.AddComponent<MeshRenderer>()->SetModel("ParticleTestFloor", "ParticleTestFloor");
        Require(floor.GetComponent<MeshRenderer>()->GetStaticMesh() != nullptr, "The cube model must load");
        auto* collider = floor.AddComponent<MeshCollider>();
        // MeshColliderは同じGameObjectのMeshRendererから三角形を集めるため、Edit開始時の処理で組み立てる。
        collider->StartEditor();
        return collider;
    }

    /**
     * @brief 立方体の真上に立てたカプセルの押し出し深さが、半径と上面までの距離の差になることを確かめる
     * @param collider 判定するMeshCollider
     * @param bottomY カプセルの中心線の下端の高さ
     * @param radius カプセルの半径
     * @param expectedDepth 期待する押し出し深さ（ワールド単位）
     * @param label 失敗したときに表示する名前
     */
    void CheckDepth(const MeshCollider& collider, float bottomY, float radius, float expectedDepth, const std::string& label)
    {
        const Vector3 bottom(0.0f, bottomY, 0.0f);
        const Vector3 top(0.0f, bottomY + 2.0f, 0.0f);
        Vector3 normal;
        Vector3 position;
        float depth = 0.0f;
        Require(collider.IntersectsCapsule(bottom, top, radius, &normal, &position, &depth), label + ": the capsule must overlap the cube");
        Require(std::fabs(depth - expectedDepth) < DepthTolerance,
            label + ": depth must be radius minus distance (expected " + std::to_string(expectedDepth) + ", got " + std::to_string(depth) + ")");
        // 上面から離れる向きへ押し出すので、法線は真上を向く。
        Require(normal.y > 0.999f, label + ": the normal must point up from the top face");

        // 深さぶん押し出せば重なりが解消し、少し足りなければまだ重なっている。
        // めり込み解消でこの値をそのまま移動量に使うため、多すぎても少なすぎても壁や床の手前で止まれない。
        const Vector3 separated = normal * (depth + DepthTolerance);
        Require(!collider.IntersectsCapsule(bottom + separated, top + separated, radius, nullptr, nullptr, nullptr),
            label + ": moving by the depth must separate the capsule");
        const Vector3 almost = normal * (depth * 0.99f);
        Require(collider.IntersectsCapsule(bottom + almost, top + almost, radius, nullptr, nullptr, nullptr),
            label + ": moving less than the depth must keep the overlap");
    }
}

int main()
{
    try
    {
        const auto projectDir = std::filesystem::current_path();
        Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
        Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
        ComponentFactory::RegisterComponents();
        AssetRegistry::GetInstance().Init(projectDir / "assets");

        {
            GameObject floor;
            const MeshCollider* collider = CreateCubeCollider(floor, 1.0f);
            // 上面まで0.5（1より短い距離）。距離の2乗0.25を距離として引くと、深さを0.75と多く見積もってしまう。
            CheckDepth(*collider, 1.5f, 1.0f, 0.5f, "Short distance");
            // 上面まで2（1より長い距離）。距離の2乗4を引くと深さが負になり、重なっているのに0として扱われてしまう。
            CheckDepth(*collider, 3.0f, 3.0f, 1.0f, "Long distance");
        }
        {
            GameObject floor;
            const MeshCollider* collider = CreateCubeCollider(floor, 2.0f);
            // 2倍の立方体の上面はy=2。ワールドで1離れていても、Meshのローカル空間では0.5になる。
            // ローカルの距離に拡大率を掛けてワールドへ戻してから、半径との差を求めることを確かめる。
            CheckDepth(*collider, 3.0f, 1.5f, 0.5f, "Scaled mesh");
        }

        std::cout << "PASS: capsule depth against MeshCollider for short, long and scaled distances\n";
        std::cout.flush();
        std::_Exit(0);
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << std::endl;
        std::_Exit(1);
    }
}
