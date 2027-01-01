#pragma once

#include "CameraData.h"
#include "JsonFwd.h"       // Json（中身は読まない。型の存在だけ）
#include "MathUtility.h"   // Matrix4x4

// ────────────────────────────────────────────────────────────────────
// 前方宣言
//   GameObject は「持たれる側から指すだけ」なので実体は不要。
//   ここで #include すると GameObject.h ⇔ Component.h の循環になる
// ────────────────────────────────────────────────────────────────────
class GameObject;
class PrimitiveDrawer;
struct EngineContext;

// ════════════════════════════════════════════════════════════════════
// 接触の種類
//   Scene が「どの窓口を呼ぶか」を GameObject に伝えるために使う
//
//   enum class にする理由
//     ・CollisionPhase::Enter のように、どのグループの値か必ず書くことになる
//       ほかの enum と名前がぶつからない
//     ・勝手に int に化けないので、数値と取り違えるとコンパイルエラーになる
//     ・#define と違い型が付くので、打ち間違いをコンパイラが見つけてくれる
// ════════════════════════════════════════════════════════════════════
enum class CollisionPhase {
	Enter,   // 当たった瞬間
	Stay,    // 当たっている間
	Exit,    // 離れた瞬間
};

// ════════════════════════════════════════════════════════════════════
// コンポーネントの基底
//   GameObject に付けて機能を足すための共通インターフェース
//   ・付ける側（GameObject）は中身を知らなくていい
//   ・エディタは GetTypeName() と DrawInspector() だけ知っていればいい
// ════════════════════════════════════════════════════════════════════
class Component {
public:
	// ────────────────────────────────────────────────────────────────
	// 特殊メンバ
	// ────────────────────────────────────────────────────────────────

	// unique_ptr で派生を持つので仮想デストラクタは必須
	//   これが無いと派生のデストラクタが呼ばれずリークする
	virtual ~Component() = default;

	// コピー禁止。owner_ が付け替わって壊れるため
	Component(const Component&) = delete;
	Component& operator=(const Component&) = delete;

	// ────────────────────────────────────────────────────────────────
	// 派生が必要に応じて上書きするもの
	//   空実装にしてあるので、使わないものは書かなくてよい
	// ────────────────────────────────────────────────────────────────

	/// <summary>GameObject に付けられた直後に1回だけ呼ばれる</summary>
	virtual void Initialize() {}

	/// <summary>持ち主が破棄されるとき、消える直前に1回だけ呼ばれる</summary>
	///   Initialize と対になる。登録の解除や、音の停止などを書く
	///   この時点では持ち主も親子もシーンもまだ生きているので、
	///   新しいオブジェクトを作ってもよい（死亡エフェクトなど）
	///   IsEnabled() が false でも呼ばれる
	virtual void OnDestroy() {}

	/// <summary>動き始めたときに1回だけ呼ばれる</summary>
	///   自分を有効にした、持ち主を有効にした、親を有効にした、のどれでも呼ばれる
	///   最初に動けるようになったときにも1回呼ばれる
	virtual void OnEnable() {}

	/// <summary>止まったときに1回だけ呼ばれる</summary>
	///   OnEnable と対になる。音を止める、エフェクトを消すなどを書く
	///   破棄されるときは OnDisable → OnDestroy の順で呼ばれる
	virtual void OnDisable() {}

	/// <summary>当たり判定が重なった瞬間に1回だけ呼ばれる</summary>
	///   ダメージ、アイテム取得、効果音など「1回で済むこと」はここに書く
	/// <param name="other">相手のオブジェクト</param>
	virtual void OnCollisionEnter(GameObject& other) { (void)other; }

	/// <summary>重なっている間、毎フレーム呼ばれる</summary>
	///   押し戻し、継続ダメージなど「当たり続けている間やること」を書く
	virtual void OnCollisionStay(GameObject& other) { (void)other; }

