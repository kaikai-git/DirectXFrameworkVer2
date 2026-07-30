#pragma once

/**
 * @brief Recastを使用したNavMesh生成時の設定
 */
    struct NavigationBuildSetting
{
    float cellSize = 0.3f;
    ///< ボクセルの横幅

    float cellHeight = 0.2f;
    ///< ボクセルの高さ

    float agentHeight = 2.0f;
    ///< エージェントが通過するために必要な高さ

    float agentRadius = 0.5f;
    ///< エージェントの半径

    float agentMaxClimb = 0.4f;
    ///< エージェントが乗り越え可能な最大段差

    float agentMaxSlope = 45.0f;
    ///< エージェントが歩行可能な最大傾斜角（度）

    float regionMinSize = 8.0f;
    ///< 孤立した小さい領域を削除する際の基準サイズ

    float regionMergeSize = 20.0f;
    ///< 近接する小さい領域を統合する際の基準サイズ

    float edgeMaxLength = 12.0f;
    ///< 輪郭を構成するエッジの最大長

    float edgeMaxError = 1.3f;
    ///< 輪郭を簡略化する際に許容する最大誤差

    int verticesPerPolygon = 6;
    ///< 1つのポリゴンを構成する最大頂点数

    float detailSampleDistance = 6.0f;
    ///< DetailMesh生成時のサンプリング間隔

    float detailSampleMaxError = 1.0f;
    ///< DetailMesh生成時に許容する最大誤差
};


