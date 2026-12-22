#include "KinematicMover.h"
#include "MathUtility.h"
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
    const CapsuleCollider* movingCapsule = dynamic_cast<const CapsuleCollider*>(&collider);
    if (!movingCapsule) return result;
    result.isSupported = true;

    // 無効Colliderは衝突対象から外れているため、問い合わせを省略して要求移動を反映する。
    if (!collider.IsEnabled())
    {
        result.position += requestedMove;
        result.actualMove = requestedMove;
        return result;
    }

    // 省略時も移動元自身をSweepの対象に含めない。
    if (!owner) owner = collider.GetOwner();

    // 負の値を許すと衝突面へ食い込むため、隙間として使える範囲に制限する。
    skinWidth = (std::max)(skinWidth, 0.0f);

    Vector3 resolvedPosition = startWorld.Translation();    //衝突処理を考慮しながら更新していく、現在の仮想的な位置

    ResolveInitialPenetration(*movingCapsule, startWorld, owner, layerMask,
        skinWidth, resolvedPosition, result);
    ResolveSweepAndSlide(*movingCapsule, startWorld, requestedMove, owner, layerMask,
        skinWidth, resolvedPosition, result);

    result.position = resolvedPosition;
    // 初期めり込みの押し出しも含め、開始位置からの変位を実移動量として返す。
    result.actualMove = resolvedPosition - startWorld.Translation();

    DrawMoveDebug(result);
    return result;
}

/**
 * @brief 最も深い重なりを選び直しながら、初期めり込みを隙間分だけ外側へ押し出す
 * @param movingCapsule 移動対象のカプセル
 * @param startWorld 回転とスケールを引き継ぐ移動開始時のワールド行列
 * @param owner 自己衝突判定から除外するGameObject
 * @param layerMask 衝突判定対象のレイヤー
 * @param skinWidth 押し出し後の再接触を防ぐための非負の隙間
 * @param resolvedPosition めり込み補正を反映する仮想位置
 * @param result 衝突情報と補正回数を記録する移動結果
 */
