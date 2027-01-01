#pragma once

#include <cstdint>
#include <string>

#include "ModelData.h"

// ════════════════════════════════════════════════════════════════════
// 基本形状の ModelData をプログラムで生成する
//   ファイルを読まずに ModelData を作る点以外、AssimpLoader と同じ立場
//   状態を持たないので名前空間にまとめる
// ════════════════════════════════════════════════════════════════════
namespace PrimitiveModel {

	/// <summary>緯度経度で分割した球を作る</summary>
	///   直径 1（半径 0.5）で作る。大きさは Transform のスケールで決める
	/// <param name="subdivision">分割数。頂点は (n+1)^2 個、インデックスは n*n*6 個</param>
	/// <param name="texturePath">貼るテクスチャのパス。空ならテクスチャ無し（白扱い）</param>
	/// <returns>インデックス付きの ModelData</returns>
	ModelData CreateSphere(uint32_t subdivision, const std::string& texturePath = "");

	/// <summary>XY 平面に置いた四角形を1枚作る（パーティクルの粒・看板などに使う）</summary>
	/// <param name="size">一辺の長さ。1.0f なら -0.5 〜 +0.5 の範囲に収まる</param>
	/// <param name="texturePath">貼るテクスチャのパス。空ならテクスチャ無し（白扱い）</param>
	/// <returns>インデックスを使わない ModelData（頂点6個）</returns>
	/// <remarks>
	///   四角形1枚ではインデックスの節約効果がほとんど無いため、
	///   頂点6個をそのまま並べる。バッファが1本で済み、使う側が単純になる
	/// </remarks>
	ModelData CreatePlane(float size = 1.0f, const std::string& texturePath = "");

	/// <summary>原点を中心にした立方体を作る</summary>
	///   面ごとに頂点を分けるので、角がはっきり出る（24頂点・36インデックス）
	///   大きさは Transform のスケールで変えるので、ここは 1 を既定にする
	/// <param name="size">一辺の長さ</param>
	/// <param name="texturePath">貼るテクスチャのパス。空ならテクスチャ無し</param>
	ModelData CreateBox(float size = 1.0f, const std::string& texturePath = "");

}   // namespace PrimitiveModel