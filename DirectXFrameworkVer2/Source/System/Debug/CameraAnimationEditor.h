#pragma once

#include <cstddef>
#include <optional>
#include <memory>

struct AnimationClip;
class Animator;
class CameraAnimation;
class WindowManager;
struct ImGuiContext;

/** @brief カメラのキーをタイムラインで編集し、ゲームの状態を変えずに敵と視点を同じ時刻で表示する */
class CameraAnimationEditor
{
public:
	/**
	 * @brief 編集するカメラとタイムラインを結び付ける
	 * @param animation このウィンドウを所有するカメラアニメーション
	 */
	explicit CameraAnimationEditor(CameraAnimation& animation) : mAnimation(animation) {}
	~CameraAnimationEditor() { Close(); }
	/** @brief Inspectorの選択が変わってもタイムラインを表示する */
	void Open();
	/** @brief タイムラインの再生を止めて、ImGuiへの登録を解除する */
	void Close();
	/**
	 * @brief タイムラインを更新し、全ビューで表示する敵のポーズを指定する
	 * @param deltaTime 編集中の経過秒数
	 */
	void Update(float deltaTime);

private:
	/**
	 * @brief 編集中の敵からプレビューに使えるAnimatorを取得する
	 * @return 敵が無効かスケルトンが未設定ならnullptr
	 */
	Animator* GetPreviewAnimator() const;
	/** @brief GameViewの描画前に、再生時刻に合わせて視点と暗転を反映する */
	void ApplyCameraPreview();
	/** @brief Inspectorとドッキング領域の準備が済んだ後に、タイムラインを表示する */
	void Draw();
	/** @brief 再生時刻を維持したまま、プレビューと効果音を止める */
	void StopPreview();

	inline static CameraAnimationEditor* sOpenEditor = nullptr;  ///< GameViewに反映するタイムラインは同時に1つだけ
	CameraAnimation& mAnimation;
	std::shared_ptr<const AnimationClip> mClip;
	WindowManager* mGameView = nullptr;
	ImGuiContext* mContext = nullptr;
	unsigned int mBeginHook = 0;
	unsigned int mEndHook = 0;
	bool mPreview = false;
	bool mPlaying = false;
	bool mBlackout = false;
	float mTime = 0.0f;
	float mTimelineEnd = 0.0f;
	std::optional<std::size_t> mSelection;
	bool mDraggingKey = false;

	/**
	 * @brief 再生を止めて指定位置に移動し、同時刻のキーを選択する
	 * @param animation 編集対象
	 * @param seconds 開始からの秒数
	 */
	void Seek(const CameraAnimation& animation, float seconds);
	/**
	 * @brief キーの選択、ドラッグによる時刻変更とスクラブを処理する
	 * @param animation 編集対象
	 */
	void DrawTrack(CameraAnimation& animation);
	/**
	 * @brief キーの追加・削除と、選択中の位置・角度・時刻の変更を反映する
	 * @param animation 編集対象
	 */
	void DrawKeyControls(CameraAnimation& animation);
};
