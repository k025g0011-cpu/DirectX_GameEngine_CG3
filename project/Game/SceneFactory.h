#pragma once

#include "AbstractSceneFactory.h"

// ════════════════════════════════════════════════════════════════════
// このゲーム用のシーン工場
//   このゲームの全シーンを知っている、唯一の場所
//
//   ここに集めることで、シーン同士が互いを知らなくて済む
//     前は タイトル → ゲーム → リザルト → タイトル と輪になっていた
//     いまは 各シーン → Scene（抽象）だけ
// ════════════════════════════════════════════════════════════════════
class SceneFactory : public AbstractSceneFactory {
public:
	std::unique_ptr<Scene> CreateScene(const std::string& sceneName) override;
};