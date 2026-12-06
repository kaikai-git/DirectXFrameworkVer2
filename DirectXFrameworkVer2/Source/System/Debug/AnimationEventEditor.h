#pragma once

#include <string>

struct AnimationClip;
class AnimationEventTable;

/**
 * @brief アニメーションクリップのイベントを、タイムライン上で置いて編集するInspector用のGUI
 *
 * UnityのAnimationウィンドウのイベント編集にあたる。タイムラインをドラッグすると再生位置を動かせ、
 * イベントの印をドラッグすると時刻を変えられる。編集はクリップごとに共有された一覧へ直接反映し、Saveでクリップの隣のJSONへ書き出す。
 * 姿勢のプレビューや再生は呼び出し側（SkeletalMeshRenderer）が行い、このクラスは指定された時刻を返すだけにする。
 */
class AnimationEventEditor
{
public:
	/**
	 * @brief タイムラインとイベントの一覧・詳細を表示する
	 * @param clip 編集するクリップ
	 * @param currentTime 現在の再生時刻（秒）
	 * @param canPreviewPlay プレビュー再生の切り替えを表示するか。Play中はゲームが再生を進めるためfalseにする
	 * @param requestedTime 利用者が指定した再生時刻（秒）の格納先
	 * @return 利用者が再生時刻を指定した場合はtrue
	 */
	bool Draw(const AnimationClip& clip, float currentTime, bool canPreviewPlay, float& requestedTime);

	/** @brief クリップ内の時刻（秒）を、編集画面に表示する最も近いフレーム番号に変換する
	 * @param seconds クリップの先頭からの経過秒数
	 * @param clip 1秒あたりのフレーム数を取得するクリップ
	 * @return 最も近いフレーム番号。毎秒60フレームなら、0.883秒は53になる
	 */
	static int SecondsToTick(float seconds, const AnimationClip& clip);
	/** @brief 編集画面で指定したフレーム番号を、クリップの先頭からの経過秒数に変換する
	 * @param tick 先頭を0とするフレーム番号
	 * @param clip 1秒あたりのフレーム数を取得するクリップ
	 * @return 指定したフレームの時刻。毎秒60フレームなら、53は約0.883秒になる。毎秒のフレーム数が0以下の場合は0秒を返す
	 */
	static float TickToSeconds(int tick, const AnimationClip& clip);

	/** @return Edit中にプレビュー再生を行うか */
	bool IsPreviewPlaying() const { return mIsPreviewPlaying; }

private:
	/**
	 * @brief 再生位置とイベントの印を並べたタイムラインを表示し、クリック・ドラッグを処理する
	 *
	 * 印の近くを押すとそのイベントをつかんで時刻を動かし、それ以外の場所を押すと再生位置を動かす。
	 * @param table 編集するイベント一覧
	 * @param clip 時刻とドラッグ位置の換算に使うクリップ
	 * @param currentTime 現在の再生時刻（秒）
	 * @param requestedTime 利用者が指定した再生時刻の格納先
	 * @return 利用者が再生時刻を指定した場合はtrue
	 */
	bool DrawTimeline(AnimationEventTable& table, const AnimationClip& clip, float currentTime, float& requestedTime);

	/**
	 * @brief 時刻の一覧を表示し、選んだイベントへ再生位置を移す
	 * @param table 表示するイベント一覧
	 * @param clip 表示するtickの換算に使うクリップ
	 * @param requestedTime 利用者が指定した再生時刻の格納先
	 * @return 利用者が再生時刻を指定した場合はtrue
	 */
	bool DrawEventList(const AnimationEventTable& table, const AnimationClip& clip, float& requestedTime);

	/**
	 * @brief 選択中のイベントの時刻・名前・引数を編集する欄を表示する
	 * @param table 編集するイベント一覧
	 * @param clip 入力するtickの範囲と換算に使うクリップ
	 * @param requestedTime 利用者が指定した再生時刻の格納先
	 * @return 利用者が再生時刻を指定した場合はtrue
	 */
	bool DrawSelectedEvent(AnimationEventTable& table, const AnimationClip& clip, float& requestedTime);

	const AnimationEventTable* mEditingTable = nullptr;	// 選択位置は一覧ごとの番号なので、別のクリップへ替わったら選択を解除するために覚えておく
	int mSelectedIndex = -1;	// 選択中のイベントの番号。-1なら未選択
	int mDraggingIndex = -1;	// タイムライン上でドラッグ中のイベントの番号。-1ならドラッグしていない
	float mDragTimeOffset = 0.0f;	// つかんだ位置からイベントの時刻までのずれ。印の中心から少し外れた所をつかんでも、押しただけで時刻が動かないようにする
	bool mIsPreviewPlaying = false;
	std::string mStatusMessage;	// 保存・読み直しの結果。失敗に気付けるよう次の操作まで表示し続ける
};
