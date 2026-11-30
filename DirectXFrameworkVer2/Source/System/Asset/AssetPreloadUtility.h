#pragma once
#include <initializer_list>
#include <string>

/**
 * @brief アセット名を指定して、使う前に共有キャッシュへ読み込んでおく関数群
 *
 * 再生や表示を始めた瞬間にFBXを初めて読み込むと、ゲームが一瞬止まる。
 * そのため、シーンの読み込み中にキャッシュへ入れておく処理を、アニメーションを使う各コンポーネントで共有する。
 */
namespace AssetPreloadUtility
{
	/**
	 * @brief 登録名で指定したアニメーションクリップを1つ、共有キャッシュへ読み込む
	 *
	 * 名前が空の枠は「クリップを使わない」設定なので読み込まない。読み込み済みのクリップは、キャッシュから参照を取得するだけで済む。
	 * クリップを配列やコンテナで持つコンポーネントが、ループの中から1つずつ渡せるようにするために使う。
	 * @param animationKey 読み込むクリップの登録名
	 */
	void PreloadAnimation(const std::string& animationKey);

	/**
	 * @brief 登録名で指定したアニメーションクリップを、まとめて共有キャッシュへ読み込む
	 *
	 * 名前が空の枠は「クリップを使わない」設定なので読み込まない。読み込み済みのクリップは、キャッシュから参照を取得するだけで済む。
	 * @param animationKeys 読み込むクリップの登録名。コンポーネントのメンバを指したまま渡せるよう、ポインタで受け取る
	 */
	void PreloadAnimations(std::initializer_list<const std::string*> animationKeys);
}
