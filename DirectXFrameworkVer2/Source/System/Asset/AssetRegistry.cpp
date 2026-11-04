#include "AssetRegistry.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <iostream>

namespace
{
    using AssetPathMap = std::map<std::string, std::string>;

    /**
     * @brief マップにアセットのパスを登録する
     * @param assets 登録先のマップ
     * @param assetLabel 重複時のログに表示するアセットの種類
     * @param path 登録するアセットのパス
     */
    void RegisterAsset(AssetPathMap& assets, const char* assetLabel, const std::filesystem::path& path)
    {
        // 拡張子を除いたファイル名をキーにする assets/Model/Balloon/Balloon.obj -> Balloon
        const std::string assetName = path.stem().string();

        if (assets.contains(assetName))
        {
            std::cerr
                << "Duplicate "
                << assetLabel
                << " asset name: "
                << assetName
                << std::endl;

            return;
        }

        assets.emplace(assetName, path.generic_string());
    }

    /**
     * @brief フォルダ以下を再帰的に調べ、対応する拡張子のファイルをマップへ登録する
     * @param directory 走査するフォルダ
     * @param directoryLabel フォルダが無い場合のログに表示する名前
     * @param assetLabel 重複時のログに表示するアセットの種類
     * @param extensions 登録する拡張子。小文字で指定する
     * @param assets 登録先のマップ
     */
    void ScanAssetDirectory(
        const std::filesystem::path& directory,
        const char* directoryLabel,
        const char* assetLabel,
        std::initializer_list<const char*> extensions,
        AssetPathMap& assets)
    {
        if (!std::filesystem::exists(directory))
        {
            std::cerr
                << directoryLabel
                << " directory does not exist: "
                << directory.generic_string()
                << std::endl;

            return;
        }

        //指定したフォルダの中にあるすべての子フォルダを再帰的に調べる
        for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
        {
            // //ファイルか判定
            if (!entry.is_regular_file())
            {
                continue;
            }

            const std::filesystem::path& path = entry.path();
            const std::string extension = AssetRegistry::GetLowerCaseExtension(path);

            const bool isSupported = std::any_of(
                extensions.begin(),
                extensions.end(),
                [&extension](const char* supported)
                {
                    return extension == supported;
                });

            if (isSupported)
            {
                RegisterAsset(assets, assetLabel, path);
            }
        }
    }

    /**
     * @brief 指定された名前に対応するファイルパスを取得する
     * @param assets 検索するマップ
     * @param name 取得するアセットの登録名
     * @return ファイルのパス。見つからなかった場合は空文字列
     */
    std::string FindAssetPath(const AssetPathMap& assets, const std::string& name)
    {
        const auto iterator = assets.find(name);

        if (iterator == assets.end())
        {
            return {};
        }

        return iterator->second;
    }
}

AssetRegistry& AssetRegistry::GetInstance()
{
    static AssetRegistry instance;
    return instance;
}

/**
 * @brief 指定されたアセットフォルダを走査し、各種アセット情報を登録する
 *
 * 登録済みのモデルおよびスプライト情報を初期化した後、
 * 指定されたフォルダ以下を再帰的に検索してアセットを登録する。
 * フォルダが存在しない場合はエラーを出力し、処理を終了する。
 *
 * @param assetRoot 走査対象となるアセットルートフォルダのパス
 */
void AssetRegistry::Init(const std::filesystem::path& assetRoot)
{
    mModelMap.clear();
    mSpriteMap.clear();
    mSoundMap.clear();

    if (!std::filesystem::exists(assetRoot))
    {
        std::cerr
            << "Asset directory does not exist: "
            << assetRoot.string()
            << std::endl;

        return;
    }

    //ScanDirectory(assetRoot);

    ScanAssetDirectory(assetRoot / "Model", "Model", "model", { ".obj", ".fbx", ".x" }, mModelMap);
    ScanAssetDirectory(assetRoot / "Image", "Image", "sprite", { ".png", ".jpg", ".jpeg", ".dds" }, mSpriteMap);
    // MP3はXAudio2へ渡す前にMedia FoundationでPCMへ変換するため、WAVと同様に登録する。
    ScanAssetDirectory(assetRoot / "Sound", "Sound", "sound", { ".wav", ".mp3" }, mSoundMap);
}

std::string AssetRegistry::GetLowerCaseExtension(const std::filesystem::path& path)
{
    std::string extension = path.extension().string();  //拡張子を取得

    //拡張子を小文字に統一
    std::transform(
        extension.begin(),
        extension.end(),
        extension.begin(),
        [](unsigned char character)
        {
            return static_cast<char>(std::tolower(character));
        });

    return extension;
}

const std::map<std::string, std::string>&
AssetRegistry::GetModelMap() const
{
    return mModelMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetSpriteMap() const
{
    return mSpriteMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetSoundMap() const
{
    return mSoundMap;
}

/**
 * @brief 指定されたモデル名に対応するファイルパスを取得する
 *
 * モデル登録マップから指定された名前を検索し、
 * 登録されている場合はモデルファイルのパスを返す。
 * 見つからなかった場合は空文字列を返す。
 *
 * @param name 取得するモデルの登録名
 * @return モデルファイルのパス。見つからなかった場合は空文字列
 */
std::string AssetRegistry::GetModelPath(const std::string& name) const
{
    return FindAssetPath(mModelMap, name);
}

std::string AssetRegistry::GetSpritePath(const std::string& name) const
{
    return FindAssetPath(mSpriteMap, name);
}

std::string AssetRegistry::GetSoundPath(const std::string& name) const
{
    return FindAssetPath(mSoundMap, name);
}


