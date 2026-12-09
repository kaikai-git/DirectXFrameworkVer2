#pragma once
#include "Scene.h"

/**
 * @brief パーティクルの見た目を調整するためのシーン
 *
 * 白い床の上に、設定ごとの発生元（火花・光・煙・血しぶき・ガラス片）と、鉈を引きずって往復する敵を置く。
 * ParticleEmitterはEdit中もパーティクルを出し続けるため、Inspectorで値を変えながらその場で見た目を確かめられる。
 * 血しぶきとガラス片は、本編の攻撃や瓶と同じく一定間隔でまとめて出し、出た瞬間から消えるまでをくり返し見られるようにする。
 * 敵の火花はPlay中に往復させたときだけ出る。調整した設定は各Inspectorの「Save」でassets/Data/Particleへ保存され、
 * ゲーム本編でも同じ名前の設定を使う発生元へ反映される。
 */
class ParticleScene : public Scene
{
public:
	/** @brief 操作するプレイヤーがいないためUI用の入力へ切り替え、ParticleScene用のシーンデータを指定する */
	ParticleScene();
};
