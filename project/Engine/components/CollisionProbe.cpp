#include "CollisionProbe.h"

#include "GameObject.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 当たった瞬間
// ════════════════════════════════════════════════════════════════════
void CollisionProbe::OnCollisionEnter(GameObject& other) {

	++enterCount_;
	lastOtherName_ = other.GetName();

	if (destroyOnEnter_) {
		//   ここで消しても、実際に消えるのはフレーム末尾の回収のとき
		GetOwner()->Destroy();
	}
}

// ════════════════════════════════════════════════════════════════════
// 当たっている間
// ════════════════════════════════════════════════════════════════════
void CollisionProbe::OnCollisionStay(GameObject& other) {

	++stayCount_;
	lastOtherName_ = other.GetName();
}

// ════════════════════════════════════════════════════════════════════
// 離れた瞬間
// ════════════════════════════════════════════════════════════════════
void CollisionProbe::OnCollisionExit(GameObject& other) {

	++exitCount_;
	lastOtherName_ = other.GetName();
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void CollisionProbe::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::Text("Enter : %d", enterCount_);
	ImGui::Text("Stay  : %d", stayCount_);
	ImGui::Text("Exit  : %d", exitCount_);

	if (lastOtherName_.empty()) {
		ImGui::TextDisabled("最後の相手 : なし");
	} else {
		ImGui::Text("最後の相手 : %s", lastOtherName_.c_str());
	}

	ImGui::Separator();

	ImGui::Checkbox("当たったら自分を消す", &destroyOnEnter_);

	if (ImGui::Button("数をリセット")) {
		enterCount_ = 0;
		stayCount_ = 0;
		exitCount_ = 0;
		lastOtherName_.clear();
	}

#endif
}