void KinematicMover::ResolveInitialPenetration(
    const CapsuleCollider& movingCapsule, const Matrix& startWorld,
    GameObject* owner, LayerMask layerMask, float skinWidth,
    Vector3& resolvedPosition, Physics::MoveResult& result)
{
    // 実際のTransformを変更せず、開始姿勢の回転とスケールを使って衝突判定する。
    Matrix virtualWorld = startWorld;

    int penetrationIteration = 0;                           //めり込み補正を何回行ったか

    // 現在位置のめり込みを解消する。押し出しで別の面へ重なる場合があるため、補正後の位置で反復する。
    while (penetrationIteration < MaxPenetrationIterations)
    {
        Physics::PenetrationHit deepestHit{};
        virtualWorld.Translation(resolvedPosition);
        PhysicsQueryFilter queryFilter;
        queryFilter.ignoredRoot = owner;    
        queryFilter.layerMask = layerMask;

        PhysicsColliderVisitor penetrationVisitor = [&](Collider* targetCollider, GameObject*, Transform* targetTransform)
        {
            // 仮想位置のCapsuleColliderと相手Colliderの重なりから、押し出しに必要な深さを調べる。
            const Physics::PenetrationHit hit = Physics::ComputePenetration(movingCapsule, virtualWorld,
                *targetCollider, targetTransform->GetWorldMatrix());
            // 浅い重なりや方向が定まらない補正を除外し、丸め誤差による不安定な押し出しを防ぐ。
            if (!hit.isOverlapping || hit.depth <= MathUtility::ZeroEpsilon ||
                hit.direction.LengthSquared() <= MathUtility::ZeroEpsilon) return true;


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
}

/**
 * @brief 残りの水平移動をSweepし、壁への進入成分を除去しながら角までの移動を解決する
 * @param movingCapsule 移動対象のカプセル
 * @param startWorld 回転とスケールを引き継ぐ移動開始時のワールド行列
 * @param requestedMove 水平成分を移動解決に使用する要求移動量
 * @param owner 自己衝突判定から除外するGameObject
 * @param layerMask 衝突判定対象のレイヤー
 * @param skinWidth 衝突面の手前に確保する非負の隙間
 * @param resolvedPosition 初期めり込み補正後の位置を受け取り、移動結果を反映する仮想位置
 * @param result 衝突情報とSweep回数を記録する移動結果
 */
void KinematicMover::ResolveSweepAndSlide(
    const CapsuleCollider& movingCapsule, const Matrix& startWorld,
    const Vector3& requestedMove, GameObject* owner, LayerMask layerMask, float skinWidth,
    Vector3& resolvedPosition, Physics::MoveResult& result)
{
    // 押し出し後も開始姿勢の回転とスケールを維持し、平行移動だけを仮想位置で置き換える。
    Matrix virtualWorld = startWorld;
    // このMoverは水平移動を担当するため、重力や接地処理のY成分は呼び出し側に残す。
    Vector3 remainingMove = requestedMove;  //まだ消化していない移動量
    remainingMove.y = 0.0f;
    Vector3 contactNormals[MaxSlideIterations]; //接触した壁の法線を覚えておく
    int contactCount = 0;                       //何個の壁法線を保存したか
    int slideIteration = 0;                     //何回のスライド補正を行ったか

    // 壁に沿った残り移動が別の壁に当たる場合も解決するため、移動量を更新しながら反復する。
    while (slideIteration < MaxSlideIterations)
    {
        const float distance = remainingMove.Length();
        // 極小の移動を再Sweepすると丸め誤差で反復が不安定になるため終了する。
        if (remainingMove.LengthSquared() <= MathUtility::ZeroEpsilon) break;
        virtualWorld.Translation(resolvedPosition);     //現在の仮想位置でCapsuleを作る

        //現在の仮想位置・回転・スケールを反映したワールド空間のCapsuleを作成
        const Physics::Capsule capsule = movingCapsule.GetWorldCapsule(virtualWorld);

        //Capsuleを remainingMove だけ動かしたら、その途中で何かに当たるか？を調差
        const Physics::SweepHit hit = Physics::CapsuleCast(capsule, remainingMove, owner, layerMask);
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

        // 床や天井など水平法線が定まらない面では、壁スライド方向を作れないため終了する。
        if (slideNormal.LengthSquared() <= MathUtility::ZeroEpsilon) break;

        // Dot値を壁への進入距離として扱えるよう、Y成分を除いた法線を単位長にそろえる。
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
            // 射影後の丸め誤差だけで角停止しないよう、わずかに負の値は進入とみなさない。
            if (remainingMove.Dot(contactNormals[normalIndex]) < -MathUtility::ZeroEpsilon)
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
}

/**
 * @brief デバッグ出力が有効な場合に、要求移動・補正移動・接触情報を描画しログへ出力する
 * @param result 最終位置と実移動量が確定した移動結果
 */
void KinematicMover::DrawMoveDebug(const Physics::MoveResult& result)
{
    if (!EnableMoveDebug) return;

    if (Debugger::GetInstance().mIsDebug && result.isHit)
    {
        const Vector3 debugStart = result.startPosition;
        DebugDraw::AddLine({ debugStart, debugStart + result.requestedMove,
            Vector3(1.0f, 1.0f, 0.0f) });
        DebugDraw::AddLine({ debugStart, result.position,
            Vector3(0.0f, 1.0f, 0.0f) });
        if (result.penetration.isOverlapping)
        {
            // 押し出し前の重なり量を比較できるよう、隙間を含めない補正方向と深さを描く。
            DebugDraw::AddLine({ debugStart,
                debugStart + result.penetration.direction * result.penetration.depth,
                Vector3(1.0f, 0.0f, 0.0f) });
        }
        if (result.sweep.isHit)
        {
            // 衝突地点から法線を描き、壁スライドで使用した面の向きを確認できるようにする。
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
            << (result.penetration.hitCollider
                ? result.penetration.hitCollider->GetOwner()->GetName() : "None");
        debugStream << " sweep=" << result.sweep.isHit
            << " distance=" << result.sweep.distance;
        appendVector(debugStream, "normal", result.sweep.normal);
        debugStream << " object="
            << (result.sweep.hitObject ? result.sweep.hitObject->GetName() : "None") << "\n";
        OutputDebugStringA(debugStream.str().c_str());
    }
}
