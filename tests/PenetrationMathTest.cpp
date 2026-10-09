#include "Physics/CollisionMath.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace DirectX::SimpleMath;

static void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

int main()
{
    try
    {
        DirectX::BoundingOrientedBox box({0,0,0}, {1,1,1}, {0,0,0,1});
        const Physics::Capsule upright{Vector3(0,-1,0), Vector3(0,1,0), 1};
        auto check = [&](Physics::Capsule capsule, auto query, float expected)
        {
            Vector3 direction;
            float depth;
            Require(query(capsule, direction, depth), "Missing overlap");
            Require(std::isfinite(depth) && depth > 0 && std::fabs(direction.Length()-1) < 0.0001f,
                "Invalid displacement");
            if (expected >= 0) Require(std::fabs(depth-expected) < 0.0001f, "Incorrect depth");
            auto moved = capsule;
            moved.bottom += direction * (depth + 0.0001f);
            moved.top += direction * (depth + 0.0001f);
            Vector3 nextDirection;
            float nextDepth;
            Require(!query(moved, nextDirection, nextDepth), "Correction did not separate");
            Require(nextDirection == Vector3::Zero && nextDepth == 0, "Stale outputs");
            moved = capsule;
            moved.bottom += direction * depth * 0.99f;
            moved.top += direction * depth * 0.99f;
            Require(query(moved, nextDirection, nextDepth), "Correction too large");
        };
        auto boxQuery = [&](const auto& capsule, auto& direction, float& depth)
        { return CollisionMath::CapsuleBoxPenetration(capsule, box, direction, depth); };
        auto capsuleQuery = [&](const auto& capsule, auto& direction, float& depth)
        { return CollisionMath::CapsuleCapsulePenetration(capsule, upright, direction, depth); };
        check({Vector3(1.5f,-1,0),Vector3(1.5f,1,0),1}, boxQuery, 0.5f);
        check({Vector3(1.5f,-1,1.5f),Vector3(1.5f,1,1.5f),1}, boxQuery, 1-std::sqrt(0.5f));
        check(upright, boxQuery, 2);
        check({Vector3(-8,-8,0),Vector3(8,8,0),1}, boxQuery, 2);
        check({Vector3(0,0,0),Vector3(0,0,0),0.5f}, boxQuery, 1.5f);
        check({Vector3(1.5f,-1,0),Vector3(1.5f,1,0),1}, capsuleQuery, 0.5f);
        check(upright, capsuleQuery, 2);
        check({Vector3(-1,0,0),Vector3(1,0,0),1}, capsuleQuery, 2);
        check({Vector3::Zero,Vector3::Zero,1}, capsuleQuery, 2);
        const auto sphereQuery = [](const auto& capsule, auto& direction, float& depth)
        { return CollisionMath::CapsuleCapsulePenetration(capsule,
            {Vector3::Zero,Vector3::Zero,1}, direction, depth); };
        check({Vector3::Zero,Vector3::Zero,1}, sphereQuery, 2);
        Vector3 normal(1,1,1);
        float depth = 123;
        Require(!boxQuery(Physics::Capsule{Vector3(2,-1,0),Vector3(2,1,0),1}, normal, depth), "Touching is not penetration");
        Require(normal == Vector3::Zero && depth == 0, "Touch outputs");
        Require(!boxQuery(Physics::Capsule{Vector3(10,-1,0),Vector3(10,1,0),1}, normal, depth), "Separated boxes");
        // 回転・拡縮後もワールド空間の補正量で分離できることを確認する。
        const Matrix world = Matrix::CreateScale(2) * Matrix::CreateRotationY(0.7f) * Matrix::CreateTranslation(5,3,2);
        box.Transform(box, world);
        check({Vector3::Transform(Vector3(1.5f,-1,0), world),
            Vector3::Transform(Vector3(1.5f,1,0), world),2}, boxQuery, 1);
        std::cout << "PASS: capsule/box and capsule/capsule separation, containment, crossing, coincident spheres, touching, rotation and scale\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
