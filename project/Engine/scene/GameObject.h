#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Component.h"
#include "MathUtility.h"   // Transform / Matrix4x4

struct EngineContext;

class Scene;

// ════════════════════════════════════════════════════════════════════
// シーンに置かれるオブジェクト
//   ・Transform は必ず持つ（直接メンバ）
//   ・それ以外の機能は Component を足して表現する
// ════════════════════════════════════════════════════════════════════
class GameObject {
public:
	/// <summary>初期化</summary>
	/// <param name="context">エンジンの道具。コンポーネントが借りる</param>
	/// <param name="name">ヒエラルキーに出る名前</param>
	/// <param name="id">シーンが採番した一意の番号。以後変わらない</param>
	void Initialize(const EngineContext& context, const std::string& name, uint32_t id);

	/// <summary>毎フレームの更新。全コンポーネントに配る</summary>
	void Update();

	/// <summary>Update と当たり判定のあとの更新。全コンポーネントに配る</summary>
	void LateUpdate();

	/// <summary>描画コマンドを積む。全コンポーネントに配る</summary>
	void Draw(const CameraData& camera);

	/// <summary>インスペクタに Transform と全コンポーネントを描く</summary>
	void DrawInspector();

	/// <summary>デバッグ用の線を全コンポーネントに積ませる</summary>
	void DrawGizmos(PrimitiveDrawer& drawer) const;

	// ────────────────────────────────────────────────────────────────
	// 保存と復元
	//   親子関係はここでは扱わない
	//     相手を指す必要があり、1つだけ見ても決められないため
	//     シーン全体の保存（I-3）で、番号の対応表を作って繋ぎ直す
	// ────────────────────────────────────────────────────────────────

	/// <summary>自分の中身を JSON に書き出す</summary>
	///   virtual にしないのは、GameObject を継承しない設計だから
	///   機能を足すのはコンポーネントの仕事
	void Serialize(Json& out) const;

	/// <summary>JSON から中身を組み立てる</summary>
	///   すでに付いているコンポーネントは外さない（上に足される）
	///   作りたてのオブジェクトに対して呼ぶのが前提
	void Deserialize(const Json& in);

	// ────────────────────────────────────────────────────────────────
	// コンポーネント
	// ────────────────────────────────────────────────────────────────

	/// <summary>コンポーネントを追加して、そのポインタを返す</summary>
	/// <typeparam name="T">Component の派生クラス</typeparam>
	/// <param name="args">T のコンストラクタにそのまま渡される引数</param>
	template <class T, class... Args>
	T* AddComponent(Args&&... args);

	/// <summary>指定した型のコンポーネントを探す。無ければ nullptr</summary>
	template <class T>
	T* GetComponent();

	template <class T>
	const T* GetComponent() const;

	/// <summary>指定した型のコンポーネントを全部集める</summary>
	///   戻り値ではなく引数に詰めるのは、毎フレーム呼ばれるため。
	///   呼ぶ側がループの外で1つ用意して使い回せば、メモリ確保が起きない
	/// <param name="result">結果の入れ物。中身は最初に空にされる</param>
	template <class T>
	void GetComponents(std::vector<T*>& result);

	/// <summary>指定した型を持っているか</summary>
	template <class T>
	bool HasComponent() const { return GetComponent<T>() != nullptr; }

	/// <summary>コンポーネントに取り外しの印を付ける</summary>
	///   その場では外れない。Update() の末尾でまとめて取り除かれる
	///     走査の最中に呼ばれても壊れないようにするため
	///   他のオブジェクトのコンポーネントは外せない（黙って無視する）
	void RemoveComponent(Component* component);

	// インスペクタ用（型を知らずに全部を列挙する）
	uint32_t   GetComponentCount() const { return static_cast<uint32_t>(components_.size()); }
	Component* GetComponentAt(uint32_t index) const { return components_[index].get(); }

	// ────────────────────────────────────────────────────────────────
	// Transform（コンポーネントではない）
	// ────────────────────────────────────────────────────────────────
	Transform& GetTransform() { return transform_; }
	const Transform& GetTransform() const { return transform_; }

	/// <summary>Transform から作ったワールド行列</summary>
	Matrix4x4 GetWorldMatrix() const;

	// ────────────────────────────────────────────────────────────────
	// 親子関係
	//   Transform の値は「親から見た相対値」になる
	//   所有権は Scene の gameObjects_ にあるので、ここは生ポインタで借りるだけ
	// ────────────────────────────────────────────────────────────────

