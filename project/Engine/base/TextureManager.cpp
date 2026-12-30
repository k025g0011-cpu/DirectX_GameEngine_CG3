#include "TextureManager.h"

#include "DirectXCommon.h"
#include "Logger.h"

#include <cassert>

#include <array>	  // std::array
#include <cstring>	  // std::memcpy
#include <optional>   // std::optional
#include <ostream>    // std::ostream

// DirectXTex（main.cpp から移動）
#include "externals/DirectXTex/DirectXTex.h"
#include "externals/DirectXTex/d3dx12.h"

using Microsoft::WRL::ComPtr;

// ════════════════════════════════════════════════════════════════════
// このファイルの中だけで使う関数
//   無名名前空間に入れると、他の .cpp からは見えなくなる
// ════════════════════════════════════════════════════════════════════
namespace {

	// ════════════════════════════════════════
	// GenerateMips関数
	// 読み込み済みの画像にミップマップを付ける
	//   ファイルから読んでもメモリから読んでも、ここから先は同じ
	// ════════════════════════════════════════
	std::optional<DirectX::ScratchImage> GenerateMips(
		DirectX::ScratchImage&& source, const std::string& name, std::ostream& logStream) {

		DirectX::ScratchImage mipImages{};
		HRESULT hr = DirectX::GenerateMipMaps(
			source.GetImages(),
			source.GetImageCount(),
			source.GetMetadata(),
			DirectX::TEX_FILTER_SRGB,
			0,
			mipImages);

		// ミップ生成だけ失敗したときは、元の画像をそのまま使う（描けなくはない）
		if (FAILED(hr)) {
			Log(logStream, "Mipmap generation failed (using base image) : " + name + "\n");
			return std::move(source);
		}

		return std::move(mipImages);
	}

	// ════════════════════════════════════════
	// LoadTexture関数
	// 画像ファイルを読み、ミップマップ付きのデータを CPU 側(RAM)に作る
	// ════════════════════════════════════════
	std::optional<DirectX::ScratchImage> LoadTexture(
		const std::string& filePath, std::ostream& logStream) {

		DirectX::ScratchImage scratchImage{};
		std::wstring filePathW = ConvertString(filePath);
		HRESULT hr = DirectX::LoadFromWICFile(
			filePathW.c_str(), DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, scratchImage);

		if (FAILED(hr)) {
			Log(logStream, "Texture load failed : " + filePath + "\n");
			return std::nullopt;
		}

		return GenerateMips(std::move(scratchImage), filePath, logStream);
	}

	// ════════════════════════════════════════
	// LoadTextureFromMemory関数
	// メモリ上の画像（png / jpg のバイト列）を読む
	//   .glb のように、モデルファイルに画像が埋め込まれている場合に使う
	// ════════════════════════════════════════
	std::optional<DirectX::ScratchImage> LoadTextureFromMemory(
		const void* data, size_t size, const std::string& name, std::ostream& logStream) {

		DirectX::ScratchImage scratchImage{};
		HRESULT hr = DirectX::LoadFromWICMemory(
			data, size, DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, scratchImage);

		if (FAILED(hr)) {
			Log(logStream, "Embedded texture load failed : " + name + "\n");
			return std::nullopt;
		}

		return GenerateMips(std::move(scratchImage), name, logStream);
	}

	// ════════════════════════════════════════
	// CreateTextureResource関数
	// TexMetadata の情報をもとに、GPU 側にテクスチャ用の Resource(空の箱)を作る
	// ※ 中身はまだ空。データの転送は UploadTextureData で行う
	// ════════════════════════════════════════
	ComPtr<ID3D12Resource> CreateTextureResource(
		const ComPtr<ID3D12Device>& device, const DirectX::TexMetadata& metadata) {

		// 1. metadata を基に Resource の設定
		D3D12_RESOURCE_DESC resourceDesc{};
		resourceDesc.Width = UINT(metadata.width);                    // Texture の幅
		resourceDesc.Height = UINT(metadata.height);                   // Texture の高さ
		resourceDesc.MipLevels = UINT16(metadata.mipLevels);              // mipmap の数
		resourceDesc.DepthOrArraySize = UINT16(metadata.arraySize);              // 奥行き or 配列 Texture の配列数
		resourceDesc.Format = metadata.format;                         // Texture の Format
		resourceDesc.SampleDesc.Count = 1;                                       // サンプリングカウント。1固定
		resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION(metadata.dimension); // Texture の次元数

		// 2. 利用する Heap の設定
		D3D12_HEAP_PROPERTIES heapProperties{};
		heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;   // VRAM 上に作る

		// 3. Resource を生成する
		ComPtr<ID3D12Resource> resource = nullptr;
		HRESULT hr = device->CreateCommittedResource(
			&heapProperties,                  // Heap の設定
			D3D12_HEAP_FLAG_NONE,             // Heap の特殊な設定。特になし
			&resourceDesc,                    // Resource の設定
			D3D12_RESOURCE_STATE_COPY_DEST,   // データコピーを受け入れる設定
			nullptr,                          // Clear 最適値。使わないので nullptr
			IID_PPV_ARGS(&resource));         // 作成する Resource ポインタの格納先
		assert(SUCCEEDED(hr));

		return resource;
	}

