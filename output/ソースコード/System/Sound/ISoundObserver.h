#pragma once

struct ResolvedSoundEvent;

class ISoundObserver
{
public:
    virtual ~ISoundObserver() = default;

    /**
     * @brief ゲーム内で音イベントが発生したときに呼ばれる
     */
    virtual void OnSoundEmitted(const ResolvedSoundEvent& soundEvent) = 0;
};
