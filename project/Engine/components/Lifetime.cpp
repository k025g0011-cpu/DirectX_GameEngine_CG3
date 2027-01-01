#include "Lifetime.h"

#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 更新
//   GameObject::Update() から毎フレーム呼ばれる
// ════════════════════════════════════════════════════════════════════
void Lifetime::Update() {

	// 経過秒は自分で取りに行く（シーンから渡してもらう必要がない）
	remaining_ -= GetContext().gameTime->GetDeltaTime();

	if (remaining_ > 0.0f) {
		return;
	}

	// ────────────────────────────────────────────────────────────────
	// 寿命が尽きた
	//   ここでやるのは印を付けることだけ
	//     この関数は Scene::Update() の ③ の中から呼ばれているので、
	//     その場で配列から外すと走査が壊れる
	//   実際に消えるのは、同じ Update() の ⑤
	// ────────────────────────────────────────────────────────────────
	GetOwner()->Destroy();
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void Lifetime::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::Text("残り %.2f / %.2f 秒", remaining_, duration_);

	//   0 で割らないよう先に確かめる。duration_ はここから 0 にできるため
	const float progress = (duration_ > 0.0f) ? (remaining_ / duration_) : 0.0f;
	ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), "");

	ImGui::DragFloat("寿命 (秒)", &duration_, 0.1f, 0.0f, 60.0f, "%.1f");

	if (ImGui::Button("数え直す")) {
		remaining_ = duration_;
	}

	ImGui::SameLine();
	if (ImGui::Button("いま消す")) {
		GetOwner()->Destroy();
	}

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   残り時間は書かない。読み戻したら最初から数え直すのが自然
//   Restart を通すので、duration_ と remaining_ がずれることがない
// ════════════════════════════════════════════════════════════════════
void Lifetime::Serialize(Json& out) const {

	out["duration"] = duration_;
}

void Lifetime::Deserialize(const Json& in) {

	Restart(in.value("duration", duration_));
}