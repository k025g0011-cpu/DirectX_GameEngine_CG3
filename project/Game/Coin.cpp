#include "Coin.h"

#include "GameObject.h"
#include "Scene.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "EditorField.h"
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 触れた瞬間
//   相手が誰かは見ない
//     当たる相手はコライダーのレイヤーで絞ってある
//     ここで名前やタグを調べ直すと、絞り込みが2箇所に散らばる
//
//   引数名を書かないのは、使わないため（警告も出ない）
// ════════════════════════════════════════════════════════════════════
void Coin::OnCollisionEnter(GameObject&) {

	// ────────────────────────────────────────────────────────────────
	// 掲示板に知らせる
	//   誰が聞いているかは知らない。聞き役が1人もいなくても構わない
	// ────────────────────────────────────────────────────────────────
	if (Scene* scene = GetOwner()->GetScene()) {

		GameEvent event{};
		event.name = eventName_;
		event.sender = GetOwner();
		event.value = value_;

		scene->GetEvents().Send(event);
	}

	//   自分を消す
	//     ここでは印が付くだけ。実際に消えるのはフレームの最後
	//     だから、この行のあとも自分は生きている
	GetOwner()->Destroy();
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void Coin::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::DragInt("点数", &value_, 1.0f, 0, 100000);

	EditorField::InputText("イベント名", eventName_);

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
// ════════════════════════════════════════════════════════════════════
void Coin::Serialize(Json& out) const {

	out["value"] = value_;
	out["eventName"] = eventName_;
}

void Coin::Deserialize(const Json& in) {

	value_ = in.value("value", value_);
	eventName_ = in.value("eventName", eventName_);
}