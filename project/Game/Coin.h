#pragma once

#include <string>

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
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "Coin"; }

	// ───── 自分固有の機能 ─────

	/// <summary>拾ったときに入る点数</summary>
	int GetValue() const { return value_; }
	void SetValue(int value) { value_ = value; }

	/// <summary>拾われたときに知らせる名前</summary>
	///   処理そのものではなく名前を持つので、ファイルに保存できる
	const std::string& GetEventName() const { return eventName_; }
	void SetEventName(const std::string& name) { eventName_ = name; }


private:
	int value_ = 100;

	// 拾われたときに知らせる名前
	//   空にすると、誰にも届かない（消えるだけになる）
	std::string eventName_ = "CoinCollected";
};