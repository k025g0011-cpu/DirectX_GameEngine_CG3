#include "Scene.h"

#include "MathUtility.h"       // DecomposeAffineMatrix
#include "MeshRenderer.h"
#include "Model.h"
#include "PrimitiveDrawer.h"
#include "BoxCollider.h"
#include "CameraComponent.h"

#include <filesystem>
#include <fstream>

#include "externals/nlohmann/json.hpp"

namespace {

	// ファイルの形式の版
	//   あとで形を変えたとき、古いファイルを見分けるために入れておく
	constexpr int kSceneVersion = 1;

}   // namespace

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

	OnInitialize();
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   順番がそのまま仕様になっている
// ════════════════════════════════════════════════════════════════════
void Scene::Update() {

	// ① ゲームのロジック（オブジェクトの状態を決める）
	OnUpdate();                 

	// ────────────────────────────────────────────────────────────────
	// ○ 全オブジェクト。コンポーネントがここで動く
	//	   範囲 for ではなく添字で回す
	//     この中で新しいオブジェクトが作られると gameObjects_ が伸びて、
	//     引っ越しが起きたときに範囲 for の目印が無効になる
	//
	//     先に数を控えるので、このフレームで作られたものは次のフレームから動く
	//     Unity も同じ（Update 中に作ったものは、そのフレームでは動かない）
	//
	//     走査中に減ることは無い（Destroy は印を付けるだけ）ので、
	//     控えた数で最後まで回しても範囲外にならない
	// ────────────────────────────────────────────────────────────────
	const size_t count = gameObjects_.size();

	for (size_t i = 0; i < count; ++i) {
		gameObjects_[i]->Update();
	}

	// ────────────────────────────────────────────────────────────────
	// ③ 当たり判定
	//   動き終わった位置で調べ、めり込みを直してから、結果を知らせる
	//   この3つは順番が決まっているので、中でまとめて行う
	// ────────────────────────────────────────────────────────────────
	DetectCollisions();

	// ③.5 動き終わった結果を読む処理（カメラの追従はここ）
	//      ②と同じ count を使い回す
	//        ②や③の途中で作られたオブジェクトは、今フレームまだ Update を
	//        受けていない。LateUpdate だけ先に呼ぶと順番が狂う
	for (size_t i = 0; i < count; ++i) {
		gameObjects_[i]->LateUpdate();
	}

	// ④  ②③ の結果を読む処理
	OnLateUpdate();

	// ⑤ 破棄の予約を回収する（走査が全部終わったあと）
	RemoveDestroyedObjects();

	// ⑥ 解除されたイベントの聞き役を回収する
		//    ⑤ の OnDestroy から解除されることがあるので、その後ろ
	events_.RemoveMarked();

	// ────────────────────────────────────────────────────────────────
	// ⑦ シーンの読み込みが予約されていれば、ここで実行する
	//    走査が全部終わったこの位置なら、全オブジェクトを消しても壊れない
	//
	//    先にパスを写してから消す
	//      読み込みの途中でまた予約されても、取り違えないようにする
	// ────────────────────────────────────────────────────────────────
	if (!pendingLoadPath_.empty()) {

		const std::string path = pendingLoadPath_;
		pendingLoadPath_.clear();

		LoadFromFile(path);
	}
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
// めり込みを直す
//   currentPairs_ の順に、重ならない位置へ押し戻していく
// ════════════════════════════════════════════════════════════════════
void Scene::ResolveCollisions() {

	for (const CollisionPair& pair : currentPairs_) {

		GameObject* a = FindById(pair.a);
		GameObject* b = FindById(pair.b);

		if (a == nullptr || b == nullptr) {
			continue;
		}

		BoxCollider* colliderA = a->GetComponent<BoxCollider>();
		BoxCollider* colliderB = b->GetComponent<BoxCollider>();

		if (colliderA == nullptr || colliderB == nullptr) {
			continue;
		}

		//   どちらか片方でもトリガーなら、すり抜ける
		if (colliderA->IsTrigger() || colliderB->IsTrigger()) {
			continue;
		}

		//   両方とも動かないなら、直す相手がいない（壁同士など）
		if (colliderA->IsStatic() && colliderB->IsStatic()) {
			continue;
		}

		//   いまの位置で計算し直す
		//     同じフレームの前の組で、すでに動いているかもしれない
		const Vector3 push = colliderA->GetWorldAABB().GetPushOut(colliderB->GetWorldAABB());

		if (colliderB->IsStatic()) {
			//   b は壁。a だけを押し出す
			a->GetTransform().translate += push;

		} else if (colliderA->IsStatic()) {
			//   a は壁。b を逆向きに押し出す
			b->GetTransform().translate -= push;

		} else {
			//   どちらも動く。半分ずつ分け合って押し合う
			a->GetTransform().translate += push * 0.5f;
			b->GetTransform().translate -= push * 0.5f;
		}
	}
}

// ════════════════════════════════════════════════════════════════════
// 当たり判定
//   全コライダーを総当たりして、重なっている組の両方に知らせる
// ════════════════════════════════════════════════════════════════════
void Scene::DetectCollisions() {

	// ────────────────────────────────────────────────────────────────
	// ① 判定に使うコライダーを集める
	//   ワールド座標の箱も、ここで1回だけ計算しておく
	//     総当たりの中で呼ぶと、同じ箱を何度も計算し直すことになる
	// ────────────────────────────────────────────────────────────────
	colliderWork_.clear();

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {

		//   止まっているオブジェクト・破棄予定のものは当たらない
		if (!gameObject->IsRunnable()) {
			continue;
		}

		BoxCollider* collider = gameObject->GetComponent<BoxCollider>();

		if (collider == nullptr || !collider->IsEnabled()) {
			continue;
		}

		ColliderEntry entry{};
		entry.collider = collider;
		entry.worldBox = collider->GetWorldAABB();

		colliderWork_.push_back(entry);
	}

	// ────────────────────────────────────────────────────────────────
	// ② 総当たり
	//   内側を i + 1 から始めることで、同じ組を2回調べない
	//     自分自身との判定も、これで自動的に省ける
	// ────────────────────────────────────────────────────────────────
	//   ここでは知らせず、当たっている組を記録するだけにする
	//     知らせるのは、前フレームと見比べたあと
	currentPairs_.clear();

	const size_t count = colliderWork_.size();

	for (size_t i = 0; i < count; ++i) {
		for (size_t j = i + 1; j < count; ++j) {

			//   レイヤーで絞る。箱を比べるより先にやる
			//     こちらは & 2回。箱の判定は6回の比較なので、先に軽いほうで落とす
			if (!colliderWork_[i].collider->CanCollideWith(*colliderWork_[j].collider)) {
				continue;
			}

			if (!colliderWork_[i].worldBox.Intersects(colliderWork_[j].worldBox)) {
				continue;
			}

			const uint32_t idA = colliderWork_[i].collider->GetOwner()->GetId();
			const uint32_t idB = colliderWork_[j].collider->GetOwner()->GetId();

			//   小さいほうを a に入れて、組の書き方を1通りに決める
			CollisionPair pair{};
			pair.a = (idA < idB) ? idA : idB;
			pair.b = (idA < idB) ? idB : idA;

			currentPairs_.push_back(pair);
		}
	}

	// ────────────────────────────────────────────────────────────────
	// ③ めり込みを直す
	//   いま作った組を使う
	//   判定より前に置くと、前フレームの組で押し戻すことになり、
	//   着地の瞬間に1フレームだけ床へ埋まって見える
	// ────────────────────────────────────────────────────────────────
	ResolveCollisions();

	// ────────────────────────────────────────────────────────────────
	// ④ 前フレームと見比べて配る
	//   位置を直してから知らせるので、受け取った側は正しい位置を見られる
	// ────────────────────────────────────────────────────────────────
	DispatchCollisions();

	// ────────────────────────────────────────────────────────────────
	// ⑤ 今フレームの記録を、前フレームの記録にする
	//   swap なら中身の引っ越しが起きない（入れ物の持ち手を交換するだけ）
	//   currentPairs_ に残る古い中身は、次フレームの clear() で消える
	// ────────────────────────────────────────────────────────────────
	previousPairs_.swap(currentPairs_);
}

// ════════════════════════════════════════════════════════════════════
// その組が一覧に入っているか
//   組の数はせいぜい数十なので、素直に全部見る
// ════════════════════════════════════════════════════════════════════
bool Scene::HasPair(const std::vector<CollisionPair>& pairs, const CollisionPair& pair) {

	for (const CollisionPair& item : pairs) {
		if (item.a == pair.a && item.b == pair.b) {
			return true;
		}
	}

	return false;
}

// ════════════════════════════════════════════════════════════════════
// 前フレームと見比べて配る
//   ID から実体を引き直すのは、配っている最中に破棄される可能性があるため
//     FindById は破棄済みのオブジェクトに nullptr を返す
// ════════════════════════════════════════════════════════════════════
void Scene::DispatchCollisions() {

	// ───── 今フレームの組 → Enter か Stay ─────
	for (const CollisionPair& pair : currentPairs_) {

		GameObject* a = FindById(pair.a);
		GameObject* b = FindById(pair.b);

		if (a == nullptr || b == nullptr) {
			continue;
		}

		const CollisionPhase phase = HasPair(previousPairs_, pair)
			? CollisionPhase::Stay      // 前フレームにもあった
			: CollisionPhase::Enter;    // 今フレームで初めて当たった

		a->NotifyCollision(phase, *b);
		b->NotifyCollision(phase, *a);
	}

	// ───── 前フレームにあって今フレームに無い組 → Exit ─────
	for (const CollisionPair& pair : previousPairs_) {

		if (HasPair(currentPairs_, pair)) {
			continue;
		}

		GameObject* a = FindById(pair.a);
		GameObject* b = FindById(pair.b);

		//   どちらかが破棄されていたら Exit は配れない
		//     相手の参照を渡せないため
		if (a == nullptr || b == nullptr) {
			continue;
		}

		a->NotifyCollision(CollisionPhase::Exit, *b);
		b->NotifyCollision(CollisionPhase::Exit, *a);
	}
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
// 名前で次のシーンを予約する
//   名前を置くだけ。作るのは Framework の工場
// ════════════════════════════════════════════════════════════════════
void Scene::ChangeScene(const std::string& sceneName, const std::string& params) {

	nextSceneName_ = sceneName;
	nextSceneParams_ = params;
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
// 複製する
//   「書き出して、すぐ読み戻す」だけ
//     コンポーネントをコピーする仕組みを別に作らずに済む
//     保存で動いているものが、そのまま複製でも動く
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::DuplicateGameObject(const GameObject& source) {

	Json data;
	source.Serialize(data);

	GameObject* created = CreateGameObject(source.GetName());
	created->Deserialize(data);

	//   同じ親の下に並べる。親が無ければルートのまま
	created->SetParent(source.GetParent());

	return created;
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
// シーンに置かれたカメラを探す
//   Renderer がライトを探しているのと同じ形
//   毎フレーム呼ばれるが、Editor が1フレームに1回しか呼ばない
// ════════════════════════════════════════════════════════════════════
CameraComponent* Scene::GetMainCamera() const {

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {

		//   止まっているオブジェクトのカメラは使わない
		if (!gameObject->IsRunnable()) {
			continue;
		}

		CameraComponent* camera = gameObject->GetComponent<CameraComponent>();

		if (camera != nullptr && camera->IsEnabled()) {
			return camera;
		}
	}

	return nullptr;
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

// ════════════════════════════════════════════════════════════════════
// ファイルに書き出す
//   親は番号で指す。ポインタは保存できないため
//     0 は「親なし」を表す（ID は 1 から配られる）
// ════════════════════════════════════════════════════════════════════
bool Scene::SaveToFile(const std::string& filePath) const {

	Json root;
	root["version"] = kSceneVersion;

	Json objectArray = Json::array();

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {

		//   消えかけのものは残さない
		if (gameObject->IsDestroyed()) {
			continue;
		}

		Json item;

		//   番号も保存する。読み込みでそのまま付け直すため
		item["id"] = gameObject->GetId();

		const GameObject* parent = gameObject->GetParent();
		item["parentId"] = (parent != nullptr) ? parent->GetId() : 0u;

		gameObject->Serialize(item);

		objectArray.push_back(item);
	}

	root["objects"] = objectArray;

	// ────────────────────────────────────────────────────────────────
	// 書き出す
	//   フォルダが無いと ofstream は静かに失敗する
	// ────────────────────────────────────────────────────────────────
	const std::filesystem::path path(filePath);

	if (path.has_parent_path()) {
		std::filesystem::create_directories(path.parent_path());
	}

	std::ofstream file(path);

	if (!file) {
		return false;
	}

	file << root.dump(4);

	return true;
}

// ════════════════════════════════════════════════════════════════════
// ファイルから読み込む
//   いまの中身は全部消える
//   読めなければ何もしない（いまのシーンは壊さない）
// ════════════════════════════════════════════════════════════════════
bool Scene::LoadFromFile(const std::string& filePath) {

	std::ifstream file(filePath);

	if (!file) {
		return false;
	}

	const Json root = Json::parse(file, nullptr, false);

	if (root.is_discarded() || !root.contains("objects") || !root["objects"].is_array()) {
		return false;
	}

	// ────────────────────────────────────────────────────────────────
	// ① いまの中身を全部消す
	//    デストラクタと同じ段取り。消える前に後始末を配る
	// ────────────────────────────────────────────────────────────────
	const size_t count = gameObjects_.size();

	for (size_t i = 0; i < count; ++i) {
		gameObjects_[i]->NotifyDestroyed();
	}

	gameObjects_.clear();

	//   接触の記録は、指している相手がいなくなるので捨てる
	//     残すと、消えた相手に Exit を配ろうとする
	currentPairs_.clear();
	previousPairs_.clear();
	colliderWork_.clear();

	// ────────────────────────────────────────────────────────────────
	// ② オブジェクトを作る
	//    番号は保存されていたものをそのまま使う
	//      振り直すと、CameraFollow が指している相手がずれる
	// ────────────────────────────────────────────────────────────────
	uint32_t maxId = 0;

	for (const Json& item : root["objects"]) {

		const uint32_t id = item.value("id", 0u);

		//   0 は「未初期化」を表す値。繋ぎ先にできない
		if (id == 0) {
			continue;
		}

		std::unique_ptr<GameObject> gameObject = std::make_unique<GameObject>();

		//   friend なので private に直接書ける
		gameObject->scene_ = this;

		//   名前は Deserialize が入れるので、ここでは空でよい
		gameObject->Initialize(context_, "", id);

		gameObject->Deserialize(item);

		if (id > maxId) {
			maxId = id;
		}

		gameObjects_.push_back(std::move(gameObject));
	}

	// ────────────────────────────────────────────────────────────────
	// ③ 次に配る番号を、使われた最大の次に合わせる
	//    これを忘れると、新しく作ったものが既存と同じ番号になる
	// ────────────────────────────────────────────────────────────────
	nextGameObjectId_ = maxId + 1;

	// ────────────────────────────────────────────────────────────────
	// ④ 親子を繋ぎ直す
	//    全部そろってからでないと、相手がまだ居ないことがある
	// ────────────────────────────────────────────────────────────────
	for (const Json& item : root["objects"]) {

		const uint32_t parentId = item.value("parentId", 0u);

		if (parentId == 0) {
			continue;
		}

		GameObject* child = FindById(item.value("id", 0u));
		GameObject* parent = FindById(parentId);

		if (child != nullptr && parent != nullptr) {
			child->SetParent(parent);
		}
	}

	return true;
}