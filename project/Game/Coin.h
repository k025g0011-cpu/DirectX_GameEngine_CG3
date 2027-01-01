#pragma once

#include <functional>
#include <utility>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 拾えるコイン
//   触れたら「点数を知らせて、自分を消す」だけを受け持つ
//
//   回転はここに書かない
//     Rotator がすでにある。付け足すだけで回る
//     1つのコンポーネントに1つの仕事、が基本
//
//   スコアの持ち主を知らない
//     GameScene を直接呼ぶと、このコインは他のゲームで使えなくなる
//     「拾われたときに呼んでほしい処理」を外から預かる形にする
// ════════════════════════════════════════════════════════════════════
class Coin : public Component {
public:
	// ───── Component の実装 ─────
	void OnCollisionEnter(GameObject& other) override;
	void DrawInspector() override;
	const char* GetTypeName() const override { return "Coin"; }

	// ───── 自分固有の機能 ─────

	/// <summary>拾ったときに入る点数</summary>
	int GetValue() const { return value_; }
	void SetValue(int value) { value_ = value; }

	/// <summary>拾われたときに呼んでほしい処理を預ける</summary>
	///   引数には value_ が渡される
	///   預けなければ、消えるだけで何も起きない
	void SetOnCollected(std::function<void(int)> callback) {
		onCollected_ = std::move(callback);
	}

private:
	int value_ = 100;

	// 拾われたときに呼ぶ処理。空なら何もしない
	std::function<void(int)> onCollected_;
};