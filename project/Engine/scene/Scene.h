#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "CameraData.h"
#include "EngineContext.h"
#include "EventBus.h"
#include "GameObject.h"

// 前方宣言
//   Editor は「パネルを描くとき渡される」だけなので、中身を知る必要が無い
//   ここで #include "Editor.h" すると Editor.h ←→ Scene.h の相互参照になる
class Editor;
class Model;
class BoxCollider;
class CameraComponent;

// ════════════════════════════════════════════════════════════════════
// シーンの基底
//   「オブジェクトを持ち、更新し、描く」という、どのシーンにも共通の骨を持つ
//   何を置くか・どう描くかは派生クラスが書く
//
//   ── 呼ばれる順番 ──
//     Initialize(context)
//       OnInitialize()              派生：何を置くか
//
//     Update()                      毎フレーム
//       OnUpdate()                  派生：ゲームのロジック
//       全オブジェクトの Update()    コンポーネントが動く
//       当たり判定
//       OnLateUpdate()              派生：動いた結果を読む処理
//
//     Draw(camera)                  派生：描き方
//     DrawPanels(editor)            派生：シーン固有の ImGui パネル
//
//   ── カメラ ──
//     シーンは持たない。CameraComponent を付けたオブジェクトを置く
//     GetMainCamera() が、そのうち有効なものを探して返す
//     置き忘れても落ちない（編集カメラで映る）
// ════════════════════════════════════════════════════════════════════
class Scene {
public:
	// unique_ptr<Scene> で持つので仮想デストラクタは必須
	//   = default をやめて .cpp に実体を置く
	//     シーンごと消えるときも、コンポーネントに OnDestroy を配るため
	virtual ~Scene();

	// コピー禁止（オブジェクトの所有権を複製できない）
	Scene(const Scene&) = delete;
	Scene& operator=(const Scene&) = delete;

	/// <summary>初期化。共通部分を済ませてから OnInitialize() を呼ぶ</summary>
	void Initialize(const EngineContext& context);

	/// <summary>毎フレームの更新。描画コマンドは積まない</summary>
	void Update();

	/// <summary>シーンの中身を描く。描画先とカメラは呼び出し側が決める</summary>
	///   共通処理がまだ無いので、素の virtual にしている
	virtual void Draw(const CameraData& camera) = 0;

	/// <summary>シーン固有の ImGui パネル。枠は Editor から借りる</summary>
	///   既定は何もしない。パネルを持たないシーンは書かなくてよい
	virtual void DrawPanels(Editor&) {}

	/// <summary>全オブジェクトのデバッグ線を PrimitiveDrawer に予約する</summary>
	///   出すかどうかの判定は Editor が持っているので、ここでは行わない
	void DrawGizmos();

	// ────────────────────────────────────────────────────────────────
	// Editor が訊く窓口
	// ────────────────────────────────────────────────────────────────

	/// <summary>シーンに置かれたオブジェクト一覧（読み取り専用）</summary>
	std::span<const std::unique_ptr<GameObject>> GetGameObjects() const {
		return gameObjects_;
	}


	/// <summary>シーンに置かれたカメラ。見つからなければ nullptr</summary>
	///   有効なものを先頭から探す。複数あれば、先に作られたほうを使う
	///   毎フレーム探すが、オブジェクトが数百個までなら問題にならない
	CameraComponent* GetMainCamera() const;

	/// <summary>このシーンの掲示板</summary>
	///   コンポーネントは GetOwner()->GetScene()->GetEvents() で辿る
	///   シーンが変われば掲示板も変わるので、登録が持ち越されることはない
	EventBus& GetEvents() { return events_; }
	const EventBus& GetEvents() const { return events_; }

	// ────────────────────────────────────────────────────────────────
	// 生成
	//   実行中に呼んでよい
	//     Scene::Update() の ③ は添字で回しているので、走査中に増えても壊れない
	//     そのフレームに作られたものは、次のフレームから Update される
	// ────────────────────────────────────────────────────────────────

	/// <summary>GameObject を作ってシーンに登録し、そのポインタを返す</summary>
	GameObject* CreateGameObject(const std::string& name);

	/// <summary>オブジェクトを1つ複製して、そのポインタを返す</summary>
	///   書き出して読み戻すだけ。コピーの手段を別に用意しなくて済む
	///   子は複製しない（親子関係はシーン全体の保存で扱う）
	GameObject* DuplicateGameObject(const GameObject& source);

	// ────────────────────────────────────────────────────────────────
	// シーンの保存と読み込み
	// ────────────────────────────────────────────────────────────────

	/// <summary>いま置かれているものを全部ファイルに書き出す</summary>
	/// <returns>書けたら true</returns>
	bool SaveToFile(const std::string& filePath) const;

