#pragma once
#include <SimpleMath.h>
class ColorGrading
{
public :
    /**
     * @brief カラーグレーディングの設定値
     */
    struct Settings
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

   
    void DrawImGui();
    void Reset();
    const Settings& GetSettings() const;
    Settings& GetSettings();

private:
    Settings mSettings;
};

