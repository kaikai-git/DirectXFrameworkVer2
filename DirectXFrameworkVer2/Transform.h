#pragma once
#include "Component.h"
#include <SimpleMath.h>
using namespace DirectX::SimpleMath;

/// <summary>
/// 座標を扱うクラス
/// </summary>
class Transform :public Component
{
    Vector3 localPosition = Vector3(0.0f,0.0f,0.0f);     //ローカル座標
    Vector3 worldPosition = Vector3(0.0f, 0.0f, 0.0f);   //ワールド座標

    Quaternion localRotation = Quaternion::Identity;     //ローカル回転
    Quaternion worldRotation = Quaternion::Identity;     //ワールド回転

    Vector3 localScale = Vector3(1.0f, 1.0f, 1.0f);      //ローカルスケール
    Vector3 worldScale = Vector3(1.0f, 1.0f, 1.0f);      //ワールドスケール
    Matrix worldMatrix;     //ワールドでの行列
public:

    void Update(float deltaTime)override;

    Vector3 GetLocalPosition()const { return localPosition; }
    void SetLocalPosition(Vector3 pos);
    void SetLocalPosition(float x,float y,float z);

    Vector3 GetWorldPosition()const { return worldPosition; }
    void SetWorldPosition();
    void LoadComponent(nlohmann::json compJson)override;       //コンポーネント情報の読み込み
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    Transform(GameObject* owner, const int& updateOrder = 1);

    void SetLocalPosition();
    Matrix &GetWolrdMatrix(){ return worldMatrix; }
    void DebugComponent()override;
};