	// ════════════════════════════════════════
	// UploadTextureData関数
	// 中間リソース(UPLOAD)を経由して、VRAM 上のテクスチャへデータを転送する
	//   戻り値の中間リソースは、転送が完了するまで生かしておく必要がある
	// ════════════════════════════════════════
	[[nodiscard]]
	ComPtr<ID3D12Resource> UploadTextureData(
		const ComPtr<ID3D12Resource>& texture,
		const DirectX::ScratchImage& mipImages,
		DirectXCommon* dxCommon) {

		// 読み込んだ mipImages を、DX12 が読める形式(D3D12_SUBRESOURCE_DATA)に書き換える
		std::vector<D3D12_SUBRESOURCE_DATA> subresources;
		DirectX::PrepareUpload(
			dxCommon->GetDevice().Get(),
			mipImages.GetImages(),
			mipImages.GetImageCount(),
			mipImages.GetMetadata(),
			subresources);

		// 格納に必要なサイズを測り、その大きさで中間リソース(UPLOAD)を作る
		uint64_t intermediateSize =
			GetRequiredIntermediateSize(texture.Get(), 0, UINT(subresources.size()));
		ComPtr<ID3D12Resource> intermediateResource = dxCommon->CreateBufferResource(intermediateSize);

		// 「指定したコピー先へテクスチャデータをコピーしろ」という命令を積む
		UpdateSubresources(
			dxCommon->GetCommandList().Get(),   // ① コピー命令を積む先
			texture.Get(),                      // ② コピー先（VRAM）
			intermediateResource.Get(),         // ③ 中継地点（UPLOAD）
			0,                                  // ④ 中間リソースの何バイト目から使うか
			0,                                  // ⑤ テクスチャの何番目のサブリソースから
			UINT(subresources.size()),          // ⑥ 何個分
			subresources.data());               // ⑦ PrepareUpload で作った案内板の先頭

		// 転送後は読めるよう、COPY_DEST → GENERIC_READ へ状態を遷移させる
		D3D12_RESOURCE_BARRIER barrier{};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		barrier.Transition.pResource = texture.Get();
		barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;     // コピー受け入れのリソースから
		barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ;  // 読むリソースへ
		dxCommon->GetCommandList()->ResourceBarrier(1, &barrier);

		return intermediateResource;
	}

	// ════════════════════════════════════════
	// CreateTextureAndSrv の戻り値
	//  「リソース本体」と「SRV 番号」はセットでしか意味を持たないので、構造体でまとめる
	// ════════════════════════════════════════
	struct CreatedTexture {
		ComPtr<ID3D12Resource> resource;
		uint32_t srvIndex = 0;
	};

	// ════════════════════════════════════════
	// CreateTextureAndSrv関数
	// CPU 上の画像データから、VRAM 上のテクスチャと SRV を一式作る
	//   通常の読み込みとダミー生成で、ここから先の手順は完全に同じ
	// ════════════════════════════════════════
	CreatedTexture CreateTextureAndSrv(
		const DirectX::ScratchImage& mipImages, DirectXCommon* dxCommon) {

		const DirectX::TexMetadata& metadata = mipImages.GetMetadata();

		CreatedTexture result{};

		// ① VRAM 上にテクスチャ本体（中身は空の箱）を作る
		result.resource = CreateTextureResource(dxCommon->GetDevice(), metadata);

		// ② 中間リソース経由で VRAM へ転送するコマンドを積む
		ComPtr<ID3D12Resource> intermediateResource =
			UploadTextureData(result.resource, mipImages, dxCommon);

		// ③ 転送を実行して完了を待つ
		//     待ち終われば中間リソースは用済み。この関数を抜けるとき自動で解放される
		dxCommon->ExecuteAndWait();

		// ④ SRV を置く場所を1つ確保する
		result.srvIndex = dxCommon->AllocateSrv();

		// ⑤ SRV の設定を作って、確保した場所に書き込む
		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = metadata.format;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Texture2D.MipLevels = UINT(metadata.mipLevels);

		dxCommon->GetDevice()->CreateShaderResourceView(
			result.resource.Get(), &srvDesc, dxCommon->GetSrvCpuDescriptorHandle(result.srvIndex));

		return result;
	}

}   // namespace


// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void TextureManager::Initialize(DirectXCommon* dxCommon) {
	assert(dxCommon != nullptr);
	dxCommon_ = dxCommon;

	// 読み込み失敗時の代わりを、先に1枚だけ作っておく
	//   失敗した「その場で」作ると、失敗のたびに増えてしまう
	dummySrvIndex_ = CreateDummyTexture();
}

// ════════════════════════════════════════════════════════════════════
// ダミーテクスチャ（1×1 マゼンタ）を作る
//   ファイルから読まず、メモリ上で画像を組み立てる
// ════════════════════════════════════════════════════════════════════
uint32_t TextureManager::CreateDummyTexture() {

	// ────────────────────────────────────────────────────────────────
	// ① 1×1・ミップ1段・配列1枚ぶんの入れ物を確保する（中身は不定）
	//     フォーマットを _SRGB にするのは、普通のテクスチャと揃えるため
	// ────────────────────────────────────────────────────────────────
	DirectX::ScratchImage image{};
	HRESULT hr = image.Initialize2D(
		DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,   // フォーマット
		1,                                  // 幅
		1,                                  // 高さ
		1,                                  // 配列の枚数
		1);                                 // ミップマップの段数
	// 4バイトの確保に失敗する状況は回復不能
	assert(SUCCEEDED(hr));

	// ────────────────────────────────────────────────────────────────
	// ② ピクセルを書き込む
	//     マゼンタ = 自然界にほぼ無い色。一目で「壊れている」と分かる
	// ────────────────────────────────────────────────────────────────
	constexpr std::array<uint8_t, 4> kDummyPixel = { 255, 0, 255, 255 };   // R, G, B, A
	std::memcpy(image.GetPixels(), kDummyPixel.data(), kDummyPixel.size());

	// ────────────────────────────────────────────────────────────────
	// ③ 以降の手順は通常のテクスチャと同じ
	// ────────────────────────────────────────────────────────────────
	CreatedTexture created = CreateTextureAndSrv(image, dxCommon_);

	// SRV はリソースの寿命を延ばさない。ここで持ち続けないと解放される
	dummyResource_ = created.resource;
	dummyResource_->SetName(L"DummyTexture");

	Log(dxCommon_->GetLogStream(),
		"Dummy texture created : srv=" + std::to_string(created.srvIndex) + "\n");

	return created.srvIndex;
}

// ════════════════════════════════════════════════════════════════════
// キャッシュを探す
// ════════════════════════════════════════════════════════════════════
std::optional<uint32_t> TextureManager::FindCached(const std::string& key) const {

	for (const TextureData& texture : textures_) {
		if (texture.key == key) {
			return texture.srvIndex;
		}
	}
	return std::nullopt;
}

// ════════════════════════════════════════════════════════════════════
// CPU 上の画像を GPU に載せ、一覧に登録する
// ════════════════════════════════════════════════════════════════════
uint32_t TextureManager::RegisterTexture(
	const std::string& key, const DirectX::ScratchImage& mipImages) {

	// VRAM 上にテクスチャを作り、SRV を張る
	CreatedTexture created = CreateTextureAndSrv(mipImages, dxCommon_);

	//   解像度はミップ0段目（元の大きさ）のもの
	const DirectX::TexMetadata& metadata = mipImages.GetMetadata();

	// 一覧に登録する（resource を保持しないと VRAM から消えてしまう）
	TextureData textureData{};
	textureData.key = key;
	textureData.resource = created.resource;
	textureData.srvIndex = created.srvIndex;
	textureData.width = static_cast<uint32_t>(metadata.width);
	textureData.height = static_cast<uint32_t>(metadata.height);
	textures_.push_back(textureData);

	return created.srvIndex;
}

