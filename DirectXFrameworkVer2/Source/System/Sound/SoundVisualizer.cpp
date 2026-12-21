#include "SoundVisualizer.h"
#include "ResolvedSoundEvent.h"
#include <algorithm>
#include "DebugDraw.h"



void SoundVisualizer::Update(float deltaTime)
{
    for (SoundVisualizer::SoundVisualization& visualization : mVisualizations)
    {
        visualization.elapsedTime += deltaTime;

        const float progress = std::clamp(visualization.elapsedTime / visualization.duration, 0.0f, 1.0f);  //clamp 、値を指定した最小値〜最大値の範囲内に収める関数 

        //円の半径を更新して 音を波紋のように広げる
        visualization.radius = visualization.maxRadius * progress;  
    }

    //表示時間を経過した(波紋が広がりきった)音をコンテナから削除する

    std::erase_if(mVisualizations, [](const SoundVisualization& visualization)
        {
            return visualization.elapsedTime >= visualization.duration;
        });


    if (!mEnabled)
    {
        return;
    }

    // ゲームループから直接呼ばれ、登録中のComponentカテゴリが存在しないため明示的にSoundとして登録する。
    DebugDraw::ScopedCategory debugCategory(DebugDrawCategory::Sound);
    for (const SoundVisualization& visualization : mVisualizations)
    {
        DebugDraw::AddCircle(
            visualization.position,
            visualization.radius,
            visualization.color,
            mCircleSegmentCount);
    }
}


/**
 * @brief 音イベントを描画データへ変換する
 *
 * @param soundEvent
 */
void SoundVisualizer::OnSoundEmitted(const ResolvedSoundEvent& soundEvent)
{
    /*if (!mEnabled)
    {
        return;
    }*/

    SoundVisualization visualization{};

    visualization.position = soundEvent.position;
    visualization.maxRadius = soundEvent.maxDistance;
    visualization.radius = 0.0f;
    visualization.duration = 0.5f;

    mVisualizations.emplace_back(visualization);
}
