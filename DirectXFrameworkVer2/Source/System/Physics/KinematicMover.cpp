#include "KinematicMover.h"
#include "Collider.h"
#include "CapsuleCollider.h"
#include "Transform.h"
#include "PhysicsQuery.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <iomanip>
#include <sstream>
using namespace DirectX::SimpleMath;

/**
 * @brief Colliderを仮想的に移動させ、めり込み補正と壁スライドを含む最終位置を返す
 * @param collider 移動対象のCollider
 * @param startWorld 移動開始時のワールド行列
 * @param requestedMove 要求された移動量
 * @param owner 自己衝突判定から除外するGameObject
 * @param layerMask 衝突判定対象のレイヤー
 * @param skinWidth 衝突面との間に確保する隙間
 * @return 衝突解決後の位置と移動量
 */
Physics::MoveResult KinematicMover::Move(
    const Collider& collider,
    const DirectX::SimpleMath::Matrix& startWorld,
    const DirectX::SimpleMath::Vector3& requestedMove,
    GameObject* owner, LayerMask layerMask, float skinWidth)
{
    //結果を初期化
    Physics::MoveResult result{};
    result.startPosition = startWorld.Translation();
    result.requestedMove = requestedMove;
    result.position = startWorld.Translation();

    // 現在の移動解決はCapsule用のため、未対応形状は位置を変更せず呼び出し側へ返す。
    const auto* movingCapsule = dynamic_cast<const CapsuleCollider*>(&collider);
    if (!movingCapsule) return result;
    result.isSupported = true;

    // 無効Colliderは衝突対象から外れているため、問い合わせを省略して要求移動を反映する。
    if (!collider.GetEnable())
    {
        result.position += requestedMove;
        result.actualMove = requestedMove;
        return result;
    

    // 省略時も移動元自身をSweepの対象に含めない。
    if (!owner) owner = collider.GetOwner();
    constexpr int MaxPenetrationIterations = 4; //めり込み補正を行う最大回数
    constexpr int MaxSlideIterations = 4;       //壁への衝突、スライドを繰り返す最大回数
    constexpr float MinMoveSquared = 1.0e-10f;  //この移動量や方向ベクトルは、ほぼ0とみなしていいかを判定するための閾値

    // 負の値を許すと衝突面へ食い込むため、隙間として使える範囲に制限する。
    skinWidth = (std::max)(skinWidth, 0.0f);

    Vector3 resolvedPosition = startWorld.Translation();    //衝突処理を考慮しながら更新していく、現在の仮想的なプレイヤー位置
    Matrix virtualWorld = startWorld;                       //衝突判定専用の仮想的なWorldMatrix
    constexpr float PenetrationEpsilon = 0.0001f;           //どれくらいのめり込みまでなら誤差として無視するか

    int penetrationIteration = 0;                           //めり込み補正を何回行ったか

    //プレイヤーが現在位置ですでに壁やオブジェクトへめり込んでいた場合、そのめり込みを解消する
    while (penetrationIteration < MaxPenetrationIterations)
    {
        Physics::PenetrationHit deepestHit{};
        virtualWorld.Translation(resolvedPosition);
        PhysicsQueryFilter queryFilter;
        queryFilter.ignoredRoot = owner;    
        queryFilter.layerMask = layerMask;

        PhysicsColliderVisitor penetrationVisitor = [&](Collider* targetCollider, GameObject*, Transform* targetTransform)
        {
                //プレイヤーのCapsuleColliderと、相手Colliderが現在めり込んでいるか
            const auto hit = Physics::ComputePenetration(*movingCapsule, virtualWorld,
                *targetCollider, targetTransform->GetWorldMatrix());
            //補正する必要が無い場合
            if (!hit.isOverlapping || hit.depth <= PenetrationEpsilon ||
                hit.direction.LengthSquared() <= MinMoveSquared) return true;


            // 同じ姿勢で複数Colliderに重なっている場合は、順番に全てを押すと
            // 面の選択がシーン登録順に依存するため、最も深い重なりだけを解消する。
            if (!deepestHit.isOverlapping || hit.depth > deepestHit.depth)
            {
                deepestHit = hit;
            }
            return true;
        };
        TraversePhysicsColliders(queryFilter, penetrationVisitor);

        // 重なりが残っていなければ、補正ループを続ける理由がない。
        if (!deepestHit.isOverlapping) break;

        result.penetration = deepestHit;
        result.penetrationIterations = penetrationIteration + 1;

        //実際の押し出し処理
        // 接触面上に置くと丸め誤差で再び重なるため、必要深さに隙間を加えて外側へ出す。
        resolvedPosition += deepestHit.direction * (deepestHit.depth + skinWidth);
        result.isHit = true;
        ++penetrationIteration;
    }


    // このMoverは水平移動を担当するため、重力や接地処理のY成分は呼び出し側に残す。
    Vector3 remainingMove = requestedMove;  //まだ消化していない移動量
    remainingMove.y = 0.0f;
    Vector3 contactNormals[MaxSlideIterations]; //接触した壁の法線を覚えておく
    int contactCount = 0;                       //何個の壁法線を保存したか
	int slideIteration = 0;                     //何回のスライド補正を行ったか

    while (slideIteration < MaxSlideIterations)
    {
        const float distance = remainingMove.Length();
        // 極小の移動を再Sweepすると丸め誤差で反復が不安定になるため終了する。
        if (remainingMove.LengthSquared() <= MinMoveSquared) break;
        virtualWorld.Translation(resolvedPosition);     //現在の仮想位置でCapsuleを作る

        //現在の仮想位置・回転・スケールを反映したワールド空間のCapsuleを作成
        const auto capsule = movingCapsule->GetWorldCapsule(virtualWorld);

        //Capsuleを remainingMove だけ動かしたら、その途中で何かに当たるか？を調差
        const auto hit = Physics::CapsuleCast(capsule, remainingMove, owner, layerMask);
        if (!hit.isHit)
        {
            // 経路上に障害物がない場合は、残りの要求量をそのまま適用できる。
            resolvedPosition += remainingMove;
            break;
        }

        //当った場合結果を保持
        result.isHit = true;
        result.sweep = hit;
        result.sweepIterations = slideIteration + 1;

        // 衝突面まで完全に進むと丸め誤差で再びめり込むため、隙間分だけ手前で止める。
        const float allowedDistance = std::clamp(hit.distance - skinWidth, 0.0f, distance);

        // 衝突までに進める割合を残り移動量へ適用し、移動方向を保ったまま、進める分だけ進む。
        const Vector3 advance = remainingMove * (allowedDistance / distance);
        resolvedPosition += advance;
        remainingMove -= advance;

        // 水平成分だけを使い、壁への接触で意図しない上下移動が発生しないようにする。
        Vector3 slideNormal(hit.normal.x, 0.0f, hit.normal.z);

        //水平方向の法線がなければ終了
        if (slideNormal.LengthSquared() <= MinMoveSquared) break;

        slideNormal.Normalize();
        const float intoSurface = remainingMove.Dot(slideNormal);   //残り移動量が壁へどれだけ向かっているか壁スライド用
        // 壁から離れる方向へ移動している場合は、これ以上スライド補正を行わない。
        if (intoSurface >= 0.0f) break;
        // 壁へ食い込む方向の移動成分だけを除去し、壁に平行な移動成分を残してスライドさせる。
        remainingMove -= slideNormal * intoSurface;

        // 別の壁への射影で、既に接触した壁へ再び進む場合は角で停止する。
        int normalIndex = 0;
        while (normalIndex < contactCount)
        {
            if (remainingMove.Dot(contactNormals[normalIndex]) < -1.0e-6f)
            {
                // 既接触面へ再び進む場合は、2つの面が作る角から抜けないよう移動を止める。
                remainingMove = Vector3::Zero;
                break;
            }
            ++normalIndex;
        }
        contactNormals[contactCount] = slideNormal;
        contactCount++;

        ++slideIteration;   
    }
    result.position = resolvedPosition;
    result.actualMove = resolvedPosition - startWorld.Translation();

  /*  if (Debugger::GetInstance().isDebug && result.isHit)
    {
        const Vector3 debugStart = result.startPosition;
        DebugDraw::AddLine({ debugStart, debugStart + result.requestedMove,
            Vector3(1.0f, 1.0f, 0.0f) });
        DebugDraw::AddLine({ debugStart, result.position,
            Vector3(0.0f, 1.0f, 0.0f) });
        if (result.penetration.isOverlapping)
        {
            DebugDraw::AddLine({ debugStart,
                debugStart + result.penetration.direction * result.penetration.depth,
                Vector3(1.0f, 0.0f, 0.0f) });
        }
        if (result.sweep.isHit)
        {
            DebugDraw::AddLine({ result.sweep.position,
                result.sweep.position + result.sweep.normal,
                Vector3(0.0f, 0.5f, 1.0f) });
        }

        auto appendVector = [](std::ostringstream& stream, const char* label,
            const Vector3& value)
        {
            stream << label << "=(" << value.x << "," << value.y << "," << value.z << ") ";
        };
        std::ostringstream debugStream;
        debugStream << std::fixed << std::setprecision(5) << "KinematicMover::Move ";
        appendVector(debugStream, "requestedMove", result.requestedMove);
        appendVector(debugStream, "startPosition", result.startPosition);
        appendVector(debugStream, "resolvedPosition", result.position);
        appendVector(debugStream, "actualMove", result.actualMove);
        debugStream << "isHit=" << result.isHit
            << " penetration=" << result.penetration.isOverlapping
            << " depth=" << result.penetration.depth;
        appendVector(debugStream, "direction", result.penetration.direction);
        debugStream << " collider="
            << (result.penetration.hitCollider && result.penetration.hitCollider->GetOwner()
                ? result.penetration.hitCollider->GetOwner()->GetName() : "None");
        debugStream << " sweep=" << result.sweep.isHit
            << " distance=" << result.sweep.distance;
        appendVector(debugStream, "normal", result.sweep.normal);
        debugStream << " object="
            << (result.sweep.hitObject ? result.sweep.hitObject->GetName() : "None") << "\n";
        OutputDebugStringA(debugStream.str().c_str());
    }*/
    return result;
}
