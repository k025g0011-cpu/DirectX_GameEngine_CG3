#pragma once

// 前方宣言（ポインタしか持たないので #include 不要）
class WinApp;
class DirectXCommon;
class TextureManager;
class ModelManager;
class AssetDatabase;
class Object3dPipeline;
class ParticlePipeline;
class PrimitiveDrawer;
class UIDrawer;
class Input;
class InputActions;
class GameTime;
class ComponentRegistry;
class AudioManager;

// ════════════════════════════════════════════════════════════════════
// エンジンが提供する道具一式
//   シーンに「使っていいもの」をまとめて渡すための箱
//   すべて借り物。シーンは1つも所有しない
//
//   道具が増えたらここにメンバを足すだけでよく、
//   各シーンの Initialize の宣言を書き換える必要がない
// ════════════════════════════════════════════════════════════════════
struct EngineContext {
	WinApp* winApp = nullptr;
	DirectXCommon* dxCommon = nullptr;
	TextureManager* textureManager = nullptr;
	ModelManager* modelManager = nullptr;
	AssetDatabase* assetDatabase = nullptr;
	Object3dPipeline* object3dPipeline = nullptr;
	ParticlePipeline* particlePipeline = nullptr;
	PrimitiveDrawer* primitiveDrawer = nullptr;
	UIDrawer* uiDrawer = nullptr;
	Input* input = nullptr;
	//   名前で入力を引く表。ゲーム側はこちらを使う
	InputActions* inputActions = nullptr;
	GameTime* gameTime = nullptr;
	//   コンポーネントの型の一覧（名前から作るための表）
	//     インスペクタの「コンポーネントを追加」と、シーンの読み込みが使う
	ComponentRegistry* componentRegistry = nullptr;
	//   音の読み込みと再生
	AudioManager* audioManager = nullptr;
};