uint32_t TextureManager::Load(const std::string& filePath) {

	// ────────────────────────────────────────────────────────────────
	// ① 既に読み込み済みなら、その番号をそのまま返す
	// ────────────────────────────────────────────────────────────────
	if (std::optional<uint32_t> cached = FindCached(filePath)) {
		return *cached;
	}

	// ────────────────────────────────────────────────────────────────
	// ② 画像ファイルを読み込む（ミップマップ付きで CPU 側に用意される）
	//     失敗したらダミーを返す。失敗はキャッシュしないので、
	//     後からファイルを置いて読み直せば直る
	// ────────────────────────────────────────────────────────────────
	std::optional<DirectX::ScratchImage> mipImages =
		LoadTexture(filePath, dxCommon_->GetLogStream());

	if (!mipImages.has_value()) {
		return dummySrvIndex_;
	}

	// ────────────────────────────────────────────────────────────────
	// ③ GPU に載せて一覧に登録する
	// ────────────────────────────────────────────────────────────────
	const uint32_t srvIndex = RegisterTexture(filePath, *mipImages);

	Log(dxCommon_->GetLogStream(), "Load texture: " + filePath + "\n");

	return srvIndex;
}

// ════════════════════════════════════════════════════════════════════
// メモリ上の画像を読み込んで、SRV ヒープ上の番号を返す
//   .glb のように、画像がモデルファイルに埋め込まれている場合に使う
//   ※ 中で ExecuteAndWait するので、描画コマンドを積んでいる最中は呼ばないこと
// ════════════════════════════════════════════════════════════════════
uint32_t TextureManager::LoadFromMemory(
	const std::string& name, const void* data, size_t size) {

	assert(data != nullptr && size > 0);

	// ① 既に読み込み済みなら、その番号をそのまま返す
	if (std::optional<uint32_t> cached = FindCached(name)) {
		return *cached;
	}

	// ② メモリ上の画像を読み込む
	std::optional<DirectX::ScratchImage> mipImages =
		LoadTextureFromMemory(data, size, name, dxCommon_->GetLogStream());

	if (!mipImages.has_value()) {
		return dummySrvIndex_;
	}

	// ③ GPU に載せて一覧に登録する
	const uint32_t srvIndex = RegisterTexture(name, *mipImages);

	Log(dxCommon_->GetLogStream(), "Load texture (embedded): " + name + "\n");

	return srvIndex;
}

// ════════════════════════════════════════════════════════════════════
// 生のピクセルからテクスチャを作る
// ════════════════════════════════════════════════════════════════════
uint32_t TextureManager::CreateFromPixels(
	const std::string& name, uint32_t width, uint32_t height, const uint8_t* pixels) {

	assert(pixels != nullptr && width > 0 && height > 0);

	// ① 既に作ってあれば、その番号をそのまま返す
	if (std::optional<uint32_t> cached = FindCached(name)) {
		return *cached;
	}

	// ② CPU 側に1枚ぶんの入れ物を作る
	//    ミップマップは作らない（UI は等倍で描くので要らない）
	DirectX::ScratchImage image{};

	if (FAILED(image.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1))) {
		return dummySrvIndex_;
	}

	// ③ 1行ずつ写す
	//    DirectXTex が用意した1行の長さは、こちらの width × 4 と一致しないことがある
	//    （GPU の都合で余白が付く）ので、まとめて1回では写せない
	const DirectX::Image* destination = image.GetImage(0, 0, 0);

	for (uint32_t y = 0; y < height; ++y) {
		std::memcpy(
			destination->pixels + destination->rowPitch * y,
			pixels + static_cast<size_t>(width) * 4 * y,
			static_cast<size_t>(width) * 4);
	}

	// ④ GPU に載せて一覧に登録する
	const uint32_t srvIndex = RegisterTexture(name, image);

	Log(dxCommon_->GetLogStream(), "Create texture (pixels): " + name + "\n");

	return srvIndex;
}

// ════════════════════════════════════════════════════════════════════
// SRV 番号から GPU ハンドルを得る
// ════════════════════════════════════════════════════════════════════
D3D12_GPU_DESCRIPTOR_HANDLE TextureManager::GetSrvGpuHandle(uint32_t srvIndex) const {
	return dxCommon_->GetSrvGpuDescriptorHandle(srvIndex);
}

// ════════════════════════════════════════════════════════════════════
// SRV 番号から元画像の解像度を得る
//   textures_ は srvIndex 順とは限らないので、線形に探す
//   枚数は多くても数十なので、毎フレーム呼んでも問題にならない
// ════════════════════════════════════════════════════════════════════
Vector2 TextureManager::GetTextureSize(uint32_t srvIndex) const {

	for (const TextureData& texture : textures_) {
		if (texture.srvIndex == srvIndex) {
			return Vector2{
				static_cast<float>(texture.width),
				static_cast<float>(texture.height) };
		}
	}

	//   見つからない＝ダミーテクスチャか、登録されていない番号
	//     0 を返すと UV 計算で 0 除算になるので、1×1 として扱う
	return Vector2{ 1.0f, 1.0f };
}