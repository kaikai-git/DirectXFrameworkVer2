#pragma once
#include <functional>
#include <string>
#include <utility>
#include "DebugDrawSettings.h"
#include "../Property/PropertyRegistry.h"

// 描画関数はRendererをポインタで受け取るだけなので、d3d11を含むRenderer.hを全Componentへ広げないよう前方宣言にとどめる。
class Renderer;
class GameObject;
class Transform;
class RectTransform;

//保存名とFactoryの登録名を同じ型名から取得する。
#define DECLARE_COMPONENT(TYPE) \
public: \
    static constexpr const char* TypeName = #TYPE; \
    const char* GetTypeName() const override { return TypeName; } \
private:

//コンポーネントの基底抽象クラス
class Component
{
private:
	PropertyRegistry mProperties;

protected:
	Transform* mTransform = nullptr; //所有者のTransformへの非所有参照
	RectTransform* mRectTransform = nullptr; //所有者のRectTransformへの非所有参照

	GameObject* mOwner;
	int mUpdateOrder;// 更新順序小さいほど先に処理
	bool mIsEnabled = true;

	void RegisterFloatProperty(std::string key, std::string label, float& value, float speed = 0.1f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterFloat(std::move(key), std::move(label), value, speed, minimum, maximum, flags);
	}

	void RegisterBoolProperty(std::string key, std::string label, bool& value, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterBool(std::move(key), std::move(label), value, flags);
	}

	void RegisterStringProperty(std::string key, std::string label, std::string& value, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterString(std::move(key), std::move(label), value, flags);
	}

	/**
	 * @brief 所有するGameObject参照をInspector表示とUUID保存の対象にする
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param reference このComponentが所有する参照
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	void RegisterGameObjectProperty(std::string key, std::string label, GameObjectReference& reference, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterGameObjectProperty(std::move(key), std::move(label), reference, flags);
	}

	void RegisterVector3Property(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float speed = 0.01f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterVector3(std::move(key), std::move(label), value, speed, minimum, maximum, flags);
	}

	/**
	 * @brief InspectorまたはJSONの扱いが標準型と異なるPropertyを登録する
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 * @param drawDebug Inspector上で値を表示・編集する処理
	 * @param load JSONから値を読み込む処理
	 * @param save 値をJSONへ書き込む処理
	 */
	void RegisterCustomProperty(
		PropertyFlags flags,
		std::function<void()> drawDebug = {},
		std::function<void(const nlohmann::json&)> load = {},
		std::function<void(nlohmann::json&)> save = {})
	{
		mProperties.RegisterCustom(flags, std::move(drawDebug), std::move(load), std::move(save));
	}

	void RegisterColor3Property(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float minimum = 0.0f, float maximum = 1.0f, PropertyFlags flags = PropertyFlags::Default, bool saveAsArray = false)
	{
		mProperties.RegisterColor3(std::move(key), std::move(label), value, minimum, maximum, flags, saveAsArray);
	}

	void RegisterIntProperty(std::string key, std::string label, int& value, float speed = 1.0f, int minimum = 0, int maximum = 0, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterInt(std::move(key), std::move(label), value, speed, minimum, maximum, flags);
	}

	void RegisterVector2Property(std::string key, std::string label, DirectX::SimpleMath::Vector2& value, float speed = 0.1f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterVector2(std::move(key), std::move(label), value, speed, minimum, maximum, flags);
	}

	void RegisterColor4Property(std::string key, std::string label, DirectX::SimpleMath::Color& value, PropertyFlags flags = PropertyFlags::Default, bool saveAsObject = false)
	{
		mProperties.RegisterColor4(std::move(key), std::move(label), value, flags, saveAsObject);
	}

