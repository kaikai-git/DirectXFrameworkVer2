#include "ComponentFactory.h"
#include "Renderer.h"
#include "Asset/AssetRegistry.h"
#include "UI/Image.h"
#include "SpriteRenderer.h"
#include "TestSupport.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

class PayloadComponent : public Component
{
    DECLARE_COMPONENT(PayloadComponent)
public:
    explicit PayloadComponent(GameObject* owner) : Component(owner, 100) {}
    int mValue = 42;
    nlohmann::json SaveComponent() override { return { { "Value", mValue } }; }
    void LoadComponent(const nlohmann::json& data) override { mValue = data.at("Value"); }
};

class EmptyComponent : public Component
{
    DECLARE_COMPONENT(EmptyComponent)
public:
    explicit EmptyComponent(GameObject* owner) : Component(owner, 100) {}
};

/**
 * @brief 保存処理に型名を書かないComponentを含め、実際の生成・保存・復元経路を検証する
 * @return すべての検証に成功した場合は0、それ以外は1
 */
int main()
{
    try
    {
        Require(ComponentFactory::GetRegisteredTypeNames().empty(), "Unexpected automatic registration");
        ComponentFactory::RegisterComponents();
        const std::vector<std::string> names = ComponentFactory::GetRegisteredTypeNames();
        ComponentFactory::RegisterComponents();
        Require(names == ComponentFactory::GetRegisteredTypeNames(), "Duplicate registration");
        REGISTER_COMPONENT(PayloadComponent)
        REGISTER_COMPONENT(EmptyComponent)

        {
            GameObject source;
            PayloadComponent* payload = source.AddComponent<PayloadComponent>();
            payload->mValue = 123;
            payload->SetEnabled(false);
            source.AddComponent<EmptyComponent>();
            const nlohmann::json saved = nlohmann::json::parse(source.SaveGameObject().dump());
            GameObject loaded;
            loaded.LoadGameObject(saved);
            PayloadComponent* restored = loaded.GetComponent<PayloadComponent>();
            Require(restored && restored->mValue == 123 && !restored->IsEnabled(), "Payload roundtrip");
            Require(loaded.GetComponent<EmptyComponent>() != nullptr, "Empty component roundtrip");
            Require(saved == loaded.SaveGameObject(), "Common metadata roundtrip");
            Require(!ComponentFactory::CreateComponent("UnknownComponent", &loaded), "Unknown type");
            Require(!ComponentFactory::CreateComponent("Transform", nullptr), "Null owner");
            Require(!ComponentFactory::CreateComponent("RectTransform", &loaded), "Wrong object space");
        }

        // Image等のコンストラクタがGPUリソースを作るため、描画せずに共通デバイスだけを用意する。
        Require(SUCCEEDED(Renderer::InitDevice()), "DirectX device initialization");
        AssetRegistry::GetInstance().Init();
        for (const std::string& name : names)
        {
            std::cout << "Testing " << name << std::endl;
            const GameObjectSpace space = name == "RectTransform" || name == "Image" || name == "UIText" || name == "Button"
                ? GameObjectSpace::UI : GameObjectSpace::World;
            GameObject source(space);
            Component* component = ComponentFactory::CreateComponent(name, &source);
            Require(component && name == component->GetTypeName(), "Factory type mismatch: " + name);
            // 未指定テクスチャの読込は既存実装が許容しないため、有効な画像で保存経路を検証する。
            if (Image* image = dynamic_cast<Image*>(component)) image->SetImage("default");
            if (SpriteRenderer* sprite = dynamic_cast<SpriteRenderer*>(component)) sprite->SetSprite("default");
            component->SetEnabled(false);
            const nlohmann::json saved = nlohmann::json::parse(source.SaveGameObject().dump());
            GameObject loaded(space);
            loaded.LoadGameObject(saved);
            const nlohmann::json restored = loaded.SaveGameObject();
            Require(saved["Components"].size() == restored["Components"].size(), "Component count: " + name);
            const auto it = std::find_if(restored["Components"].begin(), restored["Components"].end(),
                [&](const nlohmann::json& data) { return data.at("Type") == name; });
            Require(it != restored["Components"].end() && !it->at("Enable").template get<bool>(), "Restore failed: " + name);
        }

        // 旧形式にEnableがない場合も、生成時の既定値を維持して復元できることを確認する。
        GameObject legacy;
        legacy.LoadGameObject({ { "Components", nlohmann::json::array({ { { "Type", "EmptyComponent" } } }) } });
        Require(legacy.GetComponent<EmptyComponent>() && legacy.GetComponent<EmptyComponent>()->IsEnabled(), "Legacy defaults");

        // 既存シーンを読み取り専用で扱い、保存済みの型名と有効状態が欠落しないことを検証する。
        std::ifstream sceneFile("Json/TitleScene.json");
        Require(sceneFile.good(), "TitleScene fixture not found");
        const nlohmann::json scene = nlohmann::json::parse(sceneFile);
        size_t missingLegacyTypes = 0;
        for (const nlohmann::json& object : scene.at("Objects"))
        {
            GameObject loaded(static_cast<GameObjectSpace>(object.value("Space", 0)));
            loaded.LoadGameObject(object);
            const nlohmann::json restored = loaded.SaveGameObject();
            const std::ptrdiff_t knownCount = std::count_if(object.at("Components").begin(), object.at("Components").end(),
                [](const nlohmann::json& data) { return !data.value("Type", std::string()).empty(); });
            Require(knownCount == restored.at("Components").size(), "TitleScene component count");
            for (const nlohmann::json& original : object.at("Components"))
            {
                // 過去に型名を保存しなかったデータは種類を特定できないため、復元対象に含めない。
                if (original.value("Type", std::string()).empty())
                {
                    ++missingLegacyTypes;
                    continue;
                }
                const auto it = std::find_if(restored["Components"].begin(), restored["Components"].end(),
                    [&](const nlohmann::json& data) { return data.at("Type") == original.at("Type"); });
                Require(it != restored["Components"].end(), "TitleScene type missing");
                Require(it->at("Enable") == original.value("Enable", true), "TitleScene enable mismatch");
            }
        }
        std::cout << "Legacy entries already missing Type: " << missingLegacyTypes << std::endl;
        std::cout << "PASS: " << names.size() << " registered types, payload/empty roundtrips, legacy defaults, factory guards, TitleScene" << std::endl;
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << std::endl;
        return 1;
    }
}
