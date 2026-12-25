#include "Scene.h"

#include "MathUtility.h"       // DecomposeAffineMatrix
#include "MeshRenderer.h"
#include "Model.h"
#include "PrimitiveDrawer.h"
#include "WinApp.h"

// ════════════════════════════════════════════════════════════════════
// 後始末
//   シーンごと消えるときも、コンポーネントに後始末の機会を渡す
//     unique_ptr に任せきりだと NotifyDestroyed を通らない
//
//   デストラクタは「本体 → メンバを宣言の逆順」の順に走るので、
//   この時点で gameObjects_ も context_ もまだ生きている
//
//   IsDestroyed() は見ない。どのみち全部消えるため
// ════════════════════════════════════════════════════════════════════
Scene::~Scene() {

	//   OnDestroy の中で新しいオブジェクトが作られても壊れないよう、
	//   Scene::Update の ③ と同じく添字で回す
	//     ここで作られたものには OnDestroy が配られないが、
	//     シーンごと消える場面なので構わない
	const size_t count = gameObjects_.size();

	for (size_t i = 0; i < count; ++i) {
		gameObjects_[i]->NotifyDestroyed();
	}
}

// ════════════════════════════════════════════════════════════════════
// 初期化
//   どのシーンにも共通の下ごしらえを済ませてから、派生に渡す
// ════════════════════════════════════════════════════════════════════
void Scene::Initialize(const EngineContext& context) {

	context_ = context;

	//   メインカメラは全シーン共通なので、ここで作る
	//     派生側に書かせると、書き忘れたシーンだけ映らなくなる
	camera_.Initialize(context_.winApp->GetAspectRatio());

	OnInitialize();
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   順番がそのまま仕様になっている
// ════════════════════════════════════════════════════════════════════
void Scene::Update() {

	// ① メインカメラ
	camera_.Update();

	// ② ゲームのロジック（オブジェクトの状態を決める）
	OnUpdate();                 

	// ────────────────────────────────────────────────────────────────
	// ③ 全オブジェクト。コンポーネントがここで動く
	//   範囲 for ではなく添字で回す
	//     この中で新しいオブジェクトが作られると gameObjects_ が伸びて、
	//     引っ越しが起きたときに範囲 for の目印が無効になる
	//
	//   先に数を控えるので、このフレームで作られたものは次のフレームから動く
	//     Unity も同じ（Update 中に作ったものは、そのフレームでは動かない）
	//
	//   走査中に減ることは無い（Destroy は印を付けるだけ）ので、
	//   控えた数で最後まで回しても範囲外にならない
	// ────────────────────────────────────────────────────────────────
	const size_t count = gameObjects_.size();

	for (size_t i = 0; i < count; ++i) {
		gameObjects_[i]->Update();
	}

	// ④ ③の結果を読む処理
	OnLateUpdate();

	// ⑤ 破棄の予約を回収する（走査が全部終わったあと）
	RemoveDestroyedObjects();
}

// ════════════════════════════════════════════════════════════════════
// 破棄の印が付いたオブジェクトを取り除く
//   ③ と ④ のどちらからも Destroy() が呼ばれうるので、両方の後ろに置く
// ════════════════════════════════════════════════════════════════════
void Scene::RemoveDestroyedObjects() {

	// ────────────────────────────────────────────────────────────────
	// ① 消えることをコンポーネントに知らせる
	//   親子もシーンもまだ無事なこの時点で配る
	//
	//   全員に配り切ってから ② へ進む
	//     1つずつ「知らせて切る」をやると、先に切られたぶん children_ が
	//     変わり、後から呼ばれる OnDestroy が見る形が変わってしまう
	//
	//   OnDestroy の中で新しいオブジェクトが作られうる（死亡エフェクトなど）
	//     伸びても壊れないよう、Scene::Update の ③ と同じく添字で回す
	// ────────────────────────────────────────────────────────────────
	const size_t count = gameObjects_.size();

	for (size_t i = 0; i < count; ++i) {
		if (gameObjects_[i]->IsDestroyed()) {
			gameObjects_[i]->NotifyDestroyed();
		}
	}

	// ────────────────────────────────────────────────────────────────
	// ② 親とのつながりを切る
	//   生き残る親の children_ に、消えるオブジェクトの住所が残るのを防ぐ
	//     SetParent(nullptr) が、親の children_ から自分を外してくれる
	//   消す前にやる。消してから触ると、片付いた領域を触ることになる
	// ────────────────────────────────────────────────────────────────
	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		if (gameObject->IsDestroyed()) {
			gameObject->SetParent(nullptr);
		}
	}

	// ────────────────────────────────────────────────────────────────
	// ③ 配列から外す
	//   unique_ptr が外れた時点で、GameObject も中の Component も片付く
	// ────────────────────────────────────────────────────────────────
	std::erase_if(gameObjects_, [](const std::unique_ptr<GameObject>& gameObject) {
		return gameObject->IsDestroyed();
		});
}

