#pragma once
#include "GameObject.h"
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
/**
 * @brief ゲームオブジェクトのUUIDから対象のゲームオブジェクトを取得
 */
class GameObjectReference
{
private:
	std::string mUUID = "";

public:
	void Set(GameObject* gameObject);

	GameObject* Get() const;
	const std::string& GetUUID() const { return mUUID; }
	void SetUUID(const std::string& uuid);
	void Clear();

	/**
	 * @brief シーン内のGameObjectを選択する汎用GUIを表示
	 * @param label GUIに表示する項目名
	 * @param filter 候補に出すGameObjectを絞り込む条件。trueを返したものだけを一覧へ出す。空の場合は全てのGameObjectを出す
	 * @return 参照先が変更された場合true
	 */
	bool DebugGUI(const char* label, const std::function<bool(const GameObject*)>& filter = {});
};

/**
 * @brief GameObjectReferenceの一覧を持つコンポーネントが、保存・読み込み・Inspector表示で共通して使う関数群
 */
namespace GameObjectReferenceList
{
	/**
	 * @brief JSONのUUID配列から参照リストを読み込む
	 *
	 * キーが無い、または配列でない場合はreferencesを変更せず、現在の設定を残す。
	 * 文字列でない要素も空の参照として残すため、読み込んだリストの要素数と並びは配列と一致する。
	 * @param componentJson コンポーネントのJSON
	 * @param key 参照リストのキー
	 * @param references 読み込み先の参照リスト
	 */
	void Load(const nlohmann::json& componentJson, const char* key, std::vector<GameObjectReference>& references);

	/**
	 * @brief 参照リストをUUIDの配列としてコンポーネントのJSONへ書き込む
	 * @param componentJson コンポーネントのJSON
	 * @param key 参照リストのキー
	 * @param references 保存する参照リスト
	 */
	void Save(nlohmann::json& componentJson, const char* key, const std::vector<GameObjectReference>& references);

	/**
	 * @brief 参照リストをInspectorで追加・変更・削除できるように表示する
	 * @param label 一覧の見出し
	 * @param references 編集する参照リスト
	 */
	void DrawGUI(const char* label, std::vector<GameObjectReference>& references);
}

