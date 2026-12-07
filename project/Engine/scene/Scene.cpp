#include "Scene.h"

#include "MathUtility.h"       // DecomposeAffineMatrix
#include "MeshRenderer.h"
#include "Model.h"
#include "PrimitiveDrawer.h"
#include "WinApp.h"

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

	// ③ 全オブジェクト。コンポーネントがここで動く
	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		gameObject->Update();
	}

	// ④ ③の結果を読む処理
	OnLateUpdate();
}

// ════════════════════════════════════════════════════════════════════
// GameObject を作ってシーンに登録する
// ════════════════════════════════════════════════════════════════════
GameObject* Scene::CreateGameObject(const std::string& name) {

	std::unique_ptr<GameObject> gameObject = std::make_unique<GameObject>();
	gameObject->Initialize(context_, name);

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