// ════════════════════════════════════════════════════════════════════
// 次のシーンへの切り替えを予約する
//   預かるだけ。差し替えるのは Framework
// ════════════════════════════════════════════════════════════════════
void Scene::ChangeScene(std::unique_ptr<Scene> next) {

	//   同じフレームに2回呼ばれたら、後のほうが残る
	//     前の予約は、この代入で解放される
	nextScene_ = std::move(next);
}

// ════════════════════════════════════════════════════════════════════
// GameObject を作ってシーンに登録する
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::CreateGameObject(const std::string& name) {

	std::unique_ptr<GameObject> gameObject = std::make_unique<GameObject>();

	//   自分の所属を教える。friend なので private を直接書ける
	//     これがコンポーネントから Scene へ辿る唯一の道になる
	gameObject->scene_ = this;

	//   ID はここで1回だけ配る。配ったら必ず進める（同じ番号を2回配らない）
	gameObject->Initialize(context_, name, nextGameObjectId_);
	++nextGameObjectId_;

	// move する前に生ポインタを取っておく
	GameObject* result = gameObject.get();

	gameObjects_.push_back(std::move(gameObject));

	return result;
}

// ════════════════════════════════════════════════════════════════════
// モデルの階層を GameObject ツリーに展開する
//   Blender で置いたオブジェクトが、そのままヒエラルキーに並ぶ
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::CreateObjectFromModel(const std::string& name, Model* model) {

	// ────────────────────────────────────────────────────────────────
	// 階層を持たないモデルは GameObject 1個で済ませる
	//   PrimitiveModel が作った球などは nodes が空
	//   MeshRenderer に Mesh を指定しなければ、モデル全体が描かれる
	// ────────────────────────────────────────────────────────────────
	if (model == nullptr || model->GetNodeCount() == 0) {
		GameObject* object = CreateGameObject(name);
		object->AddComponent<MeshRenderer>(model);
		return object;
	}

	// ────────────────────────────────────────────────────────────────
	// 階層があるときは、ルートノード（添字0）からたどる
	// ────────────────────────────────────────────────────────────────
	GameObject* root = BuildNodeObject(model, 0, nullptr);

	//   ルートノードの名前は "RootNode" など機械的なものが入っている
	//     ヒエラルキーで分かりやすいよう、呼び出し側が付けた名前に差し替える
	root->SetName(name);

	return root;
}

