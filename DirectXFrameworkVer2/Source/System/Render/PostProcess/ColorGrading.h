#pragma once
#include <SimpleMath.h>
#include <cstddef>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
class ColorGrading
{
public :
    /**
     * @brief カラーグレーディングの設定値
     */
    struct alignas(16) ColorGradingSettings
    {
        bool enabled = true;

        float exposure = 0.0f;  //露光　画面の明るさ
        float contrast = 1.0f;  //コントラスト　明暗
        float saturation = 1.0f;//色の鮮やかさ
        float gamma = 1.0f;

        DirectX::SimpleMath::Vector3 tint =
        {
            1.0f,
            1.0f,
            1.0f
        };
    };

public:
    ColorGrading() = default;
    ~ColorGrading() = default;

	const ColorGradingSettings& GetSetting() const { return mSettings; }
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
    ///** @brief GPUリソースを操作せず、編集用設定から転送用データを組み立てる */
    //ConstantBufferData BuildConstantBufferData() const;
    /** @brief 設定をメモリ上で編集し、描画へ即時反映できるようにする */
    void DrawImGui();

    /** @brief Color Grading固有設定だけをニュートラル値へ戻す */
    void Reset();
 

private:
    ColorGradingSettings mSettings;
};

