#pragma once

#include <filesystem>
#include <map>
#include <string>

/** @brief アセットを種類別のキーで引けるように、ファイルのパスを登録する */
class AssetRegistry
{
public:
    static AssetRegistry& GetInstance();

    /**
     * @brief アセットのフォルダを走査して種類別の一覧を再構築する
     * @param assetRoot 走査対象のアセットルート
     */
    void Init(const std::filesystem::path& assetRoot = "assets");

    /** @return Meshフォルダから集めたモデルの一覧。キーは拡張子を除いたファイル名、値はファイルのパス */
    const std::map<std::string, std::string>& GetModelMap() const;

    /** @return Animationフォルダから集めたアニメーションクリップの一覧。キーは拡張子を除いたファイル名、値はファイルのパス */
    const std::map<std::string, std::string>& GetAnimationMap() const;

    /** @return Imageフォルダから集めたスプライト用画像の一覧。キーは拡張子を除いたファイル名、値はファイルのパス */
    const std::map<std::string, std::string>& GetSpriteMap() const;

    /** @return Soundフォルダから集めた音声ファイルの一覧。キーは拡張子を除いたファイル名、値はファイルのパス */
    const std::map<std::string, std::string>& GetSoundMap() const;

    /**
     * @brief モデルの一覧からキーを探し、モデルファイルのパスを取得する
     * @param name モデルのキー（拡張子を除いたファイル名）
     * @return モデルファイルのパス。見つからなければ空文字列
     */
    std::string GetModelPath(const std::string& name) const;
    /**
     * @brief アニメーションクリップの一覧からキーを探し、クリップのファイルのパスを取得する
     * @param key アニメーションクリップのキー（拡張子を除いたファイル名）
     * @return クリップのファイルのパス。見つからなければ空文字列
     */
    std::string GetAnimationPath(const std::string& key) const;
    /**
     * @brief スプライトの一覧からキーを探し、画像ファイルのパスを取得する
     * @param name スプライトのキー（拡張子を除いたファイル名）
     * @return 画像ファイルのパス。見つからなければ空文字列
     */
    std::string GetSpritePath(const std::string& name) const;
    /**
     * @brief 音声の一覧からキーを探し、音声ファイルのパスを取得する
     * @param name 音声のキー（拡張子を除いたファイル名）
     * @return 音声ファイルのパス。見つからなければ空文字列
     */
    std::string GetSoundPath(const std::string& name) const;

    /**
     * @brief 大文字小文字を区別せずに形式を判定できるよう、拡張子を小文字で取得する
     * @param path 拡張子を取得するファイルのパス
     * @return 先頭のドットを含む小文字の拡張子
     */
    static std::string GetLowerCaseExtension(const std::filesystem::path& path);

private:
    AssetRegistry() = default;

private:
    /** @brief 拡張子を除いたファイル名をキーとする、Meshフォルダ内のモデルのパス一覧。 */
    std::map<std::string, std::string> mModelMap;

    /** @brief 拡張子を除いたファイル名をキーとする、Animationフォルダ内のアニメーションクリップのパス一覧。 */
    std::map<std::string, std::string> mAnimationMap;

    /** @brief 拡張子を除いたファイル名をキーとする、Imageフォルダ内のスプライト用画像のパス一覧。 */
    std::map<std::string, std::string> mSpriteMap;

    /** @brief 拡張子を除いたファイル名をキーとする、Soundフォルダ内の音声ファイルのパス一覧。 */
    std::map<std::string, std::string> mSoundMap;
};