	/// <summary>親を設定する（nullptr で親なしに戻す）</summary>
	///   自分自身や自分の子孫は親にできない（輪になるので無視される）
	void SetParent(GameObject* parent);

	GameObject* GetParent() const { return parent_; }
	const std::vector<GameObject*>& GetChildren() const { return children_; }

	/// <summary>このオブジェクト単体の変換（親を含まない）</summary>
	Matrix4x4 GetLocalMatrix() const;

	// ────────────────────────────────────────────────────────────────
	// 基本情報
	// ────────────────────────────────────────────────────────────────
	const std::string& GetName() const { return name_; }
	void SetName(const std::string& name) { name_ = name; }

	/// <summary>シーンが採番した一意の番号</summary>
	///   生成時に決まり、以後変わらない。だからセッターは無い
	///   ・シーンの保存／読み込みで、親子関係をポインタではなく番号で表す
	///   ・「このポインタがまだ生きているか」を確かめる手がかりになる
	uint32_t GetId() const { return id_; }

	/// <summary>種類を表す文字列。空なら未設定</summary>
	///   "Enemy" / "Player" / "Bullet" のように使い、Scene::FindByTag で引く
	///   名前は個体を指し、タグは種類を指す（名前は重複しうるが、意味が違う）
	const std::string& GetTag() const { return tag_; }
	void SetTag(const std::string& tag) { tag_ = tag; }

	/// <summary>タグが一致するか。比較を1箇所にまとめる</summary>
	bool CompareTag(const std::string& tag) const { return tag_ == tag; }

	/// <summary>false なら Update / Draw ごとスキップされる</summary>
	bool IsActive() const { return isActive_; }
	void SetActive(bool active) { isActive_ = active; }


	/// <summary>親までさかのぼって、実際に動いているか</summary>
	///   子も Scene の gameObjects_ に並列に並んでいるので、
	///   親の Update を飛ばしただけでは子に届かない。だから子から親を見に行く
	///
	///   SetActive を再帰にしない理由：
	///     子が自分で設定していたオフが、親をオンに戻したときに消えてしまう
	///     「自分の意思」と「実際に動くか」を別々に持つのが正しい
	///
	///   SetParent が輪を拒否しているので、この再帰は必ず止まる
	bool IsActiveInHierarchy() const {
		if (!isActive_) {
			return false;
		}

		//  親がいなければ自分がオンなので true 
		//	親がいれば親の状態に従う
		return (parent_ == nullptr) ? true : parent_->IsActiveInHierarchy();
	}

	// ────────────────────────────────────────────────────────────────
	// 寿命
	//   Destroy() は印を付けるだけ。実際に消えるのは Scene::Update() の最後
	//     走査の最中に gameObjects_ から取り除くと、ループが壊れるため
	// ────────────────────────────────────────────────────────────────

	/// <summary>このオブジェクトと、その子孫すべてに破棄の印を付ける</summary>
	///   何度呼んでも安全。すでに印が付いていれば何もしない
	///   取り消す手段は用意しない（戻せる操作にすると、消えかけの参照が復活してしまう）
	void Destroy();

	/// <summary>破棄が予約されているか</summary>
	///   true の間は Update / Draw がスキップされ、フレームの最後に本当に消える
	bool IsDestroyed() const { return isDestroyed_; }

	/// <summary>今フレーム、動かしてよいか</summary>
	///   Update / Draw / DrawGizmos が入口で使う唯一の判定
	///     3箇所に同じ条件を書かないよう、ここ1箇所にまとめてある
	///
	///   isDestroyed_ を先に見るのは、親をさかのぼる処理を省けるため
	bool IsRunnable() const {
		return !isDestroyed_ && IsActiveInHierarchy();
	}

	/// <summary>エンジンの道具</summary>
	const EngineContext& GetContext() const { return *context_; }

	/// <summary>自分が置かれているシーン</summary>
	///   コンポーネントが新しいオブジェクトを作るときの入口になる
	///   Component から見ると GetOwner()->GetScene() の2段で届く
	Scene* GetScene() const { return scene_; }

private:

	// scene_ を設定できるのは Scene だけ
	//   公開セッターにすると、誰でも所属を書き換えられてしまう
	friend class Scene;

	/// <summary>全コンポーネントに OnDestroy() を配る</summary>
	///   Scene の回収処理から、配列から外す前に1回だけ呼ばれる
	///   private なのは、2回呼ばれると後始末が二重に走るため
	void NotifyDestroyed();

