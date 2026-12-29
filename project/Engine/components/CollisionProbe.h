#pragma once

#include <string>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 当たり判定の確認用コンポーネント
//   Enter / Stay / Exit が何回呼ばれたかを数えて、インスペクタに出す
//
//   目的
//     当たり判定は目に見えないので、「呼ばれているか」を目で確かめる手段が要る
//     デバッガを止めずに確認できるようにする
//
//   LifecycleProbe と同じ役割
//     確認が済んだら外してよい。ゲームの部品ではない
// ════════════════════════════════════════════════════════════════════
class CollisionProbe : public Component {
public:
	// ───── Component の実装 ─────
	void OnCollisionEnter(GameObject& other) override;
	void OnCollisionStay(GameObject& other) override;
	void OnCollisionExit(GameObject& other) override;

	void DrawInspector() override;
	const char* GetTypeName() const override { return "CollisionProbe"; }

private:
	// 呼ばれた回数
	int enterCount_ = 0;
	int stayCount_ = 0;
	int exitCount_ = 0;

	// 最後に触れた相手の名前
	//   GameObject* で持つと、相手が消えたときに解放済みの場所を指す
	//   表示したいのは名前だけなので、文字列としてコピーしておく
	std::string lastOtherName_;

	// 当たった瞬間に自分を消すか
	//   「通知の中でオブジェクトを破棄しても壊れない」ことの確認に使う
	bool destroyOnEnter_ = false;
};