#include "Editor.h"

#include "AssetDatabase.h" // AssetEntry / AssetType / GetTypeName を使う
#include "CameraComponent.h"
#include "DirectXCommon.h"
#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"
#include "ImGuiManager.h"
#include "PrimitiveDrawer.h"
#include "Scene.h"
#include "WinApp.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	/// <summary>ヒエラルキーでオブジェクトを掴むときの小包の名前（32文字まで）</summary>
	///   GameObject はアセットではないので、AssetPayload には置かずここで持つ
	constexpr const char* kGameObjectPayload = "GAMEOBJECT";

	// シーンの保存先
	//   いまは1つだけ。複数扱えるようにするのは、必要になってから
	constexpr const char* kScenePath = "Scenes/stage1.json";

	// ────────────────────────────────────────────────────────────────
	// 基準グリッド（Blender の床グリッド相当）
	//   GameScene から移してきた。エディタの備品なのでここが持つ
	//   クラスのメンバにしていないのは、使うのが DrawEditorGizmos だけで、
	//   外から見える必要が無いため。いじれるようにしたくなったらメンバへ移す
	// ────────────────────────────────────────────────────────────────
	constexpr int32_t kGridHalfCount = 30;     // 中心から何マス伸ばすか
	constexpr float   kGridSpacing = 1.0f;     // 1マスの大きさ

	constexpr Vector4 kGridColor{ 0.35f, 0.35f, 0.35f, 1.0f };   // ふつうのマス目
	constexpr Vector4 kAxisXColor{ 0.75f, 0.25f, 0.25f, 1.0f };  // X 軸（赤）
	constexpr Vector4 kAxisYColor{ 0.25f, 0.65f, 0.35f, 1.0f };  // Y 軸（緑）
	constexpr Vector4 kAxisZColor{ 0.25f, 0.45f, 0.80f, 1.0f };  // Z 軸（青）

	/// <summary>アセットの種類に対応する小包の名前。ドラッグできないなら nullptr</summary>
	const char* GetPayloadType(AssetType type) {
		switch (type) {
		case AssetType::Model:   return AssetPayload::kModel;
		case AssetType::Texture: return AssetPayload::kTexture;
		default:                 return nullptr;   // シーン・サウンドは今のところ掴めない
		}
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void Editor::Initialize(const EngineContext& context) {

	context_ = &context;

	// ════════════════════════════════════════
	// ImGui が無いビルドにはタブが無いので、ビューを切り替える手段がない
	//   ゲームとして配る構成なので、ゲームカメラ固定にする
	//   これで DrawEditorGizmos も DrawGizmos も自動的に出なくなる
	//     （どちらも ViewMode::Edit のときだけ描く条件になっている）
	// ════════════════════════════════════════
	if (!ImGuiManager::IsEnabled()) {
		viewMode_ = ViewMode::Game;
	}

	// ════════════════════════════════════════
	// 編集用のカメラ
	// ════════════════════════════════════════
	debugCamera_.Initialize(context.input,
		context.winApp->GetClientWidth(), context.winApp->GetClientHeight());

	// ════════════════════════════════════════
	// ビュー用のオフスクリーン（編集用とゲーム用で2枚）
	//   クリア色を変えておくと、どちらを見ているか一目で分かる
	// ════════════════════════════════════════
	RenderTexture::Desc desc{};
	desc.width = context.winApp->GetClientWidth();
	desc.height = context.winApp->GetClientHeight();
	desc.useDepth = true;

	desc.clearColor = { 0.0f, 0.0f, 0.0f, 1.0f };   // 編集：暗いグレー
	editRenderTexture_.Initialize(context.dxCommon, desc);

	desc.clearColor = { 0.0f, 0.0f, 0.0f, 1.0f };     // ゲーム：青
	gameRenderTexture_.Initialize(context.dxCommon, desc);
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   ドックスペースを発行してから各パネルを描き、
//   そのあとでドロップ位置を判定する
// ════════════════════════════════════════════════════════════════════
void Editor::Update() {

#ifdef USE_IMGUI
	layout_.Update();       // ① ホストウィンドウとドックスペースを発行する
	DrawViewPanel();        // ② ここで viewMode_ と isViewHovered_ が決まる
	DrawToolbar();
	DrawAssetPanel();

	//   ③ 各パネルの実際の矩形が確定してから、ドロップ位置を判定する
	//      矩形は Begin のあとにしか分からないので、パネルを描く前には判定できない
	ImportDroppedFiles();
#endif

	// 編集タブの画像の上にマウスがあるときだけ、カメラ操作を受け付ける
	debugCamera_.SetInputEnabled(viewMode_ == ViewMode::Edit && isViewHovered_);
	//   編集カメラにはスケールしていない経過秒数を渡す
	//     ゲームを一時停止しても、速度を 0.5 倍にしても、
	//     カメラの操作感だけは変わらないほうがよい
	debugCamera_.Update(context_->gameTime->GetUnscaledDeltaTime());
}

// ════════════════════════════════════════════════════════════════════
// いま描くべき描画先
// ════════════════════════════════════════════════════════════════════
RenderTexture& Editor::GetActiveRenderTexture() {
	return (viewMode_ == ViewMode::Edit) ? editRenderTexture_ : gameRenderTexture_;
}

// ════════════════════════════════════════════════════════════════════
// 今のカメラの行列一式
//   3つ別々に取ると「別のカメラのものを混ぜる」事故が起きうるので、
//   ここで1回にまとめて渡す
//
//   ゲームビューでも、シーンにカメラが置かれていなければ編集カメラで代用する
//     真っ暗な画面より、見えているほうが原因に気づきやすい
// ════════════════════════════════════════════════════════════════════
CameraData Editor::GetCameraData() const {

	//   シーンに置かれたカメラを探す。1フレームに1回だけ
	CameraComponent* gameCamera =
		(scene_ != nullptr) ? scene_->GetMainCamera() : nullptr;

	CameraData camera{};

	if (viewMode_ == ViewMode::Game && gameCamera != nullptr) {

		camera.viewMatrix = gameCamera->GetViewMatrix();
		camera.projectionMatrix = gameCamera->GetProjectionMatrix();
		camera.viewProjectionMatrix = gameCamera->GetViewProjectionMatrix();

		//   親子付けされていても、ワールド座標はカメラ側が計算済み
		camera.worldPosition = gameCamera->GetWorldPosition();

	} else {

		camera.viewMatrix = debugCamera_.GetViewMatrix();
		camera.projectionMatrix = debugCamera_.GetProjectionMatrix();
		camera.viewProjectionMatrix = debugCamera_.GetViewProjectionMatrix();
		camera.worldPosition = debugCamera_.GetWorldPosition();
	}

	return camera;
}

// ════════════════════════════════════════════════════════════════════
// ツールバー（再生・コマ送り・速度・fps）
// ════════════════════════════════════════════════════════════════════
void Editor::DrawToolbar() {
#ifdef USE_IMGUI

	if (layout_.BeginPanel(EditorPanel::Toolbar)) {

		GameTime* gameTime = context_->gameTime;
		const bool isPaused = gameTime->IsPaused();

		// ───── 再生 / 一時停止（状態で表示が入れ替わる1つのボタン） ─────
		if (ImGui::Button(isPaused ? "再生" : "一時停止", ImVec2(90.0f, 0.0f))) {
			gameTime->SetPaused(!isPaused);
		}

		// ───── コマ送り（一時停止中だけ押せる） ─────
		ImGui::SameLine();
		ImGui::BeginDisabled(!isPaused);
		if (ImGui::Button("コマ送り", ImVec2(90.0f, 0.0f))) {
			gameTime->RequestStep();
		}
		ImGui::EndDisabled();

		// ───── 速度 ─────
		ImGui::SameLine();
		ImGui::SetNextItemWidth(120.0f);
		float timeScale = gameTime->GetTimeScale();
		if (ImGui::DragFloat("速度", &timeScale, 0.01f, 0.0f, 3.0f, "%.2f")) {
			gameTime->SetTimeScale(timeScale);
		}

		// ───── レイアウト初期化 ─────
		//   パネルを重ねたり動かしすぎて戻せなくなったときの脱出口
		//   予約だけして、実際の組み直しは次のフレームの layout_.Update() が行う
		ImGui::SameLine();
		if (ImGui::Button("レイアウト初期化", ImVec2(130.0f, 0.0f))) {
			layout_.RequestResetLayout();
		}

		// ───── シーンの保存と読み込み ─────
		//   読み込みは予約だけ。実際に入れ替わるのは次の更新の最後
		ImGui::SameLine();
		ImGui::BeginDisabled(scene_ == nullptr);

		if (ImGui::Button("シーン保存", ImVec2(100.0f, 0.0f))) {
			scene_->SaveToFile(kScenePath);
		}

		ImGui::SameLine();
		if (ImGui::Button("シーン読込", ImVec2(100.0f, 0.0f))) {
			scene_->RequestLoad(kScenePath);
		}

		ImGui::EndDisabled();

		// ───── 表示の切り替え ─────
		//   見た目を確認するたびに使うので、パネルの奥ではなく常に見える場所に置く
		//   Checkbox は参照を直接書き換える。連動する処理が無いので関数を通さなくてよい
		ImGui::SameLine();
		ImGui::Checkbox("グリッド", &showGrid_);
		ImGui::SameLine();
		ImGui::Checkbox("ギズモ", &showGizmos_);

		// ───── fps（右端に寄せる） ─────
		ImGui::SameLine();
		const float fpsWidth = ImGui::CalcTextSize("000.0 fps").x;
		ImGui::SetCursorPosX(
			ImGui::GetWindowWidth() - fpsWidth - ImGui::GetStyle().WindowPadding.x);
		ImGui::AlignTextToFramePadding();
		ImGui::Text("%.1f fps", gameTime->GetFPS());
	}
	layout_.EndPanel();

#endif
}

// ════════════════════════════════════════════════════════════════════
// 基準グリッドと座標軸
//   GameScene::DrawGrid から移してきた
//
//   PrimitiveDrawer は線を溜めるだけなので、ここを呼んでもパイプラインは
//   切り替わらない。Reset と Draw の間であればどこで呼んでもよい
//
//   #ifdef USE_IMGUI は付けない
//     ImGui の機能を一切使っていないため。表示の判定も自前の bool で済む
// ════════════════════════════════════════════════════════════════════
void Editor::DrawEditorGizmos() {

	// ────────────────────────────────────────────────────────────────
	// ゲームビューはプレイヤーが見る画面なので、エディタの表示物は出さない
	//   チェックが入っていても、ゲームタブでは出ない
	// ────────────────────────────────────────────────────────────────
	if (!showGrid_ || viewMode_ != ViewMode::Edit) {
		return;
	}

	PrimitiveDrawer& drawer = *context_->primitiveDrawer;

	const float half = kGridHalfCount * kGridSpacing;

	for (int32_t n = -kGridHalfCount; n <= kGridHalfCount; ++n) {
		const float p = n * kGridSpacing;

		//   中央の1本だけ軸の色にする。原点の位置が一目で分かる
		drawer.DrawLine3d({ p, 0.0f, -half }, { p, 0.0f, half },
			(n == 0) ? kAxisZColor : kGridColor);
		drawer.DrawLine3d({ -half, 0.0f, p }, { half, 0.0f, p },
			(n == 0) ? kAxisXColor : kGridColor);
	}

	//   Y 軸だけは床に無いので、別に1本引く
	drawer.DrawLine3d({ 0.0f, 0.0f, 0.0f }, { 0.0f, half, 0.0f }, kAxisYColor);
}


// ════════════════════════════════════════════════════════════════════
// ビューのパネル
//   編集 / ゲーム のタブを出し、選ばれている方のテクスチャを表示する
// ════════════════════════════════════════════════════════════════════
void Editor::DrawViewPanel() {
#ifdef USE_IMGUI

	isViewHovered_ = false;

	if (layout_.BeginPanel(EditorPanel::View)) {

		if (ImGui::BeginTabBar("ViewTabs")) {

			// ───── 編集タブ（デバッグカメラ） ─────
			if (ImGui::BeginTabItem("編集")) {
				viewMode_ = ViewMode::Edit;

				// 編集タブでだけカメラ操作を受け付ける
				isViewHovered_ = DrawViewImage(editRenderTexture_);

				ImGui::EndTabItem();
			}

			// ───── ゲームタブ（ゲームカメラ） ─────
			if (ImGui::BeginTabItem("ゲーム")) {
				viewMode_ = ViewMode::Game;

				// 戻り値は使わない（ゲーム画面ではカメラを動かさない）
				DrawViewImage(gameRenderTexture_);

				ImGui::EndTabItem();
			}

			ImGui::EndTabBar();
		}
	}
	layout_.EndPanel();

#endif
}

// ════════════════════════════════════════════════════════════════════
// ドロップされたファイルの取り込み
//   アセットパネルの上に落とされたときだけ受け取る
// ════════════════════════════════════════════════════════════════════
void Editor::ImportDroppedFiles() {

	const std::vector<std::string>& droppedFiles = context_->winApp->GetDroppedFiles();

	// このフレームにドロップが無ければ何もしない
	//   メッセージも消さない（直前の結果を読む時間を残す）
	if (droppedFiles.empty()) {
		return;
	}

	const Vector2 dropPosition = context_->winApp->GetDropPosition();

	// ────────────────────────────────────────────────────────────────
	// アセットパネルの外なら取り込まない
	//   どこに落としたか分かるよう、座標も出しておく
	// ────────────────────────────────────────────────────────────────
	if (!layout_.IsInsidePanel(EditorPanel::Asset, dropPosition.x, dropPosition.y)) {
		lastImportMessage_ =
			"アセットパネルに落としてください ("
			+ std::to_string(static_cast<int>(dropPosition.x)) + ", "
			+ std::to_string(static_cast<int>(dropPosition.y)) + ")";
		return;
	}

	// ────────────────────────────────────────────────────────────────
	// 取り込む。拡張子が未対応なら Import() が false を返す
	// ────────────────────────────────────────────────────────────────
	uint32_t successCount = 0;
	for (const std::string& droppedFile : droppedFiles) {
		if (context_->assetDatabase->Import(droppedFile)) {
			++successCount;
		}
	}

	lastImportMessage_ =
		"取り込み " + std::to_string(successCount)
		+ " / " + std::to_string(droppedFiles.size()) + " 件";
}

void Editor::DrawAssetPanel() {
#ifdef USE_IMGUI
	// BeginPanel は戻り値に関係なく EndPanel と対にする（ImGui::Begin と同じ規則）
	if (!layout_.BeginPanel(EditorPanel::Asset)) {
		layout_.EndPanel();
		return;
	}

	AssetDatabase* assetDatabase = context_->assetDatabase;

	// ── 1段目：更新ボタンと件数 ───────────────────────────
	if (ImGui::Button("更新")) {
		assetDatabase->Refresh();
	}
	ImGui::SameLine();
	ImGui::Text("%u 件", assetDatabase->GetAssetCount());

	// ── 2段目：種類フィルタ ───────────────────────────────
	// 並び順は AssetType の値（Unknown=0 を「すべて」の位置に使う）
	static const char* kFilterNames[] = {
		"すべて", "モデル", "テクスチャ", "シーン", "サウンド", "マテリアル",
	};
	ImGui::SetNextItemWidth(140.0f);
	ImGui::Combo("種類", &assetTypeFilter_, kFilterNames, IM_ARRAYSIZE(kFilterNames));

	// ── 直近のドロップ結果 ────────────────────────────────
	if (!lastImportMessage_.empty()) {
		ImGui::TextDisabled("%s", lastImportMessage_.c_str());
	}

	ImGui::Separator();

	// ── 3段目：一覧 ───────────────────────────────────────
	const AssetType filterType = static_cast<AssetType>(assetTypeFilter_);
	AssetType previousType = AssetType::Unknown;
	bool isFirstRow = true;

	for (uint32_t i = 0; i < assetDatabase->GetAssetCount(); ++i) {
		const AssetEntry& asset = assetDatabase->GetAsset(i);

		// フィルタ（0 = すべて なので素通し）
		if (assetTypeFilter_ != 0 && asset.type != filterType) {
			continue;
		}

		// assets_ は種類→名前の順にソート済みなので、
		// 種類が変わった行だけ見出しを出せばグループ分けになる
		if (isFirstRow || asset.type != previousType) {
			if (!isFirstRow) {
				ImGui::Spacing();
			}
			ImGui::TextDisabled("%s", AssetDatabase::GetTypeName(asset.type));
			previousType = asset.type;
			isFirstRow = false;
		}

		// 同名で拡張子違い（cube.obj / cube.png）があり得るので ID を分ける
		ImGui::PushID(static_cast<int>(i));

		const std::string label = asset.name + asset.extension;
		const bool isSelected = (asset.path == selectedAssetPath_);

		ImGui::Indent();
		if (ImGui::Selectable(label.c_str(), isSelected)) {
			selectedAssetPath_ = asset.path;
		}

		// 直前のアイテム（= 上の Selectable）をドラッグ元にする
		if (const char* payloadType = GetPayloadType(asset.type)) {
			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {

				// 小包にパスを詰める。+1 は終端の '\0' の分
				ImGui::SetDragDropPayload(
					payloadType,
					asset.path.c_str(),
					asset.path.size() + 1);

				// ドラッグ中、カーソルに付いてくる見た目
				ImGui::Text("%s", label.c_str());

				ImGui::EndDragDropSource();
			}
		}

		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("%s", asset.path.c_str());
		}
		ImGui::Unindent();

		ImGui::PopID();
	}

	layout_.EndPanel();
#endif
}

// ════════════════════════════════════════════════════════════════════
// 1オブジェクトとその子を再帰で描く
// ════════════════════════════════════════════════════════════════════
void Editor::DrawObjectNode(GameObject* object) {
#ifdef USE_IMGUI

	const std::vector<GameObject*>& children = object->GetChildren();
	const bool hasChildren = !children.empty();

	ImGuiTreeNodeFlags flags =
		ImGuiTreeNodeFlags_OpenOnArrow |      // 矢印を押したときだけ開閉する
		ImGuiTreeNodeFlags_SpanAvailWidth |   // 行の端までクリック範囲にする
		ImGuiTreeNodeFlags_DefaultOpen;       // 最初から開いた状態で出す

	if (!hasChildren) {
		//   子が無いものは矢印を出さず、開閉もしない
		//   NoTreePushOnOpen を付けると TreePop が不要になる
		flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	}

	if (object->GetId() == selectedObjectId_) {
		flags |= ImGuiTreeNodeFlags_Selected;
	}

	//   ラベルではなくポインタを ID にする（同名でも区別できる）
	const bool opened =
		ImGui::TreeNodeEx(object, flags, "%s", object->GetName().c_str());

	//   行をクリックしたら選択する
		//     矢印を押して開閉しただけのときは選択を変えない
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
		selectedObjectId_ = object->GetId();
	}

	// ───── 右クリックメニュー ─────
	//   この場で消しても壊れない
	//     Destroy() は印を付けるだけで、children_ も gameObjects_ も変えない
	//     実際に消えるのは、次の Scene::Update() の ⑤
	//   子も一緒に消えるので、ここで子をたどる必要はない
	if (ImGui::BeginPopupContextItem()) {

		//   作る側なので、その場では実行しない
		if (ImGui::MenuItem("複製")) {
			pendingDuplicate_ = object;
		}

		if (ImGui::MenuItem("削除")) {
			object->Destroy();
		}

		ImGui::EndPopup();
	}

	// ───── ドラッグ元：このノードを掴めるようにする ─────
	if (ImGui::BeginDragDropSource()) {
		//   小包の中身は「どのオブジェクトか」を指すポインタ
		ImGui::SetDragDropPayload(kGameObjectPayload, &object, sizeof(GameObject*));
		//   ドラッグ中、カーソルに付いてくる見た目
		ImGui::Text("%s", object->GetName().c_str());
		ImGui::EndDragDropSource();
	}

	// ───── ドロップ先：ここに落とされたら、自分の子にする ─────
	if (ImGui::BeginDragDropTarget()) {
		if (const ImGuiPayload* payload =
			ImGui::AcceptDragDropPayload(kGameObjectPayload)) {

			//   小包にはポインタが入っているので、2回たどる
			GameObject* dropped = *static_cast<GameObject* const*>(payload->Data);

			//  この場で SetParent すると、走査中の children_ が変わって壊れる
			//    予約だけして、描き終わってから実行する
			pendingChild_ = dropped;
			pendingParent_ = object;
		}
		ImGui::EndDragDropTarget();
	}

	//   開いているときだけ子を描く
	//     葉ノードは NoTreePushOnOpen なので TreePop を呼んではいけない
	if (opened && hasChildren) {
		for (GameObject* child : children) {
			DrawObjectNode(child);
		}
		ImGui::TreePop();
	}

#endif
}

