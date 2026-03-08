#include "ComponentFactory.h"
#include "Transform.h"
#include "SpriteRenderer.h"
#include "MeshRenderer.h"
#include "GameObject.h"

 std::map<std::string, std::function<void(GameObject*)>> ComponentFactory::componentFactories = 
{
    { "Transform",   [](GameObject* g) { g->AddComponent<Transform>(); } },
    { "SpriteRenderer",   [](GameObject* g) { g->AddComponent<SpriteRenderer>(); } },
    { "MeshRenderer",   [](GameObject* g) { g->AddComponent<MeshRenderer>(); } },
 };