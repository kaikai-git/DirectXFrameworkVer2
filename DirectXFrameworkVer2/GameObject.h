#pragma once
#include <vector>
#include <string>
#include "Renderer.h"

class GameObject
{

private:
    GameObject* mParent = nullptr;

protected:
    bool mSelfActive = true;
    std::string gameObjName = "DefaultName";
public:
    std::vector<class Component*> components;

     void AddComponent(class Component* component);
     void RemoveComponent(class Component* component);

    template<typename T> T* GetComponent()
    {
        static_assert(std::is_base_of<Component, T>::value, "T must be a Component");

        for (Component* comp : components)
        {
            if (T* t = dynamic_cast<T*>(comp))
            {
                return t;
            }
        }
        return nullptr;
    }

	void Instantiate();

    bool GetActive()const;
    void SetActive(bool _isActive) { mSelfActive = _isActive; }
    std::string GetName()const { return gameObjName; }

    void Draw(Renderer* renderer);
    void DrawComponents(Renderer* renderer);
};

