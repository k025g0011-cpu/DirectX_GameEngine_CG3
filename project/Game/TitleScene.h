#pragma once

#include "Scene.h"

// 前方宣言
class Model;

// ════════════════════════════════════════════════════════════════════
// タイトル画面
//   シーン切り替えの確認用に作った、中身の薄いシーン
//   GameScene と同じく Scene を継承するだけで、特別な扱いはしていない
// ════════════════════════════════════════════════════════════════════
class TitleScene : public Scene {
public:
	/// <summary>このシーンにしか無いものを描く</summary>
	///   いまは何も無い。オブジェクトは Renderer が描き終えている
	void Draw(const CameraData& camera) override;

	/// <summary>このシーン固有の ImGui パネル</summary>
	void DrawPanels(Editor& editor) override;

protected:
	/// <summary>何を置くか</summary>
	void OnInitialize() override;

	/// <summary>キー入力でゲームへ進む</summary>
	///   パネルのボタンに頼ると、ImGui が消える Release で進めなくなる
	void OnUpdate() override;
private:
	// 決定音。OnInitialize で読み込んでおく
	//   鳴らす瞬間に読み込むと、そのフレームだけ処理落ちする
	uint32_t decideSeHandle_ = 0;

	// いま選ばれているメニューの番号
	int menuIndex_ = 0;
};