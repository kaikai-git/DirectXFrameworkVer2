#pragma once
#include "PrefabTypes.h"
#include "Component/Property/ComponentProperty.h"
#include <cstdint>
#include <vector>

class Scene;
class GameObject;
class Component;

/** @brief 汎用Property契約を用いてPrefab操作とSceneへの反映を調整する */
class PrefabManager
{
	struct RequestData
	{
		Scene* scene = nullptr;
		std::uint64_t sceneId = 0;
		PrefabOperation operation = PrefabOperation::Reload;
		std::string target;
		std::string path;
		int overrideIndex = -1;
	};
	std::vector<RequestData> mRequests;
	PrefabResult mLastResult;
public:
	static PrefabManager& GetInstance() { static PrefabManager instance; return instance; }
	const PrefabResult& GetLastResult() const { return mLastResult; }
	/** @brief 既存階層を保存成功後にInstanceへ変換する @param scene 所有Scene @param root 作成元 @param path 保存先 @return 操作結果 */
	PrefabResult Create(Scene& scene, GameObject& root, const std::string& path);
	/** @brief 新規UUIDでAssetを配置する @param scene 配置先 @param path Assetパス @param root 生成Rootの返却先 @return 操作結果 */
	PrefabResult Instantiate(Scene& scene, const std::string& path, GameObject** root = nullptr);
	/** @brief 保存済みRecordを使ってInstanceをDeferred構築する @param scene 配置先 @param record 保存情報 @return 操作結果 */
	PrefabResult LoadInstance(Scene& scene, PrefabInstanceRecord& record);
	/** @brief 全Sceneの生成前にRecordを完全Objectデータへ展開する @param record 保存情報 @param objects 展開先 @return 検証結果 */
	PrefabResult ExpandRecord(PrefabInstanceRecord& record, std::vector<nlohmann::json>& objects);
	/** @brief Apply可能なOverrideをAtomic保存後に解除する @param scene 対象Scene @param instanceId Instance @return 操作結果 */
	PrefabResult Apply(Scene& scene, const std::string& instanceId);
	/** @brief 配置を維持しOverrideを解除してAsset値へ戻す @param scene 対象Scene @param instanceId Instance @return 操作結果 */
	PrefabResult Revert(Scene& scene, const std::string& instanceId);
	/** @brief 同じAssetの全対象を事前検証して一括更新する @param scene 対象Scene @param path Asset @return 操作結果 */
	PrefabResult Reload(Scene& scene, const std::string& path);
	/** @brief 実体とUUIDを維持してPrefab接続を解除する @param scene 対象Scene @param instanceId Instance @return 操作結果 */
	PrefabResult Unpack(Scene& scene, const std::string& instanceId);
	/** @brief UI操作をSceneの世代とともに予約する @param scene 対象Scene @param operation 操作 @param target 対象ID @param path Assetパス @param overrideIndex 明示削除するInvalid Override番号 */
	void Request(Scene& scene, PrefabOperation operation, std::string target = {}, std::string path = {}, int overrideIndex = -1);
	/** @brief Play Snapshot取得前に有効な編集予約を確定する @param scene 現在のScene */
	void ProcessRequests(Scene* scene);
	void ClearRequests() { mRequests.clear(); }
	/** @brief 宣言とRootの役割から有効Policyを求める @param component 対象Component @param key 保存キー @return 有効Policy */
	PrefabOverridePolicy GetPolicy(const Component& component, const std::string& key) const;
	/** @brief 接続中InstanceのV1編集制限を共通UIへ適用する @param component 対象Component @param key 保存キー @return 編集可能ならtrue */
	bool CanEditProperty(const Component& component, const std::string& key) const;
	/** @brief ユーザー編集だけを配置またはOverrideへ記録する @param component 対象Component @param key 編集キー */
	void NotifyUserEdited(Component& component, const std::string& key);
	/** @brief 明示的に記録したOverrideの表示判定を行う @param component 対象Component @param key 保存キー @return Overrideがあればtrue */
	bool HasOverride(const Component& component, const std::string& key) const;
	/** @brief 一覧と作成・配置・Reload操作を表示する @param selected 作成元選択 */
	void DrawWindow(GameObject* selected);
	/** @brief 接続情報とInstance操作をInspector上部へ表示する @param object 選択Object */
	void DrawInspector(GameObject& object);
	/** @brief 実体がないMissing RecordもInspectorから確認できるようにする @param scene 所有Scene @param instanceId 対象Record */
	void DrawRecordInspector(Scene& scene, const std::string& instanceId);
};