	/// <summary>重なりが解けた瞬間に1回だけ呼ばれる</summary>
	///   足場から離れた、範囲から出た、などに使う
	///   相手が破棄された場合は呼ばれない（後述）
	virtual void OnCollisionExit(GameObject& other) { (void)other; }

	/// <summary>毎フレーム。値を変えるだけで描画コマンドは積まない</summary>
	virtual void Update() {}

	/// <summary>毎フレーム、Update と当たり判定がすべて終わったあとに呼ばれる</summary>
	///   「動かす処理」ではなく「動き終わった結果を読む処理」を書く
	///     例：カメラの追従、体力バーを頭の上に合わせる、足元の影を置く
	///
	///   Update に書いてはいけない理由
	///     Update の最中はまだ他のオブジェクトが動いている途中で、
	///     めり込みの押し戻しも終わっていない
	///     その位置を読むと、毎フレーム少しずつズレた値を拾ってしまう
	virtual void LateUpdate() {}

	/// <summary>描画コマンドを積む。描画しないコンポーネントは上書き不要</summary>
	/// <param name="camera">今のカメラの行列一式</param>
	virtual void Draw(const CameraData& camera) { (void)camera; }

	/// <summary>インスペクタに自分の設定項目を描く</summary>
	virtual void DrawInspector() {}

	/// <summary>自分の値をファイルに書ける形へ書き出す</summary>
	///   型名は呼ぶ側が書くので、ここでは自分固有の値だけを入れる
	///   既定は空実装。保存が要るコンポーネントから順に書けばよい
	///
	///   実行中だけの値は書かない
	///     接地しているか、経過秒数、もう反応したか、など
	///     保存しても次の起動で意味を持たないため
	virtual void Serialize(Json& out) const { (void)out; }

	/// <summary>書き出した値を読み戻す</summary>
	///   項目が無ければ、いまの値（＝既定値）のままにすること
	///     古いファイルに新しい項目が無くても動くようにするため
	virtual void Deserialize(const Json& in) { (void)in; }

	/// <summary>デバッグ用の線を積む（範囲や向きの可視化）</summary>
	///   PrimitiveDrawer は線を溜めるだけなので、ここで呼んでも
	///   パイプラインは切り替わらない
	/// <param name="drawer">線を積む先</param>
	virtual void DrawGizmos(PrimitiveDrawer& drawer) const { (void)drawer; }

	/// <summary>インスペクタの見出しに出す名前。実装必須</summary>
	virtual const char* GetTypeName() const = 0;

	// ────────────────────────────────────────────────────────────────
	// 共通の機能
	// ────────────────────────────────────────────────────────────────

	/// <summary>自分が付いている GameObject</summary>
	GameObject* GetOwner() const { return owner_; }

	/// <summary>エンジンの道具（owner 経由で借りる）</summary>
	const EngineContext& GetContext() const;

	/// <summary>false なら Update / Draw がスキップされる</summary>
	bool IsEnabled() const { return isEnabled_; }
	void SetEnabled(bool enabled) { isEnabled_ = enabled; }

protected:
	// 直接 new させない。派生クラスからだけ構築できる
	//   （コピーコンストラクタを delete すると暗黙の既定コンストラクタが
	//     消えるので、明示的に書く必要がある）
	Component() = default;

private:
	// owner_ を設定できるのは GameObject だけ
	friend class GameObject;

	/// <summary>いま動くべきかを伝える</summary>
	///   前回から変わっていたときだけ OnEnable / OnDisable を呼ぶ
	///   何度同じ値を渡しても、2回目以降は何も起きない
	void ApplyRunningState(bool shouldRun);

	// 自分を持っている GameObject。所有していないので delete しない
	GameObject* owner_ = nullptr;

	bool isEnabled_ = true;

	// 前回伝えられた「動いていたか」
	//   false から始めるので、初めて動けるようになったときに OnEnable が1回呼ばれる
	bool isRunning_ = false;

	// 取り外しの予約。一度 true になったら戻らない
	//   走査中に配列から外すと壊れるので、印だけ付けて後でまとめて取り除く
	bool isRemoved_ = false;
};