#pragma once
#include "GameObject.h"
#include <functional>
class Collider;
class Transform;

/**
 * @brief シーン内Colliderの問い合わせに共通する除外条件とレイヤー条件
 */
struct PhysicsQueryFilter
{
 GameObject* ignoredRoot = nullptr;
 GameObject* ignoredObject = nullptr;
 LayerMask layerMask = AllLayerMask;
 const GameObject* ignoredSecondRoot = nullptr; // 音源と聴取者など、線分の両端の階層を除く
};

//PhysicsでColliderを順番に見て回るときに実行する関数型
using PhysicsColliderVisitor = std::function<bool(Collider*, GameObject*, Transform*)>;

/**
 * @brief 現在のシーンから問い合わせ対象となる有効なColliderを順番に通知する
 * @param filter 自己衝突、個別除外、レイヤーを指定する条件
 * @param visitor Colliderごとの判定処理。falseを返すと探索を終了する
 */
void TraversePhysicsColliders(const PhysicsQueryFilter& filter, const PhysicsColliderVisitor& visitor);
