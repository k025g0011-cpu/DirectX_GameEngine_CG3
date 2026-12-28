#include "InspectorWidgets.h"

#include "AssetDatabase.h"   // AssetPayload::kModel
#include "EngineContext.h"
#include "Model.h"
#include "ModelManager.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// モデルを割り当てる枠
// ════════════════════════════════════════════════════════════════════
void DrawModelSlot(const EngineContext& context, Model*& model, std::string& modelPath) {
#ifdef USE_IMGUI

	ImGui::TextDisabled("モデル");

	//   表示文字はパス。コードから直接 Model* を渡された場合はパスが無い
	const char* label =
		!modelPath.empty() ? modelPath.c_str()
		: (model != nullptr ? "(コードで設定)" : "(未設定)");

	//   ラベルが変わっても ID が変わらないように、ID を固定する
	ImGui::PushID("model");
	ImGui::Button(label, ImVec2(-1.0f, 0.0f));   // 押しても何も起きない。ドロップ先の枠
	ImGui::PopID();

	//   直前のアイテム（＝上のボタン）をドロップ先にする
	if (ImGui::BeginDragDropTarget()) {

		//   名前が一致したときだけ中身が返る。違う種類なら nullptr
		if (const ImGuiPayload* payload =
			ImGui::AcceptDragDropPayload(AssetPayload::kModel)) {

			//   小包の中身は '\0' 終端の文字列
			const std::string droppedPath = static_cast<const char*>(payload->Data);

			//   読み込みに失敗したら今のモデルを保つ（画面から消えない方が親切）
			if (Model* loaded = context.modelManager->Load(droppedPath)) {
				model = loaded;
				modelPath = droppedPath;
			}
		}

		ImGui::EndDragDropTarget();   // Begin が true のときだけ呼ぶ
	}

#else
	(void)context;
	(void)model;
	(void)modelPath;
#endif
}