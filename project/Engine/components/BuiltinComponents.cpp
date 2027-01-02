#include "BuiltinComponents.h"

#include "ComponentRegistry.h"

// 登録するコンポーネント
#include "AudioSource.h"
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

	//   登録した順にメニューへ並ぶので、分類ごとにまとめて書く
	registry.Register<MeshRenderer>("MeshRenderer", ComponentCategory::kRender);
	registry.Register<ParticleEmitter>("ParticleEmitter", ComponentCategory::kRender);

	registry.Register<Rotator>("Rotator", ComponentCategory::kMotion);
	registry.Register<PlayerMover>("PlayerMover", ComponentCategory::kMotion);
	registry.Register<GravityBody>("GravityBody", ComponentCategory::kMotion);
	registry.Register<Respawn>("Respawn", ComponentCategory::kMotion);

	registry.Register<CameraComponent>("Camera", ComponentCategory::kCamera);
	registry.Register<CameraFollow>("CameraFollow", ComponentCategory::kCamera);

	registry.Register<BoxCollider>("BoxCollider", ComponentCategory::kCollision);
	registry.Register<CollisionProbe>("CollisionProbe", ComponentCategory::kCollision);
	registry.Register<TriggerEvent>("TriggerEvent", ComponentCategory::kCollision);

	registry.Register<AudioSource>("AudioSource", ComponentCategory::kAudio);

	registry.Register<Lifetime>("Lifetime", ComponentCategory::kLifetime);
	registry.Register<Spawner>("Spawner", ComponentCategory::kLifetime);

	registry.Register<DirectionalLightComponent>("DirectionalLight", ComponentCategory::kLight);
	registry.Register<PointLightComponent>("PointLight", ComponentCategory::kLight);
	registry.Register<SpotLightComponent>("SpotLight", ComponentCategory::kLight);

	registry.Register<LifecycleProbe>("LifecycleProbe", ComponentCategory::kDebug);
}