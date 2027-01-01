#include "BuiltinComponents.h"

#include "ComponentRegistry.h"

// 登録するコンポーネント
#include "Lifetime.h"
#include "LifecycleProbe.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "ParticleEmitter.h"
#include "Rotator.h"
#include "Spawner.h"
#include "BoxCollider.h"
#include "CollisionProbe.h"
#include "PlayerMover.h"
#include "CameraComponent.h"
#include "CameraFollow.h"
#include "GravityBody.h"
#include "Respawn.h"
#include "TriggerEvent.h"

// ════════════════════════════════════════════════════════════════════
// 組み込みコンポーネントの登録
//   ここだけが「どんなコンポーネントがあるか」を知っている
//   Framework に書かないのは、道具を足すたびに Framework が
//   コンポーネントのヘッダを増やしていくことになるため
//
//   第2引数の文字列は GetTypeName() と同じにすること
//     インスペクタの見出しと、追加メニューの名前が食い違わないようにする
// ════════════════════════════════════════════════════════════════════
void RegisterBuiltinComponents(ComponentRegistry& registry) {

	// ───── 見た目 ─────
	registry.Register<MeshRenderer>("MeshRenderer");
	registry.Register<ParticleEmitter>("ParticleEmitter");

	// ───── 動き ─────
	registry.Register<Rotator>("Rotator");
	registry.Register<PlayerMover>("PlayerMover");
	registry.Register<GravityBody>("GravityBody");
	registry.Register<Respawn>("Respawn");

	// ───── カメラ ─────
	registry.Register<CameraComponent>("Camera");
	registry.Register<CameraFollow>("CameraFollow");

	// ───── 当たり判定 ─────
	registry.Register<BoxCollider>("BoxCollider");
	registry.Register<CollisionProbe>("CollisionProbe");
	registry.Register<TriggerEvent>("TriggerEvent");

	// ───── 寿命と生成 ─────
	registry.Register<Lifetime>("Lifetime");
	registry.Register<Spawner>("Spawner");

	// ───── ライト ─────
	registry.Register<DirectionalLightComponent>("DirectionalLight");
	registry.Register<PointLightComponent>("PointLight");
	registry.Register<SpotLightComponent>("SpotLight");

	// ───── デバッグ ─────
	registry.Register<LifecycleProbe>("LifecycleProbe");
}