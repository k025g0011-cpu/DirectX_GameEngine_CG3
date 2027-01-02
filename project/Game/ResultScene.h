#pragma once

#include "Scene.h"

// ════════════════════════════════════════════════════════════════════
// 結果画面
//   文字を出すだけ。オブジェクトは置かない
//
//   結果はコンストラクタで受け取る
//     グローバル変数にも Framework にも置かない
//     「誰が持っているか」が1箇所に決まり、消し忘れも起きない
// ════════════════════════════════════════════════════════════════════
class ResultScene : public Scene {
public:
	//   工場が引数なしで作るので、コンストラクタは既定のままでよい
	//   結果は OnReceiveParams で受け取る

	void Draw(const CameraData& camera) override;

protected:
	void OnInitialize() override;
	void OnUpdate() override;
	void OnReceiveParams(const std::string& params) override;

private:
	int   score_ = 0;
	int   coinsCollected_ = 0;
	int   coinsTotal_ = 0;
	float playTime_ = 0.0f;
	bool  isCleared_ = false;
};