#include "GameObject.h"

#include "ComponentRegistry.h"
#include "EngineContext.h"
#include "JsonUtility.h"
#include <algorithm>   // std::remove
#include <string>

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	/// <summary>2つのクォータニオンが「同じ値か」を調べる</summary>
	///   「同じ向きか」ではなく「書き換えられていないか」を見たいので、
	///   許容誤差を入れずに厳密に比べるのが正しい
	///     誤差を許すと、わずかに回されたときに表示が更新されなくなる
	bool IsSameQuaternion(const Quaternion& a, const Quaternion& b) {
		return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 初期化
//   id は Scene が採番して渡す。ここで1回だけ決まり、以後変わらない
// ════════════════════════════════════════════════════════════════════
void GameObject::Initialize(const EngineContext& context, const std::string& name, uint32_t id) {
	context_ = &context;
	name_ = name;
	id_ = id;
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   自分では何もせず、コンポーネントに配るだけ
// ════════════════════════════════════════════════════════════════════
void GameObject::Update() {
	//   動けないときも、ここで抜けてはいけない
	//     止まった瞬間に OnDisable を配る必要があるため
	const bool running = IsRunnable();

	for (const std::unique_ptr<Component>& component : components_) {

		//   持ち主の事情と、自分の事情の両方を満たしたときだけ動く
		const bool shouldRun = running && component->IsEnabled();

		//   前回と変わっていれば、この中で OnEnable / OnDisable が呼ばれる
		component->ApplyRunningState(shouldRun);

		if (shouldRun) {
			component->Update();
		}
	}

	//   取り外しの印が付いたものを、走査を抜けてから取り除く
	RemoveMarkedComponents();
}

// ════════════════════════════════════════════════════════════════════
// 後更新
//   Update と当たり判定が全部終わってから呼ばれる
//   Draw と同じく、自分では何もせずコンポーネントに配るだけ
//
//   入口で return してよい理由
//     有効/無効の切り替わり（OnEnable / OnDisable）は Update がすでに配った
//     ここは Draw と同じ「配るだけ」の立場なので、止まっていれば何もしない
// ════════════════════════════════════════════════════════════════════
void GameObject::LateUpdate() {
	if (!IsRunnable()) {
		return;
	}

	for (const std::unique_ptr<Component>& component : components_) {
		if (component->IsEnabled()) {
			component->LateUpdate();
		}
	}
}

// ════════════════════════════════════════════════════════════════════
// 描画
//   PreDraw と PostDraw の間で呼ばれる。値は変えない
// ════════════════════════════════════════════════════════════════════
void GameObject::Draw(const CameraData& camera) {
	if (!IsRunnable()) {
		return;
	}

	for (const std::unique_ptr<Component>& component : components_) {
		if (component->IsEnabled()) {
			component->Draw(camera);
		}
	}
}

// ════════════════════════════════════════════════════════════════════
// Transform からワールド行列を作る
//   座標変換の基本どおり Scale → Rotate → Translate の順
//
// 親の変換まで合成したワールド行列
//   親をさかのぼって掛けていく。親が無ければローカルがそのままワールド
// ════════════════════════════════════════════════════════════════════
Matrix4x4 GameObject::GetWorldMatrix() const {

	const Matrix4x4 local = GetLocalMatrix();

	if (parent_ == nullptr) {
		return local;
	}

	//   行ベクトル規約なので「自分が先、親が後」
	//     v × 自分 × 親 … と左から順に適用される
	return local * parent_->GetWorldMatrix();
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
//   Transform は手書き、それ以外は各コンポーネントに任せる
//   ここが「コンポーネント式にした見返り」そのもの
// ════════════════════════════════════════════════════════════════════
void GameObject::DrawInspector() {
#ifdef USE_IMGUI

	// ───── 名前とアクティブ ─────
	ImGui::Checkbox("##active", &isActive_);
	ImGui::SameLine();
	ImGui::Text("%s", name_.c_str());

	//   ID は変えられないので、薄い字で右に添えるだけ
	//     同名のオブジェクトが並んだとき、どれを見ているかの決め手になる
	ImGui::SameLine();
	ImGui::TextDisabled("(id %u)", id_);

	//   タグは付いているときだけ出す。付いていない行を無駄に増やさない
	if (!tag_.empty()) {
		ImGui::SameLine();
		ImGui::TextDisabled("[%s]", tag_.c_str());
	}

	//   親子になっていると同名・同構成のオブジェクトが並ぶので、
	//   どれを編集しているかを所属で示す
	if (parent_ != nullptr) {
		ImGui::SameLine();
		ImGui::TextDisabled("(親: %s)", parent_->GetName().c_str());
	}

	if (!children_.empty()) {
		ImGui::SameLine();
		ImGui::TextDisabled("(子 %d 個)", static_cast<int>(children_.size()));
	}

	//   自分はオンなのに、親が止まっていて動いていない状態を見せる
	//     チェックが入っているのに動かない、という混乱を防ぐ
	if (isActive_ && !IsActiveInHierarchy()) {
		ImGui::SameLine();
		ImGui::TextDisabled("(親が停止中)");
	}

	ImGui::Separator();

	// ───── Transform（コンポーネントではないので手書き） ─────
	if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {

		ImGui::DragFloat3("translate", &transform_.translate.x, 0.01f);

		// ────────────────────────────────────────────────────────────
		// 回転：内部は Quaternion、表示はオイラー角
		//   外から回転が変わったときだけ、表示用の角度を作り直す
		//     Rotator が回している / モデルから読み込んだ / コードで代入した
		//   自分がドラッグして書き込んだ値のままなら、作り直さない
		//     作り直すと、同じ向きでも別の角度の組が出てきて数字が飛ぶ
		// ────────────────────────────────────────────────────────────
		if (!IsSameQuaternion(transform_.rotate, editorEulerSource_)) {
			editorEuler_ = MakeEulerXYZFromQuaternion(transform_.rotate);
			editorEulerSource_ = transform_.rotate;
		}

		if (ImGui::DragFloat3("rotate", &editorEuler_.x, 0.01f)) {
			transform_.rotate = MakeRotateXYZQuaternion(editorEuler_);

			//   いま書き込んだ値を覚えておく。次のフレームで「変わっていない」と判断させる
			editorEulerSource_ = transform_.rotate;
		}

		ImGui::DragFloat3("scale", &transform_.scale.x, 0.01f);
	}

	// ───── 各コンポーネント ─────
	for (size_t i = 0; i < components_.size(); ++i) {
		Component* component = components_[i].get();

		// 同じラベル（"##enabled" など）が衝突しないよう番号で区別する
		ImGui::PushID(static_cast<int>(i));

		bool enabled = component->IsEnabled();
		if (ImGui::Checkbox("##enabled", &enabled)) {
			component->SetEnabled(enabled);
		}
		ImGui::SameLine();

		// ────────────────────────────────────────────────────────────
		// 自分たちで書いたものだけ、見出しに印を付ける
		//   エンジンの備品は数が多いので、全部に付けると逆に読みにくい
		//   「印が付いていない＝エンジンのもの」という読み方になる
		// ────────────────────────────────────────────────────────────
		std::string header = component->GetTypeName();

		if (context_ != nullptr && context_->componentRegistry != nullptr) {

			const std::string& category =
				context_->componentRegistry->FindCategory(header);

			if (category == ComponentCategory::kScript) {
				header += "   [" + category + "]";
			}
		}

		const bool opened = ImGui::CollapsingHeader(header.c_str());

		//   見出しを右クリックで取り外す
		//     印を付けるだけなので、この走査の最中に呼んでも壊れない
		//     ポップアップは見出しの直後に置く（開いた中身が「直前の項目」に
		//     なってしまわないようにするため）
		if (ImGui::BeginPopupContextItem()) {
			if (ImGui::MenuItem("削除")) {
				RemoveComponent(component);
			}
			ImGui::EndPopup();
		}

		if (opened) {
			component->DrawInspector();
		}

		ImGui::PopID();
	}

	// ────────────────────────────────────────────────────────────────
	// コンポーネントを追加
	//   走査を抜けたこの位置なら、components_ が伸びても壊れない
	//   どんな型があるかは知らない。レジストリに訊く
	// ────────────────────────────────────────────────────────────────
	ImGui::Separator();

	//   幅に -1 を渡すと「使える幅いっぱい」になる
	if (ImGui::Button("コンポーネントを追加", ImVec2(-1.0f, 0.0f))) {
		ImGui::OpenPopup("AddComponent");
	}

	//   BeginPopup 系は、true のときだけ EndPopup を呼ぶ
	if (ImGui::BeginPopup("AddComponent")) {

		const ComponentRegistry* registry = context_->componentRegistry;

		if (registry == nullptr) {
			ImGui::TextDisabled("(レジストリが設定されていません)");
		} else {

			//   分類が変わった行だけ見出しを出す
		//     登録順に並んでいるので、これだけでグループになる
		//     アセットパネルが種類で区切っているのと同じ手
			std::string previousCategory;
			bool isFirstEntry = true;

			for (const ComponentRegistry::Entry& entry : registry->GetEntries()) {

				if (isFirstEntry || entry.category != previousCategory) {

					//   最初の見出しの上には線を引かない
					if (!isFirstEntry) {
						ImGui::Separator();
					}

					ImGui::TextDisabled("%s", entry.category.c_str());

					previousCategory = entry.category;
					isFirstEntry = false;
				}

				// ────────────────────────────────────────────────
				// すでに付いている型は、灰色にして選べなくする
				//   登録名と GetTypeName() が同じ文字列であることが前提
				//   数はどちらも十数個なので、総当たりで十分
				// ────────────────────────────────────────────────
				bool alreadyHas = false;

				for (const std::unique_ptr<Component>& component : components_) {
					if (entry.typeName == component->GetTypeName()) {
						alreadyHas = true;
						break;
					}
				}

				//   見出しの下にぶら下がって見えるよう、1段下げる
				ImGui::Indent();

				//   第3引数は「チェックを付けるか」、第4引数は「選べるか」
				if (ImGui::MenuItem(entry.typeName.c_str(), nullptr, false, !alreadyHas)) {

					//   ここで初めて作られる
					//     *this ＝ いまインスペクタに出ているオブジェクト
					entry.create(*this);
				}

				ImGui::Unindent();
			}
		}

		ImGui::EndPopup();
	}


#endif
}

// ════════════════════════════════════════════════════════════════════
// デバッグ用の線
//   Draw と同じく、自分では何もせずコンポーネントに配るだけ
// ════════════════════════════════════════════════════════════════════
void GameObject::DrawGizmos(PrimitiveDrawer& drawer) const {
	if (!IsRunnable()) {
		return;
	}

	for (const std::unique_ptr<Component>& component : components_) {
		if (component->IsEnabled()) {
			component->DrawGizmos(drawer);
		}
	}
}

// ════════════════════════════════════════════════════════════════════
// このオブジェクト単体の変換（親を含まない）
// ════════════════════════════════════════════════════════════════════
Matrix4x4 GameObject::GetLocalMatrix() const {
	return MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);
}

// ════════════════════════════════════════════════════════════════════
// 書き出す
//   コンポーネントは「型名」と「その型固有の値」を並べる
//
//   "type" と "isEnabled" は、この関数が使う予約語
//     コンポーネント側で同じ名前を使わないこと（上書きされる）
// ════════════════════════════════════════════════════════════════════
void GameObject::Serialize(Json& out) const {

	out["name"] = name_;
	out["tag"] = tag_;
	out["isActive"] = isActive_;

	JsonUtility::WriteTransform(out, transform_);

	Json componentArray = Json::array();

	for (const std::unique_ptr<Component>& component : components_) {

		Json item;

		//   復元のときに、この名前で型を作る
		item["type"] = component->GetTypeName();
		item["isEnabled"] = component->IsEnabled();

		//   残りは、そのコンポーネント自身に書かせる
		component->Serialize(item);

		componentArray.push_back(item);
	}

	out["components"] = componentArray;
}

// ════════════════════════════════════════════════════════════════════
// 読み戻す
//   型名からコンポーネントを作り、そこへ値を流し込む
// ════════════════════════════════════════════════════════════════════
void GameObject::Deserialize(const Json& in) {

	name_ = in.value("name", name_);
	tag_ = in.value("tag", tag_);
	isActive_ = in.value("isActive", isActive_);

	JsonUtility::ReadTransform(in, transform_);

	// ────────────────────────────────────────────────────────────────
	// コンポーネント
	//   項目が無ければ、Transform だけのオブジェクトとして終わる
	// ────────────────────────────────────────────────────────────────
	if (!in.contains("components") || !in["components"].is_array()) {
		return;
	}

	//   Initialize より前に呼ばれると context_ が空
	if (context_ == nullptr) {
		return;
	}

	const ComponentRegistry* registry = context_->componentRegistry;

	if (registry == nullptr) {
		return;
	}

	for (const Json& item : in["components"]) {

		if (!item.contains("type") || !item["type"].is_string()) {
			continue;
		}

		// ────────────────────────────────────────────────────────
		// 名前から型を作る
		//   知らない名前は nullptr。登録し忘れか、別のゲームのファイル
		//   ここで落とさず飛ばすので、壊れたファイルでも起動できる
		// ────────────────────────────────────────────────────────
		Component* component =
			registry->Create(item["type"].get<std::string>(), *this);

		if (component == nullptr) {
			continue;
		}

		component->SetEnabled(item.value("isEnabled", true));

		//   残りは、そのコンポーネント自身に読ませる
		component->Deserialize(item);
	}
}


// ════════════════════════════════════════════════════════════════════
// 親を設定する
// ════════════════════════════════════════════════════════════════════
void GameObject::SetParent(GameObject* parent) {

	if (parent == this) {
		return;   // 自分自身は親にできない
	}

	// ────────────────────────────────────────────────────────────────
	// 自分の子孫を親にすると輪ができ、GetWorldMatrix が無限再帰する
	//   候補の親をさかのぼって、自分が出てきたら拒否する
	// ────────────────────────────────────────────────────────────────
	for (GameObject* ancestor = parent; ancestor != nullptr; ancestor = ancestor->parent_) {
		if (ancestor == this) {
			return;
		}
	}

	// ────────────────────────────────────────────────────────────────
	// いまの親の子リストから自分を外す
	// ────────────────────────────────────────────────────────────────
	if (parent_ != nullptr) {
		std::vector<GameObject*>& siblings = parent_->children_;
		siblings.erase(
			std::remove(siblings.begin(), siblings.end(), this), siblings.end());
	}

	// ────────────────────────────────────────────────────────────────
	// 新しい親に登録する
	// ────────────────────────────────────────────────────────────────
	parent_ = parent;

	if (parent_ != nullptr) {
		parent_->children_.push_back(this);
	}
}

// ════════════════════════════════════════════════════════════════════
// 破棄を予約する
//   ここでは印を付けるだけで、配列からは外さない
//     Update の走査中に呼ばれても壊れないようにするため
//   実際に取り除くのは Scene::Update() の最後
// ════════════════════════════════════════════════════════════════════
void GameObject::Destroy() {

	// すでに予約済みなら、子をもう一度たどる必要はない
	if (isDestroyed_) {
		return;
	}

	isDestroyed_ = true;

	// ────────────────────────────────────────────────────────────────
	// 子も一緒に消す
	//   親だけ消すと、親を失った子が宙に浮いたまま残る
	//   SetParent が輪を拒否しているので、この再帰は必ず止まる
	// ────────────────────────────────────────────────────────────────
	for (GameObject* child : children_) {
		child->Destroy();
	}
}

// ════════════════════════════════════════════════════════════════════
// 消えることを全コンポーネントに知らせる
//   Scene::RemoveDestroyedObjects から、配列から外す前に呼ばれる
//   IsEnabled() は見ない
//     止めてあった機能にも後始末はあるので、無効でも知らせる必要がある
// ════════════════════════════════════════════════════════════════════
void GameObject::NotifyDestroyed() {

	for (const std::unique_ptr<Component>& component : components_) {

		//   動いていたなら、先に OnDisable を配る
		//     止まっていたコンポーネントには何も起きない（中で弾かれる）
		component->ApplyRunningState(false);

		component->OnDestroy();
	}

}

// ════════════════════════════════════════════════════════════════════
// コンポーネントに取り外しの印を付ける
//   ここでは印だけ。実際に外すのは Update() の末尾
// ════════════════════════════════════════════════════════════════════
void GameObject::RemoveComponent(Component* component) {

	//   他のオブジェクトのコンポーネントを渡されても外さない
	//     外すと、相手の components_ と食い違った状態になる
	if (component == nullptr || component->owner_ != this) {
		return;
	}

	component->isRemoved_ = true;
}

// ════════════════════════════════════════════════════════════════════
// 印が付いたコンポーネントを取り除く
//   Update() の末尾から、走査が終わったあとに呼ばれる
// ════════════════════════════════════════════════════════════════════
void GameObject::RemoveMarkedComponents() {

	// ────────────────────────────────────────────────────────────────
	// ① 後始末を配る（まだ配列に居るうちに）
	//   OnDestroy の中でコンポーネントが足されても壊れないよう、添字で回す
	// ────────────────────────────────────────────────────────────────
	const size_t count = components_.size();

	for (size_t i = 0; i < count; ++i) {

		if (components_[i]->isRemoved_) {

			//   動いていたなら OnDisable → OnDestroy の順
			//     オブジェクトごと消えるときと同じ順番に揃える
			components_[i]->ApplyRunningState(false);
			components_[i]->OnDestroy();
		}
	}

	// ────────────────────────────────────────────────────────────────
	// ② 配列から外す
	//   unique_ptr が外れた時点でコンポーネントが片付く
	// ────────────────────────────────────────────────────────────────
	std::erase_if(components_, [](const std::unique_ptr<Component>& component) {
		return component->isRemoved_;
		});
}

// ════════════════════════════════════════════════════════════════════
// 接触を全コンポーネントに知らせる
//   無効なコンポーネントには知らせない（Update / Draw と同じ扱い）
// ════════════════════════════════════════════════════════════════════
void GameObject::NotifyCollision(CollisionPhase phase, GameObject& other) {

	for (const std::unique_ptr<Component>& component : components_) {

		if (!component->IsEnabled()) {
			continue;
		}

		//   呼ぶ窓口だけが違うので、ループと判定は共通にする
		switch (phase) {
		case CollisionPhase::Enter:
			component->OnCollisionEnter(other);
			break;

		case CollisionPhase::Stay:
			component->OnCollisionStay(other);
			break;

		case CollisionPhase::Exit:
			component->OnCollisionExit(other);
			break;
		}
	}
}