	/// <summary>ファイルからの読み込みを予約する</summary>
	///   その場では読み込まない
	///     走査の最中に全オブジェクトを消すと、ほぼ確実に壊れる
	///   実際に読むのは Update() の最後
	void RequestLoad(const std::string& filePath) { pendingLoadPath_ = filePath; }

	/// <summary>モデルの階層を GameObject ツリーに展開し、根を返す</summary>
	GameObject* CreateObjectFromModel(const std::string& name, Model* model);
	// ────────────────────────────────────────────────────────────────
	// シーンの切り替え
	// ────────────────────────────────────────────────────────────────

	/// <summary>次のシーンへの切り替えを予約する</summary>
	///   預かるだけで、その場では切り替わらない
	///     この関数は自分の Update の中から呼ばれるので、
	///     ここで差し替えると、実行中の自分が解放される
	///   実際の差し替えは Framework がフレームの最後に行う
	/// <param name="next">make_unique で作った、まだ Initialize していないシーン</param>
	void ChangeScene(std::unique_ptr<Scene> next);

	/// <summary>名前で次のシーンを予約する</summary>
	///   相手のクラスを知らなくて済むので、シーン同士の依存が消える
	///   名前から実体を作るのは、Framework が持つ工場
	/// <param name="sceneName">SceneName の定数</param>
	/// <param name="params">引き継ぐ値。JSON の文字列。要らなければ空</param>
	void ChangeScene(const std::string& sceneName, const std::string& params = "");

	// ────────────────────────────────────────────────────────────────
	// 検索
	//   どれも線形探索。オブジェクトが数百個までなら毎フレーム呼んでも問題ない
	//   見つからなければ nullptr を返す（呼ぶ側が必ず確かめること）
	// ────────────────────────────────────────────────────────────────

	/// <summary>ID で探す。ID は一意なので、見つかれば必ず1個</summary>
	GameObject* FindById(uint32_t id) const;

	/// <summary>名前で探す。同名があれば、先に作られたほうが返る</summary>
	GameObject* FindByName(const std::string& name) const;

	/// <summary>タグで探す。複数あれば、先に作られたほうが返る</summary>
	GameObject* FindByTag(const std::string& tag) const;

	/// <summary>タグが一致するものを全部集める</summary>
	///   戻り値ではなく引数に詰めるのは、毎フレーム呼ばれても確保が起きないようにするため
	///   呼ぶ側がループの外で1つ用意して使い回す
	/// <param name="result">結果の入れ物。中身は最初に空にされる</param>
	void FindAllByTag(const std::string& tag, std::vector<GameObject*>& result) const;

protected:
	// 直接 new させない。派生クラスからだけ構築できる
	Scene() = default;

	// ────────────────────────────────────────────────────────────────
	// 派生が埋めるもの
	// ────────────────────────────────────────────────────────────────

	/// <summary>何を読み込んで何を置くか</summary>
	virtual void OnInitialize() = 0;

	/// <summary>ゲームのロジック。オブジェクトの更新より前に走る</summary>
	virtual void OnUpdate() {}

	/// <summary>オブジェクトが動き終わったあとに走る処理</summary>
	///   ライトを集めるなど、最終位置が必要なものはここに書く
	virtual void OnLateUpdate() {}

	/// <summary>前のシーンから引き継いだ値を受け取る</summary>
	///   OnInitialize より「前」に呼ばれるので、置くものの決定に使える
	///   引き継ぎが無いときは空文字が来る
	/// <param name="params">JSON の文字列</param>
	virtual void OnReceiveParams(const std::string& params) { (void)params; }

	// ────────────────────────────────────────────────────────────────
	// 派生が使える機能
	// ────────────────────────────────────────────────────────────────

	/// <summary>全オブジェクトの Draw を呼ぶ</summary>
	///   パイプラインの設定は派生が済ませてから呼ぶ
	void DrawObjects(const CameraData& camera);

	/// <summary>ファイルからシーンを読み込む（いまの中身は全部消える）</summary>
	///   OnInitialize から呼ぶのは安全（まだ誰も走査していない）
	///   実行中に呼ぶと走査の最中に全部消えるので、そのときは RequestLoad を使う
	/// <returns>読めたら true。ファイルが無ければ false（何も起きない）</returns>
	bool LoadFromFile(const std::string& filePath);

	// ────────────────────────────────────────────────────────────────
	// 派生からも触る持ち物
	// ────────────────────────────────────────────────────────────────
	EngineContext context_{};

	std::vector<std::unique_ptr<GameObject>> gameObjects_;

	// 名前で知らせ合う掲示板
	//   gameObjects_ より後に宣言する ＝ 先に壊れない
	//     コンポーネントの OnDestroy が解除を呼ぶことがあるため
	EventBus events_;
private:

