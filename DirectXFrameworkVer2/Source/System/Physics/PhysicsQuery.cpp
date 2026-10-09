#include "PhysicsQuery.h"
#include "Collider.h"
#include "Transform.h"

namespace
{
    /**
     * @brief 指定したオブジェクトが所有者自身またはその子孫か判定する
     * @param object 判定対象のGameObject
     * @param owner 除外対象のルートGameObject
     * @return owner配下にobjectが含まれる場合はtrue
     */
    bool IsOwnerOrDescendant(GameObject* object, GameObject* owner)
    {
        if (!object || !owner)
        {
            return false;
        }

        for (GameObject* current = object; current; current = current->GetParent())
        {
            if (current == owner)
            {
                return true;
            }
        }

        return false;
    }
}

/**
 * @brief 共通フィルターを適用したColliderを列挙し、個別の衝突判定へ渡す
 * @param filter Active、owner、LayerMaskなどの問い合わせ条件
 * @param visitor 列挙したColliderを処理する関数。falseで列挙を打ち切る
 */
void TraversePhysicsColliders(const PhysicsQueryFilter& filter, const PhysicsColliderVisitor& visitor)
{
    if (!visitor)
    {
        return;
    }

    Scene* scene = SceneManager::GetInstance().GetCurrentScene();
    if (!scene)
    {
        return;
    }

    // 各問い合わせが同じ除外規則を使えるよう、ここで対象GameObjectを絞り込む。
    for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
    {
        // 無効なObjectや自己階層を判定対象に含めると、移動元自身との衝突が発生する。
        if (!object || !object->GetActive() ||
            object == filter.ignoredObject ||
            IsOwnerOrDescendant(object, filter.ignoredRoot))
        {
            continue;
        }

        // レイヤーごとの衝突対象を一括で絞り込めるよう、GameObjectのレイヤーをビットへ変換する。
        const LayerMask objectLayer = 1u << static_cast<uint32_t>(object->GetLayer());
        // 指定レイヤー外のObjectはColliderを調べずに次へ進む。
        if ((filter.layerMask & objectLayer) == 0)
        {
            continue;
        }

        Transform* transform = object->GetComponent<Transform>();
        // ワールド姿勢を取得できないObjectは形状判定を行えない。
        if (!transform)
        {
            continue;
        }

        // 1つのGameObjectに複数Colliderがある場合も、各問い合わせへ個別に通知する。
        for (const auto& component : object->components)
        {
            Collider* collider = dynamic_cast<Collider*>(component.get());
            // Collider以外のComponentと無効化されたColliderは物理問い合わせから除外する。
            if (!collider || !collider->GetEnable())
            {
                continue;
            }

            // 判定側が最初の衝突を確定した場合は、不要なシーン走査を続けない。
            if (!visitor(collider, object, transform))
            {
                return;
            }
        }
    }
}
