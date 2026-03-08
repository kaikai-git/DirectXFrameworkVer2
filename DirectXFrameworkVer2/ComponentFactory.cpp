#include "ComponentFactory.h"
#include "Transform.h"
#include "SpriteRenderer.h"
#include "GameObject.h"

// 1. 管理用のマップを定義（Debuggerクラスのメンバや静的変数として持つ）
// key: 表示名, value: 「GameObjectにそのコンポーネントを追加する」関数
 std::map<std::string, std::function<void(GameObject*)>> ComponentFactory::componentFactories = 
{
    { "Transform",   [](GameObject* g) { g->AddComponent<Transform>(); } },
    { "SpriteRenderer",   [](GameObject* g) { g->AddComponent<SpriteRenderer>(); } },
    // 新しいコンポーネントを作ったらここに行を追加するだけ！
};