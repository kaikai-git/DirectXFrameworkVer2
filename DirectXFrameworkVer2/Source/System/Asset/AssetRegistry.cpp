#include "AssetRegistry.h"

#include <algorithm>
#include <iostream>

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
void AssetRegistry::Initialize(const std::filesystem::path& assetRoot)
{
    modelMap.clear();
    spriteMap.clear();
    soundMap.clear();

    if (!std::filesystem::exists(assetRoot))
    {
        std::cerr
            << "Asset directory does not exist: "
            << assetRoot.string()
            << std::endl;

        return;
    }

    //ScanDirectory(assetRoot);

    ScanModelDirectory(assetRoot / "Model");
    ScanSpriteDirectory(assetRoot / "Image");
    ScanSoundDirectory(assetRoot / "Sound");
}


void AssetRegistry::ScanModelDirectory(
    const std::filesystem::path& directory
)
{
    if (!std::filesystem::exists(directory))
    {
        std::cerr
            << "Model directory does not exist: "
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

        std::string extension = path.extension().string();  //拡張子を取得

        //拡張子を小文字に統一
        std::transform(
            extension.begin(),
            extension.end(),
            extension.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(
                    std::tolower(character)
                    );
            }
        );

        if (extension == ".obj" ||
            extension == ".fbx" ||
            extension == ".x")
        {
            RegisterModel(path);
        }
    }
}

void AssetRegistry::ScanSpriteDirectory(
    const std::filesystem::path& directory
)
{
    if (!std::filesystem::exists(directory))
    {
        std::cerr
            << "Image directory does not exist: "
            << directory.generic_string()
            << std::endl;

        return;
    }

    for (const auto& entry :
        std::filesystem::recursive_directory_iterator(directory))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        const std::filesystem::path& path =
            entry.path();

        std::string extension =
            path.extension().string();

        std::transform(
            extension.begin(),
            extension.end(),
            extension.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(
                    std::tolower(character)
                    );
            }
        );

        if (extension == ".png" ||
            extension == ".jpg" ||
            extension == ".jpeg" ||
            extension == ".dds")
        {
            RegisterSprite(path);
        }
    }
}

void AssetRegistry::ScanSoundDirectory(
    const std::filesystem::path& directory)
{
    if (!std::filesystem::exists(directory))
    {
        std::cerr
            << "Sound directory does not exist: "
            << directory.generic_string()
            << std::endl;

        return;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        const std::filesystem::path& path = entry.path();
        std::string extension = path.extension().string();

        std::transform(
            extension.begin(),
            extension.end(),
            extension.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(std::tolower(character));
            });

        // MP3はXAudio2へ渡す前にMedia FoundationでPCMへ変換するため、WAVと同様に登録する。
        if (extension == ".wav" || extension == ".mp3")
        {
            RegisterSound(path);
        }
    }
}

/**
 * @brief マップにモデルのパスを登録
 *
 * @param path　登録するモデルのパス
 */
void AssetRegistry::RegisterModel( const std::filesystem::path& path)
{
    // 拡張子を除いたファイル名をキーにする assets/Model/Balloon/Balloon.obj -> Balloon
    const std::string assetName = path.stem().string();

    if (modelMap.contains(assetName))
    {
        std::cerr
            << "Duplicate model asset name: "
            << assetName
            << std::endl;

        return;
    }

    modelMap.emplace(assetName,path.generic_string());
}

void AssetRegistry::RegisterSprite(
    const std::filesystem::path& path
)
{
    const std::string assetName =
        path.stem().string();

    if (spriteMap.contains(assetName))
    {
        std::cerr
            << "Duplicate sprite asset name: "
            << assetName
            << std::endl;

        return;
    }

    spriteMap.emplace(
        assetName,
        path.generic_string()
    );
}

void AssetRegistry::RegisterSound(const std::filesystem::path& path)
{
    const std::string assetName = path.stem().string();

    if (soundMap.contains(assetName))
    {
        std::cerr
            << "Duplicate sound asset name: "
            << assetName
            << std::endl;

        return;
    }

    soundMap.emplace(assetName, path.generic_string());
}

const std::map<std::string, std::string>&
AssetRegistry::GetModelMap() const
{
    return modelMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetSpriteMap() const
{
    return spriteMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetSoundMap() const
{
    return soundMap;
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
    const auto iterator = modelMap.find(name);

    if (iterator == modelMap.end())
    {
        return {};
    }

    return iterator->second;
}

std::string AssetRegistry::GetSpritePath(const std::string& name) const
{
    const auto iterator = spriteMap.find(name);

    if (iterator == spriteMap.end())
    {
        return {};
    }

    return iterator->second;
}

std::string AssetRegistry::GetSoundPath(const std::string& name) const
{
    const auto iterator = soundMap.find(name);

    if (iterator == soundMap.end())
    {
        return {};
    }

    return iterator->second;
}


