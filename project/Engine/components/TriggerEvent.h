#pragma once

#include <string>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 触れたら、預かった処理を呼ぶだけのコンポーネント
//   ゴール、ダメージゾーン、チェックポイント、会話のきっかけ
//   「何が起きるか」は、この中には書かない
//
//   相手は見ない
//     当たる相手はコライダーのレイヤーで絞る
//
//   BoxCollider の「すり抜ける（トリガー）」と組で使う
//     外し忘れると、壁のように押し返してくる
// ════════════════════════════════════════════════════════════════════
class TriggerEvent : public Component {
public:
	// ───── Component の実装 ─────
	void OnCollisionEnter(GameObject& other) override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "TriggerEvent"; }

	// ───── 自分固有の機能 ─────

	/// <summary>触れられたときに知らせる名前</summary>
	const std::string& GetEventName() const { return eventName_; }
	void SetEventName(const std::string& name) { eventName_ = name; }

	/// <summary>1回だけ反応するか</summary>
	///   false にすると、離れてもう一度触れるたびに呼ばれる
	bool IsOnce() const { return isOnce_; }
	void SetOnce(bool once) { isOnce_ = once; }

private:
	// 触れられたときに知らせる名前
	//   置いた場所ごとに付け替えて使う（"GoalReached" など）
	std::string eventName_ = "TriggerEntered";

	// 既定は1回だけ
	//   ゴールや宝箱のほうが多い。繰り返したいときだけ外す
	bool isOnce_ = true;

	// もう呼んだか
	bool hasFired_ = false;
};