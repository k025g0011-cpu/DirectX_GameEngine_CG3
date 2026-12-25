#include "MyGame.h"
#include "TitleScene.h"
#include <memory>

// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void MyGame::Initialize() {

	//   エンジンの道具を先に作る
	//     これより前に SetScene() を呼んでも、シーンに渡す道具が空
	Framework::Initialize();

	//   最初のシーンを渡す
	//     初期化とエディタへの登録は SetScene() がやってくれる
	SetScene(std::make_unique<TitleScene>());
}