	/**
	 * @brief enumの設定をInspectorの選択肢とJSONの番号で扱うPropertyとして登録する
	 *
	 * 選択肢の名前はenumの定義から自動で作るため、名前の表は不要。
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value このComponentが所有するenumの値
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	template<typename Enum>
	void RegisterEnumProperty(std::string key, std::string label, Enum& value, PropertyFlags flags = PropertyFlags::Default)
	{
		mProperties.RegisterEnum(std::move(key), std::move(label), value, flags);
	}

public:
	// Propertyが登録元メンバを参照するため、コピーや移動による参照先の取り違えを防ぐ。
	Component(const Component&) = delete;
	Component& operator=(const Component&) = delete;
	Component(Component&&) = delete;
	Component& operator=(Component&&) = delete;

	Component(GameObject* owner, int updateOrder = 100);//（ コンポーネントの所有者、更新順序）

	GameObject* GetOwner()const { return mOwner; }

	bool IsEnabled()const { return mIsEnabled; }
	void SetEnabled(bool isEnabled) { mIsEnabled = isEnabled; }
	virtual const char* GetTypeName() const = 0;

	virtual ~Component();
	/** @brief Runtimeセッションの開始時、またはセッション中の追加時に初期化する */
	virtual void StartRuntime();
	/**
	 * @brief Play中だけゲーム処理を進める。経過時間が必要な処理はTime::GetDeltaTimeを使う
	 */
	virtual void UpdateRuntime();
	/**
	 * @brief Play中、シーン内の全GameObjectの通常更新が終わった後に呼ばれる
	 *
	 * カメラなど、別のGameObjectの更新結果を使う処理に使う。破棄予定のGameObjectはまだ解放されていない。
	 * この処理の中で、所有するGameObjectのComponentを追加・削除しないこと。
	 * @param deltaTime ゲーム全体と所有GameObjectの倍率を反映した経過秒数
	 */
	virtual void LateUpdateRuntime(float deltaTime) {}
	/** @brief ゲームの更新前に、時間倍率やゲーム内ポーズに依存しない処理を実行する */
	virtual void UpdateUnscaled();
	/** @brief Edit中に必要な初期化を行う */
	virtual void StartEditor();
	/**
	 * @brief Edit・Pause中に必要な表示・操作だけを更新し、ゲームの時間は進めない
	 * @param deltaTime 前フレームからの経過時間
	 */
	virtual void UpdateEditor(float deltaTime);
	/**
	 * @brief Edit・Pause中、シーン内の全GameObjectの編集用更新が終わった後に呼ばれる
	 *
	 * この処理の中で、所有するGameObjectのComponentを追加・削除しないこと。
	 * @param deltaTime Editでは前フレームからの経過秒数。Pauseでは0
	 */
	virtual void LateUpdateEditor(float deltaTime) {}
	virtual void Draw(Renderer* renderer);
	virtual void DrawUI(Renderer* renderer) {}
	/**
	 * @brief 不透明描画後・ポストプロセス前に、深度を読み取る半透明物体を描画する
	 *
	 * 深度は書き込まず両面を描く。合成方法は各Componentが設定・復元する。
	 * 加算以外の合成を使う場合、描画順への対応も呼び出し側で行う。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	virtual void DrawTransparent(Renderer* renderer) {}
	/**
	 * @brief ポストプロセス後に、ワールド空間へ置くUIを描画する
	 *
	 * ColorGradingなどの画面効果を受けず、深度テストも行わず常に手前に描かれるため、
	 * 物体に隠れる場合に描かないかどうかは、各Componentが描画前に判定する。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	virtual void DrawWorldUI(Renderer* renderer) {}
	virtual void DrawDebug(Renderer* renderer);
	/**
	 * @brief Update中とDrawDebug中に登録するデバッグ図形の表示カテゴリを返す
	 *
	 * GameObjectはこのカテゴリが描画中のビューで非表示ならDrawDebugを呼ばない。
	 * DebugDrawを経由せずGPUへ直接描画するComponentも、この判定で表示を切り替えられる。
	 * @return ビューごとの表示切り替えに使うカテゴリ。既定はOther
	 */
	virtual DebugDrawCategory GetDebugDrawCategory() const { return DebugDrawCategory::Other; }
	/** @brief Debug指定のPropertyだけを表示し、ReadOnly指定では編集を無効にする */
	virtual void DebugComponent();

	/** @brief Serialize指定のPropertyだけをJSONオブジェクトへ保存する @return Propertyを含むJSONオブジェクト */
	virtual nlohmann::json SaveComponent();	//非Propertyの追加データがあるComponentは必要に応じて拡張する
	/** @brief Serialize指定のPropertyだけをJSONから読み込む @param compJson Componentの設定データ */
	virtual void LoadComponent(const nlohmann::json& compJson);

	int GetUpdateOrder() const { return mUpdateOrder; }

	/** @return Inspector に表示する見出し。個別の表示名がなければコンポーネントの型名 */
	virtual const char* GetInspectorTitle() const { return GetTypeName(); }

};
