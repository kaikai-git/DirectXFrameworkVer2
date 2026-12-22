#pragma once
#include "ParticleEffect.h"
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

/**
 * @brief 名前で指定したパーティクルの設定を、assets/Data/Particle のJSONと対応付けて共有する
 *
 * 同じ名前の設定は1つのインスタンスを全ての参照元で共有する。
 * テスト用シーンなどでInspectorから値を変えると、同じ設定を使う全てのパーティクルへその場で反映され、
 * 保存するとゲーム本編の敵などもその見た目を使う。
 * シーンの生成はロード画面の裏のワーカーで行われるため、取得と保存は排他して行う。
 */
class ParticleEffectLibrary
{
public:
	static ParticleEffectLibrary& GetInstance();

	/**
	 * @brief 名前の設定を取得する。初めて使う名前ならJSONから読み込む
	 *
	 * ファイルが無い名前も既定値の設定として作って返し、保存すれば新しいファイルになる。
	 * @param name 拡張子を除いた設定名
	 * @return 共有している設定。名前に使えない文字を含む場合はnullptr
	 */
	std::shared_ptr<ParticleEffect> Get(const std::string& name);

	/**
	 * @brief 共有している設定をJSONへ保存する
	 * @param name 拡張子を除いた設定名
	 * @return 保存できた場合はtrue。まだ一度も取得していない名前ならfalse
	 */
	bool Save(const std::string& name);

	/**
	 * @brief 別の名前で保存し、その名前でも同じ値の設定を取得できるようにする
	 *
	 * 既存の設定を元に新しい見た目を作るために使う。保存後の2つの設定は別々に編集できる。
	 * @param sourceName 元にする設定名
	 * @param newName 保存先の設定名
	 * @return 保存できた場合はtrue
	 */
	bool SaveAs(const std::string& sourceName, const std::string& newName);

	/**
	 * @brief JSONを読み込み直し、保存していない編集を捨てる
	 *
	 * 共有中のインスタンスの値を書き換えるため、取得済みの参照元にもそのまま反映される。
	 * @param name 拡張子を除いた設定名
	 * @return ファイルを読み込めた場合はtrue
	 */
	bool Reload(const std::string& name);

	/** @return 保存先にあるJSONの設定名を昇順に並べた一覧 */
	std::vector<std::string> GetEffectNames() const;

	/**
	 * @brief 保存先のフォルダを変える。読み込み済みの設定は捨てる
	 *
	 * テストで一時フォルダへ保存を確かめるために使う。
	 * @param directory 設定のJSONを置くフォルダ
	 */
	void SetDirectory(const std::filesystem::path& directory);
	std::filesystem::path GetDirectory() const;

	/**
	 * @brief パスの逸脱や文字化けを防ぐため、設定名に使える文字かを調べる
	 * @param name 拡張子を除いた設定名
	 * @return 空でなく、半角英数字・_・-だけで構成されていればtrue
	 */
	static bool IsValidName(const std::string& name);

private:
	ParticleEffectLibrary() = default;

	/**
	 * @brief 設定名からJSONのパスを求める。排他した状態で呼ぶこと
	 * @param name 拡張子を除いた設定名
	 * @return JSONファイルのパス
	 */
	std::filesystem::path GetPathLocked(const std::string& name) const;

	/**
	 * @brief JSONを読み込んで設定へ反映する。排他した状態で呼ぶこと
	 * @param name 拡張子を除いた設定名
	 * @param effect 読み込み先
	 * @return 読み込めた場合はtrue
	 */
	bool LoadFileLocked(const std::string& name, ParticleEffect& effect) const;

	/**
	 * @brief 設定をJSONへ書き込む。排他した状態で呼ぶこと
	 * @param name 拡張子を除いた設定名
	 * @param effect 書き込む設定
	 * @return 書き込めた場合はtrue
	 */
	bool SaveFileLocked(const std::string& name, const ParticleEffect& effect) const;

	mutable std::mutex mMutex;
	std::filesystem::path mDirectory = "assets/Data/Particle";
	std::map<std::string, std::shared_ptr<ParticleEffect>> mEffects;	//取得済みの設定。名前ごとに1つを共有する
};
