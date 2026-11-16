#pragma once
#include "Scene.h"

/**
 * @brief パーティクルの見た目を調整するためのシーン
 *
 * 暗い床の上に、設定ごとの発生元と、鉈を引きずって往復する敵を置く。
 * ParticleEmitterはEdit中も粒を出し続けるため、Inspectorで値を変えながらその場で見た目を確かめられる。
 * 敵の火花はPlay中に往復させたときだけ出る。調整した設定は各Inspectorの「Save」でassets/Data/Particleへ保存され、
 * ゲーム本編でも同じ名前の設定を使う発生元へ反映される。
 */
class ParticleScene : public Scene
{
public:
	/** @brief 操作するプレイヤーがいないためUI用の入力へ切り替え、ParticleScene用のシーンデータを指定する */
	ParticleScene();
};
