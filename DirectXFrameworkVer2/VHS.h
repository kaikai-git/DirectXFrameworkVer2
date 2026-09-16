#pragma once

#include <SimpleMath.h>
#include <cstdint>
#include <nlohmann/json.hpp>


class VHS
{
    /**
   * @brief VHSの設定値
   */
    struct alignas(16) VHSSettings
    {
        std::uint32_t enabled = 1;

        float distortion = 0.005f;      // 横方向の映像揺れ
        float chromaticOffset = 0.002f; // RGBのずれ
        float noiseIntensity = 0.03f;   // ノイズ強度

        float scanlineIntensity = 0.08f; // 横線の強さ
        float scanlineFrequency = 600.0f;
        float time = 0.0f;

        float padding = 0.0f;
    };

public:
    VHS() = default;    
    ~VHS() = default;

    const VHSSettings& GetSetting() const { return mSettings; }
    /**
     * @brief JSONから固有設定を復元する。旧形式のルート直下の設定にも対応する
     * @param root ポストプロセス設定のJSON
     */
    void LoadSetting(const nlohmann::json& root);

    /**
     * @brief 全体のEnabledを変更せず、固有設定をJSONへ保存する
     * @param root 保存先のポストプロセス設定JSON
     */
    void SaveSetting(nlohmann::json& root) const;

    void DrawImGui();

    void Reset();


private:
    VHSSettings mSettings;
};