// ════════════════════════════════════════════════════════════════════
// ノード1つを GameObject にして、子を再帰で作る
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::BuildNodeObject(Model* model, uint32_t nodeIndex, GameObject* parent) {

	const ModelNode& node = model->GetNode(nodeIndex);

	GameObject* object = CreateGameObject(node.name);
	object->SetParent(parent);   // nullptr なら親なし

	// ────────────────────────────────────────────────────────────────
	// ノードの行列を Transform に移す
	//   GameObject は行列ではなく scale/rotate/translate を持つので分解が必要
	//   分解した値は、そのままインスペクタで編集できる
	// ────────────────────────────────────────────────────────────────
	object->GetTransform() = DecomposeAffineMatrix(node.localMatrix);

	// ────────────────────────────────────────────────────────────────
	// Mesh を持つノードだけ描画コンポーネントを足す
	//   持たないノード（ルートや Blender のエンプティ）は変換だけの箱になる
	// ────────────────────────────────────────────────────────────────
	if (!node.meshIndices.empty()) {
		MeshRenderer* renderer = object->AddComponent<MeshRenderer>(model);
		renderer->SetMeshIndices(node.meshIndices);
	}

	// ────────────────────────────────────────────────────────────────
	// 子を再帰で作る
	//   ここで node への参照を持ち越して大丈夫な理由
	//     伸びるのは gameObjects_（Scene 側）で、model->nodes_ は変わらない
	//     しかも gameObjects_ は unique_ptr の配列なので、
	//     引っ越しても GameObject 本体は動かず、生ポインタは生き続ける
	// ────────────────────────────────────────────────────────────────
	for (const uint32_t childIndex : node.children) {
		BuildNodeObject(model, childIndex, object);
	}

	return object;
}

// ════════════════════════════════════════════════════════════════════
// 全オブジェクトを描く
//   パイプラインの設定は派生が済ませてから呼ぶ
// ════════════════════════════════════════════════════════════════════
void Scene::DrawObjects(const CameraData& camera) {

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		gameObject->Draw(camera);
	}
}

// ════════════════════════════════════════════════════════════════════
// デバッグ用の線を集める
//   PrimitiveDrawer は線を溜めるだけなので、ここで呼んでも
//   パイプラインは切り替わらない（Draw は呼び出し側が1回だけ行う）
// ════════════════════════════════════════════════════════════════════
void Scene::DrawGizmos() {

	PrimitiveDrawer& drawer = *context_.primitiveDrawer;

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		gameObject->DrawGizmos(drawer);
	}
}

// ════════════════════════════════════════════════════════════════════
// ID で探す
//   ID は一意なので、見つかった時点で打ち切ってよい
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::FindById(uint32_t id) const {

	//   0 は「未初期化」を表す値なので、誰にも一致しない
	if (id == 0) {
		return nullptr;
	}

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		if (gameObject->GetId() == id) {
			return gameObject.get();
		}
	}
	return nullptr;
}

// ════════════════════════════════════════════════════════════════════
// 名前で探す
//   名前は重複しうる。先に作られたほうが返る
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::FindByName(const std::string& name) const {

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		if (gameObject->GetName() == name) {
			return gameObject.get();
		}
	}
	return nullptr;
}

// ════════════════════════════════════════════════════════════════════
// タグで探す
//   空のタグを渡すと、タグを付けていないオブジェクトが全部一致してしまう
//   意図しない結果になるので、空は「該当なし」として扱う
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::FindByTag(const std::string& tag) const {

	if (tag.empty()) {
		return nullptr;
	}

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		if (gameObject->CompareTag(tag)) {
			return gameObject.get();
		}
	}
	return nullptr;
}

// ════════════════════════════════════════════════════════════════════
// タグが一致するものを全部集める
//   GameObject::GetComponents と同じ作法：結果は引数に詰める
// ════════════════════════════════════════════════════════════════════
void Scene::FindAllByTag(const std::string& tag, std::vector<GameObject*>& result) const {

	// ① 結果の入れ物を空にする（呼ぶ側が使い回す前提なので、毎回空にする）
	//     clear は容量を保つので、2回目以降はメモリ確保が起きない
	result.clear();

	if (tag.empty()) {
		return;
	}

	// ② 全オブジェクトを調べる
	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		if (gameObject->CompareTag(tag)) {
			result.push_back(gameObject.get());
		}
	}
}