#pragma once

class Time final
{
public:
    Time() = delete;

    /** @brief オブジェクトの更新中に限り、倍率を適用した経過時間を使う */
    class ScopedDeltaTime final
    {
    public:
        /**
         * @brief 更新範囲へ入る前の経過時間を保存し、同じフレームの別オブジェクトへ倍率が残らないようにする
         * 今の sDeltaTime の値を mPreviousDeltaTime にコピー
         * @param deltaTime この更新範囲で使用する経過時間（秒）
         */
        explicit ScopedDeltaTime(float deltaTime)
            : mPreviousDeltaTime(sDeltaTime)
        {
            sDeltaTime = deltaTime;
        }

        ~ScopedDeltaTime() { sDeltaTime = mPreviousDeltaTime; }

        ScopedDeltaTime(const ScopedDeltaTime&) = delete;
        ScopedDeltaTime& operator=(const ScopedDeltaTime&) = delete;

    private:
        float mPreviousDeltaTime;
    };

    /**
     * @brief 今回のランタイム更新で共有するフレーム時間を設定する
     * @param deltaTime 前フレームからの経過時間（秒）
     */
    static void BeginFrame(float deltaTime)
    {
        sFrameDeltaTime = deltaTime;
        sDeltaTime = deltaTime;
    }

    static float GetUnscaledDeltaTime() { return sFrameDeltaTime; }
    /** @return オブジェクト更新中は倍率を適用した経過時間、それ以外ではフレーム全体の経過時間（秒） */
    static float GetDeltaTime() { return sDeltaTime; }

private:
    inline static float sFrameDeltaTime = 0.0f;
    inline static float sDeltaTime = 0.0f;
};
