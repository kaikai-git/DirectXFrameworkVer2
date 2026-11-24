#pragma once

class GameObject;


//プレイヤーが調査できるオブジェクトに付けるインターフェース 長押し専用
class IHoldInteracted
{
public:
    virtual ~IHoldInteracted() = default;

    virtual void OnInteractStart(GameObject* interactor) = 0;
    virtual void OnInteracting(GameObject* interactor) = 0;
    virtual void OnInteractEnd(GameObject* interactor) = 0;
};
