#include "MyGame.h"
#include "SceneFactory.h"
#include "SceneNames.h"
#include <memory>

// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void MyGame::Initialize() {

	//   エンジンの道具を先に作る
	//     これより前に SetScene() を呼んでも、シーンに渡す道具が空
	Framework::Initialize();

	//   このゲームのシーン工場を預ける
	std::unique_ptr<SceneFactory> factory = std::make_unique<SceneFactory>();

	//   最初のシーンを、その工場に作らせる
	std::unique_ptr<Scene> firstScene = factory->CreateScene(SceneName::kTitle);

	SetSceneFactory(std::move(factory));
	SetScene(std::move(firstScene));
}