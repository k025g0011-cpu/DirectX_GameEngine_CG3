#pragma once

#include "Framework.h"
#include "GameComponents.h"

// ════════════════════════════════════════════════════════════════════
// このゲーム
//   「最初にどのシーンを出すか」を決めるだけ
//   起動・ループ・終了の順番も、シーンの駆動も Framework が持っている
// ════════════════════════════════════════════════════════════════════
class MyGame : public Framework {
protected:
	void Initialize() override;

	//   このゲームのコンポーネントを登録する
	//     Framework::Initialize の中から呼ばれる
	void OnRegisterComponents(ComponentRegistry& registry) override {
		RegisterGameComponents(registry);
	}
};