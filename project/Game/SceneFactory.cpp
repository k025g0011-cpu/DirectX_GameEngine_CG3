#include "SceneFactory.h"

#include "GameScene.h"
#include "ResultScene.h"
#include "SceneNames.h"
#include "TitleScene.h"

// ════════════════════════════════════════════════════════════════════
// 名前からシーンを作る
//   ここがファクトリーの肝
//   シーンを増やしたら、ここに1つ足す
//
//   知らない名前は nullptr
//     落とさない。呼んだ側がログを出して続ける
// ════════════════════════════════════════════════════════════════════
std::unique_ptr<Scene> SceneFactory::CreateScene(const std::string& sceneName) {

	if (sceneName == SceneName::kTitle) {
		return std::make_unique<TitleScene>();
	}

	if (sceneName == SceneName::kGame) {
		return std::make_unique<GameScene>();
	}

	if (sceneName == SceneName::kResult) {
		return std::make_unique<ResultScene>();
	}

	return nullptr;
}