	/// <summary>取り外しの印が付いたコンポーネントを取り除く</summary>
	///   Update() の末尾だけが呼ぶ
	void RemoveMarkedComponents();

	/// <summary>接触を全コンポーネントに知らせる</summary>
	///   当たり判定は Scene がまとめて行うので、呼ぶのは Scene だけ
	/// <param name="phase">Enter / Stay / Exit のどれか</param>
	void NotifyCollision(CollisionPhase phase, GameObject& other);

	// 借りているもの（所有していない）
	const EngineContext* context_ = nullptr;

	// 自分を置いているシーン。所有していない
	//   Scene::CreateGameObject が設定する。以後変わらない
	Scene* scene_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// 基本情報
	//   id_ は Initialize で1回だけ決まる。0 は「未初期化」を表す
	// ────────────────────────────────────────────────────────────────
	uint32_t    id_ = 0;
	std::string name_;
	std::string tag_;
	bool isActive_ = true;

	// 破棄の予約。一度 true になったら false には戻らない
	//   isActive_ と違い、子にも書き込む（Destroy() が再帰で付ける）
	bool isDestroyed_ = false;
	// 必ず持つ。既定値は Transform 側に書いてある（scale = 1、回転なし、原点）
	Transform transform_{};

	// ────────────────────────────────────────────────────────────────
	// インスペクタに角度を出すための覚え書き
	//   Quaternion を毎フレーム角度に戻すと、同じ向きでも違う数字が出ることがあり、
	//   ドラッグ中に値が飛ぶ
	//     → 表示している角度と、それを作ったときの Quaternion を覚えておき、
	//       外から回転が変わったときだけ作り直す
	//   「見た目の都合」なので private に閉じ込める。計算には一切使わない
	// ────────────────────────────────────────────────────────────────
	Vector3    editorEuler_{ 0.0f, 0.0f, 0.0f };
	Quaternion editorEulerSource_{};

	// 足された機能たち。unique_ptr なので GameObject と寿命を共にする
	std::vector<std::unique_ptr<Component>> components_;

	// ────────────────────────────────────────────────────────────────
	// 親子関係（どちらも借りているだけ。所有権は Scene の gameObjects_ にある）
	// ────────────────────────────────────────────────────────────────
	GameObject* parent_ = nullptr;
	std::vector<GameObject*> children_;
};


// ════════════════════════════════════════════════════════════════════
// テンプレートの実装
//   テンプレートは「使われた時点」でコンパイルされるので、
//   .cpp に書くとリンクエラー（LNK2019）になる。必ずヘッダに置く
// ════════════════════════════════════════════════════════════════════

template <class T, class... Args>
T* GameObject::AddComponent(Args&&... args) {
	// Component の派生でなければコンパイル時に止める
	static_assert(std::is_base_of_v<Component, T>,
		"AddComponent<T> : T must derive from Component");

	// ① 実体を作る（args はそのまま T のコンストラクタへ転送）
	std::unique_ptr<T> component = std::make_unique<T>(std::forward<Args>(args)...);

	// ② move する前に生ポインタを取っておく
	//    move した後の component は空になるので、後から .get() できない
	T* result = component.get();

	// ③ 持ち主を教える（Component の friend なので private に触れる）
	result->owner_ = this;

	// ④ 配列に入れる（ここで component は空になる）
	components_.push_back(std::move(component));

	// ⑤ owner_ が入った状態で初期化する
	//    Initialize の中で GetOwner() / GetContext() が使えるようにするため
	result->Initialize();

	return result;
}

template <class T>
T* GameObject::GetComponent() {
	for (const std::unique_ptr<Component>& component : components_) {
		// 「T に変換できるか」を実行時に試す。できなければ nullptr が返る
		if (T* result = dynamic_cast<T*>(component.get())) {
			return result;
		}
	}
	return nullptr;
}

template <class T>
const T* GameObject::GetComponent() const {
	// 非 const 版を使い回す（探索処理を2回書かないための定石）
	return const_cast<GameObject*>(this)->GetComponent<T>();
}

template <class T>
void GameObject::GetComponents(std::vector<T*>& result) {

	// ① 結果の入れ物を空にする(呼ぶ側が使い回す前提なので、毎回空にする)
	result.clear();

	// ② 全コンポーネントを調べる
	for (const std::unique_ptr<Component>& component : components_) {

		if (T* casted = dynamic_cast<T*>(component.get())) {
			// ③ T に変換できたら結果に追加する
			result.push_back(casted);
		}
	}
}