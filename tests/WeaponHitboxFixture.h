#pragma once
#include "BoxCollider.h"
#include "Enemy/WeaponHitbox.h"
#include "GameObject.h"
#include "Transform.h"
#include <fstream>
#include <stdexcept>

/** @brief 配布シーンのボーン・位置・箱の設定でテスト用の判定を取り付ける */
inline WeaponHitbox* AttachTestBlade(GameObject& enemy, GameObject& child)
{
	static const auto settings = [] {
		const auto scene = nlohmann::json::parse(std::ifstream("Json/AlphaScene.json"));
		for (const auto& object : scene.at("Objects"))
			if (object.at("Name") == "CleaverHitbox") return object.at("Components");
		throw std::runtime_error("CleaverHitbox missing");
	}();
	auto* transform = child.GetTransform();
	auto* box = child.AddComponent<BoxCollider>();
	auto* weapon = child.AddComponent<WeaponHitbox>();
	for (const auto& component : settings)
	{
		if (component.at("Type") == "Transform") transform->LoadComponent(component);
		if (component.at("Type") == "WeaponHitbox") weapon->LoadComponent(component);
		if (component.at("Type") == "BoxCollider")
		{
			box->LoadComponent(component);
			box->SetEnabled(component.at("Enable").get<bool>());
		}
	}
	transform->SetParent(enemy.GetTransform(), false);
	return weapon;
}
