#include "TriggerEvent.h"

#ifdef USE_IMGUI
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

	if (onEntered_) {
		onEntered_();
	}
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void TriggerEvent::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::Checkbox("1回だけ", &isOnce_);

	ImGui::TextDisabled("%s", hasFired_ ? "反応済み" : "まだ反応していない");

	ImGui::TextDisabled("%s",
		onEntered_ ? "触れたときの処理：設定済み" : "触れたときの処理：なし");

#endif
}