	//   予約されたシーンを引き取れるのは Framework だけ
	//     他から横取りされると、切り替わらないまま消えてしまう
	friend class Framework;

	// ────────────────────────────────────────────────────────────────
	// このクラスの中だけで使う型
	//   引数や戻り値に使う関数の「宣言」より上に書く必要がある
	//     宣言はその行で読まれるので、まだ出てきていない型は使えない
	// ────────────────────────────────────────────────────────────────

	// 判定に使うコライダーと、そのワールド座標の箱
	struct ColliderEntry {
		BoxCollider* collider = nullptr;
		AABB         worldBox{};
	};

	// 接触している組
	//   フレームをまたいで覚えるので、GameObject* ではなく ID で持つ
	//     覚えている間に破棄されると、ポインタは解放済みの場所を指す
	//   a < b になるよう並べて入れる（同じ組が2通りに書けないようにするため）
	struct CollisionPair {
		uint32_t a = 0;
		uint32_t b = 0;
	};

	/// <summary>切り替えが予約されているか</summary>
	bool HasNextScene() const { return nextScene_ != nullptr; }

	/// <summary>予約されたシーンを引き取る。予約は空になる</summary>
	std::unique_ptr<Scene> TakeNextScene() { return std::move(nextScene_); }

	/// <summary>名前での切り替えが予約されているか</summary>
	bool HasNextSceneName() const { return !nextSceneName_.empty(); }

	/// <summary>予約された名前を引き取る。予約は空になる</summary>
	std::string TakeNextSceneName() {
		std::string result = std::move(nextSceneName_);
		//   move したあとの文字列がどうなるかは決まっていないので、必ず空にする
		nextSceneName_.clear();
		return result;
	}

	/// <summary>引き継ぐ値を引き取る。予約は空になる</summary>
	std::string TakeNextSceneParams() {
		std::string result = std::move(nextSceneParams_);
		nextSceneParams_.clear();
		return result;
	}

	/// <summary>ノード1つを GameObject にして、子を再帰で作る</summary>
	GameObject* BuildNodeObject(Model* model, uint32_t nodeIndex, GameObject* parent);

	/// <summary>破棄の印が付いたオブジェクトを配列から取り除く</summary>
	///   Update() の最後だけが呼ぶ。外から好きな時に呼ばれると、
	///   走査の最中に配列が変わって壊れるので private にしてある
	void RemoveDestroyedObjects();

	/// <summary>全コライダーを総当たりして、当たっている組に知らせる</summary>
	///   Update() の中から1回だけ呼ぶ
	void DetectCollisions();

	/// <summary>めり込んでいる組を、重ならない位置へ押し戻す</summary>
	///   トリガー同士・動かない物同士は何もしない
	void ResolveCollisions();

	/// <summary>前フレームと見比べて Enter / Stay / Exit を配る</summary>
	void DispatchCollisions();

	/// <summary>その組が一覧に入っているか</summary>
	///   メンバ変数を使わないので static にしてある
	static bool HasPair(const std::vector<CollisionPair>& pairs, const CollisionPair& pair);

	// ────────────────────────────────────────────────────────────────
	// 次に配る ID
	//   1 から始める。0 は「まだ Initialize されていない」を表す値として空ける
	//   減らさない。消したオブジェクトの番号は再利用しない
	//     再利用すると、古いポインタと新しいオブジェクトの ID が一致して、
	//     「生きているか」の判定が嘘になる
	// ────────────────────────────────────────────────────────────────
	uint32_t nextGameObjectId_ = 1;


	// 切り替えの予約。nullptr なら予約なし
	//   Framework がフレームの最後に引き取って、本当に差し替える
	//   この時点ではまだ Initialize されていない（Framework::SetScene が呼ぶ）
	std::unique_ptr<Scene> nextScene_;

	// シーン読み込みの予約。空なら予約なし
	//   シーンごと差し替える nextScene_ と違い、こちらは中身だけを入れ替える
	std::string pendingLoadPath_;

	// 名前での切り替えの予約。空なら予約なし
	//   実体ではなく名前だけを置く。相手のクラスを知らずに済む
	std::string nextSceneName_;
	std::string nextSceneParams_;

	// ────────────────────────────────────────────────────────────────
	// 当たり判定の作業用
	//   毎フレーム使うので、メンバにしてメモリ確保が繰り返し起きないようにする
	//   ワールド座標の箱を先に計算して持っておく（総当たりの中で計算し直さない）
	// ────────────────────────────────────────────────────────────────
	std::vector<ColliderEntry> colliderWork_;

	// 接触している組の記録。前フレームと見比べて Enter / Exit を決める
	std::vector<CollisionPair> currentPairs_;    // 今フレーム
	std::vector<CollisionPair> previousPairs_;   // 前フレーム
};