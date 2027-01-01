#include "TriggerEvent.h"
#include "Scene.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "EditorField.h"
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 触れた瞬間
//   Enter は「前フレームに無くて今フレームにある組」なので、
//   重なり続けている間は呼ばれない
//   ただし、離れてもう一度入ると、また Enter になる
//     だから「1回だけ」は自分で覚えておく必要がある
// ════════════════════════════════════════════════════════════════════
void TriggerEvent::OnCollisionEnter(GameObject&) {

	if (isOnce_ && hasFired_) {
		return;
	}

	hasFired_ = true;

	if (Scene* scene = GetOwner()->GetScene()) {

		GameEvent event{};
		event.name = eventName_;
		event.sender = GetOwner();

		scene->GetEvents().Send(event);
	}
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void TriggerEvent::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::Checkbox("1回だけ", &isOnce_);

	EditorField::InputText("イベント名", eventName_);

	ImGui::TextDisabled("%s", hasFired_ ? "反応済み" : "まだ反応していない");

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   hasFired_ は書かない
//     「もう反応したか」は、その回の遊びの途中経過でしかない
//     保存すると、次に読み込んだとき最初から反応しないゴールになる
// ════════════════════════════════════════════════════════════════════
void TriggerEvent::Serialize(Json& out) const {

	out["eventName"] = eventName_;
	out["isOnce"] = isOnce_;
}

void TriggerEvent::Deserialize(const Json& in) {

	eventName_ = in.value("eventName", eventName_);
	isOnce_ = in.value("isOnce", isOnce_);
}