// ════════════════════════════════════════════════════════════════════
// オフスクリーンテクスチャを1枚表示する
//   縦横比を保ったまま、タブの中央に最大サイズで配置する
// ════════════════════════════════════════════════════════════════════
bool Editor::DrawViewImage(RenderTexture& renderTexture) {
#ifdef USE_IMGUI

	// タブの中で使える領域
	const ImVec2 available = ImGui::GetContentRegionAvail();

	// 縦横比を保ったまま、領域に収まる最大サイズを求める
	const float aspect = renderTexture.GetAspectRatio();

	float imageWidth = available.x;
	float imageHeight = imageWidth / aspect;

	if (imageHeight > available.y) {
		imageHeight = available.y;
		imageWidth = imageHeight * aspect;
	}

	// 領域が潰れているときは何もしない（ImGui がサイズ0でアサートする）
	if (imageWidth <= 1.0f || imageHeight <= 1.0f) {
		return false;
	}

	// 余白を半分ずつに分けて中央寄せ
	const ImVec2 imagePos = ImVec2(
		ImGui::GetCursorPosX() + (available.x - imageWidth) * 0.5f,
		ImGui::GetCursorPosY() + (available.y - imageHeight) * 0.5f);

	const ImVec2 imageSize = ImVec2(imageWidth, imageHeight);

	// ① 絵を描く
	ImGui::SetCursorPos(imagePos);
	ImTextureID textureId = (ImTextureID)renderTexture.GetSrvGpuHandle().ptr;
	ImGui::Image(textureId, imageSize);

	// ② 同じ場所に透明ボタンを重ねて、操作判定を取る
	ImGui::SetCursorPos(imagePos);
	ImGui::InvisibleButton("##view", imageSize,
		ImGuiButtonFlags_MouseButtonLeft |
		ImGuiButtonFlags_MouseButtonRight |
		ImGuiButtonFlags_MouseButtonMiddle);

	return (ImGui::IsItemHovered() || ImGui::IsItemActive())
		&& !ImGui::GetIO().WantTextInput;

#else
	(void)renderTexture;
	return false;
#endif
}

