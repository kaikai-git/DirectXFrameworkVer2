#pragma once
#include <vector>
#include <string>
#include <memory>
#include "Renderer.h"
#include "Component.h"
#include "SceneManager.h"
#include "Layer.h"
#include "Tag.h"
#include <iostream>
#include <nlohmann/json.hpp>


class GameObject
{
private:
    GameObject* mParent = nullptr;                                      //親オブジェクト
    std::vector<GameObject*> children;      //子オブジェクトリスト
    std::string uuid;   //一意なID
    bool isStarted = false; //Startが実施されたか
    bool isDead = false;    //削除フラグ
protected:
    Layer layer = Layer::GAME_OBJECT;
    Tag tag = Tag::DEFAULT;

    bool mSelfActive = true;
    std::string gameObjName = "DefaultName";
public:
    GameObject();                                     
    std::string GetUUID() const { return uuid; }

    std::vector<std::unique_ptr<Component>> components;

     //コンポーネント追加
                        //Argsで任意の引数の型...で可変長の引数になる
     template<typename T,typename...Args>
                    //Args&&でフォワーディング転送：左辺値か右辺値い関わらずTのコンストラクタに渡せる
     T* AddComponent(Args&&...args)
     {
         //TがComponentを継承しているか検証
         static_assert(std::is_base_of<Component, T>::value, "T must be a Component");
        //                                     forwardによって右辺値と左辺値を区別してコンストラクタに渡せる（右辺値の場合コピーが発生しない）  args...は可変長引数の束を展開したもの
         std::unique_ptr<T>comp(new T(this, std::forward <Args>(args)...));   //make_uniqueしたいが外部関数のためComponentをmake_uniqueできないのでnewで生成

         T* compPtr = comp.get();

         std::cout << "追加先オブジェクト" << gameObjName << std::endl;

         int myOrder = compPtr->GetUpdateOrder();
         auto iter = components.begin();
         for (; iter != components.end(); ++iter)
         {
             //自分より大きい更新順があれば処理抜ける
             if (myOrder < (*iter)->GetUpdateOrder())
             {
                 break;
             }
         }

         components.insert(iter, std::move(comp));
         
         //動的なコンポーネント生成時の処理（起動してるオブジェクトはStartとAwake通らないため
         if (isStarted)
         {
             compPtr->Awake();   // 自己初期化
             compPtr->Start();   // 他コンポーネントとの連携
         }

         return compPtr;
     }


     void RemoveComponent(std::unique_ptr<Component> component);

    template<typename T> T* GetComponent()
    {
        static_assert(std::is_base_of<Component, T>::value, "T must be a Component");

        for (const auto& comp : components)
        {
            if (T* t = dynamic_cast<T*>(comp.get()))
            {
                return t;
            }
        }
        return nullptr;
    }

    //ゲームオブジェクト生成
    template<typename T>static T* Instantiate()
    {
        static_assert(std::is_base_of<GameObject, T>::value, "T must be a GameObject");

        auto gameObj = std::unique_ptr<T>(new T());
        T* ptr = gameObj.get();
        //シーンの待機リストに追加
        SceneManager::GetInstance().GetCurrentScene()->Instantiate(std::move(gameObj));

        return  ptr;
    }


    //ゲームオブジェクト生成 GUI用
    static GameObject* Instantiate(std::string _gameObjName)
    {
        auto gameObj = std::make_unique<GameObject>();
        GameObject* ptr = gameObj.get();
        if(_gameObjName != "")ptr->gameObjName = _gameObjName;  //空文字なら名前を指定しない(obj名defaultにする)
        //シーンの待機リストに追加
        SceneManager::GetInstance().GetCurrentScene()->Instantiate(std::move(gameObj));

        return  ptr;
    }

    bool GetActive()const;
    void SetActive(bool _isActive) { mSelfActive = _isActive; }
    std::string GetName()const { return gameObjName; }


    void Awake();               //自分自身の準備
    void AwakeComponents();

    void Start();               //相手との接続
    void StartComponents();

    void Update(float deltaTime);
    void UpdateComponents(float deltaTime);

    void Draw(Renderer* renderer);
    void DrawComponents(Renderer* renderer);

    void Destroy();
    bool GetIsDestroy()const { return isDead; }
    bool GetIsStarted()const { return isStarted; }

    //ImGUIデバッグ用
    void DebugGameObject();
    //レイヤー
    Layer GetLayer()const { return layer; }
    void SetLayer(Layer layer);

    //セーブとロード
    nlohmann::json SaveGameObject();
    void LoadGameObject(const nlohmann::json& inJson);

    //親子関連
    GameObject* GetParent() const { return mParent; }
    const std::vector<GameObject*>& GetChildren() const { return children; }
};

