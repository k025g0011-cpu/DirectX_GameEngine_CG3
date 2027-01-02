#pragma once

#include <memory>
#include <string>

class Scene;

// ════════════════════════════════════════════════════════════════════
// シーンを作る工場（概念）
//   「名前を渡すと、シーンが返る」ということだけを決める
//   どんな名前があるかは、このゲーム用の工場が決める
//
//   これがエンジンとゲームの境目
//     エンジンは TitleScene も GameScene も知らない
//     知っているのは「誰かが名前からシーンを作れる」ということだけ
//
//   純粋仮想関数しか無いので .cpp は要らない
// ════════════════════════════════════════════════════════════════════
class AbstractSceneFactory {
public:
	//   unique_ptr で持たれるので仮想デストラクタは必須
	virtual ~AbstractSceneFactory() = default;

	/// <summary>名前からシーンを作る</summary>
	///   まだ Initialize していないものを返す（渡す側が初期化する）
	/// <returns>作ったシーン。知らない名前なら nullptr</returns>
	virtual std::unique_ptr<Scene> CreateScene(const std::string& sceneName) = 0;
};