// ════════════════════════════════════════════════════════════════════
// いま選んでいるオブジェクト
//   ID から毎回引き直す
//     ポインタで持つと、破棄されたときに住所だけが残って落ちる
//   FindById は 0 に対して nullptr を返すので、未選択もそのまま扱える
// ════════════════════════════════════════════════════════════════════
GameObject* Editor::GetSelectedObject() const {

	//   SetScene より前に呼ばれても落ちないようにしておく
	if (scene_ == nullptr) {
		return nullptr;
	}

	return scene_->FindById(selectedObjectId_);
}

// ════════════════════════════════════════════════════════════════════
// オブジェクト一覧と詳細
//   オブジェクトやコンポーネントが増えても、このコードは変わらない
// ════════════════════════════════════════════════════════════════════
void Editor::DrawObjectPanels() {
#ifdef USE_IMGUI

	//   シーンがまだ無ければ描くものが無い
	//     SetScene より前に呼ばれても落ちないようにしておく
	if (scene_ == nullptr) {
		return;
	}

	//   一覧をシーンに訊く。回すだけなので span で受ける
	const std::span<const std::unique_ptr<GameObject>> gameObjects =
		scene_->GetGameObjects();

	// ───────────────────────────────────────
	// オブジェクト一覧
	// ───────────────────────────────────────
	if (layout_.BeginPanel(EditorPanel::Hierarchy)) {

		// ───── オブジェクトを追加 ─────
		//   中身は空。何を足すかは「コンポーネントを追加」で決める
		//   幅に -1 を渡すと、使える幅いっぱいになる
		if (ImGui::Button("オブジェクトを追加", ImVec2(-1.0f, 0.0f))) {
			requestCreateObject_ = true;
		}

		ImGui::Separator();

		// ───── シーンのルート ─────
		//   ここに落とすと親が外れる（Unity の Hierarchy と同じ感覚）
		if (ImGui::Selectable("DD シーン DD")) {
			selectedObjectId_ = 0;   // 何も選んでいない状態に戻す
		}

		if (ImGui::BeginDragDropTarget()) {
			if (const ImGuiPayload* payload =
				ImGui::AcceptDragDropPayload(kGameObjectPayload)) {

				pendingChild_ = *static_cast<GameObject* const*>(payload->Data);
				pendingParent_ = nullptr;   // 親なしにする
			}
			ImGui::EndDragDropTarget();
		}
		ImGui::Separator();

		//   ルート（親を持たないもの）だけを起点に描く
		//     子は DrawObjectNode が再帰でたどるので、ここでは触らない
		for (const std::unique_ptr<GameObject>& gameObject : gameObjects) {
			if (gameObject->GetParent() == nullptr) {
				DrawObjectNode(gameObject.get());
			}
		}

		ImGui::Separator();
		ImGui::Text("合計 : %zu", gameObjects.size());
	}
	layout_.EndPanel();

	// ───────────────────────────────────────
	// 予約されていた親子の変更を実行する
	//   走査が終わったこの位置なら、children_ を書き換えても安全
	//   輪になる操作は SetParent が弾くので、ここでは確認しない
	// ───────────────────────────────────────
	if (pendingChild_ != nullptr) {
		pendingChild_->SetParent(pendingParent_);
		pendingChild_ = nullptr;
		pendingParent_ = nullptr;
	}

	// ───────────────────────────────────────
	// 予約されていたオブジェクトの追加を実行する
	//   走査が終わったこの位置なら、gameObjects_ が伸びても安全
	// ───────────────────────────────────────
	if (requestCreateObject_) {

		requestCreateObject_ = false;

		GameObject* created = scene_->CreateGameObject("GameObject");

		//   編集カメラが見ている場所に置く
		//     原点に置くと、遠くを見ているときに画面の外で生まれる
		created->GetTransform().translate = debugCamera_.GetTarget();

		//   作った直後は、そのまま設定を始めたいはず
		selectedObjectId_ = created->GetId();
	}

	// ───────────────────────────────────────
		// 予約されていた複製を実行する
		// ───────────────────────────────────────
	if (pendingDuplicate_ != nullptr) {

		GameObject* copied = scene_->DuplicateGameObject(*pendingDuplicate_);

		selectedObjectId_ = copied->GetId();

		pendingDuplicate_ = nullptr;
	}

	// ───────────────────────────────────────
	// 詳細
	// ───────────────────────────────────────
	if (layout_.BeginPanel(EditorPanel::Inspector)) {

		//   破棄されていれば nullptr が返るので、ここで自動的に未選択に戻る
		GameObject* selectedObject = GetSelectedObject();

		if (selectedObject != nullptr) {
			// ここだけ。中身は GameObject と各コンポーネントが描く
			selectedObject->DrawInspector();
		} else {
			ImGui::TextDisabled("(未選択)");
		}
	}
	layout_.EndPanel();

#endif
}