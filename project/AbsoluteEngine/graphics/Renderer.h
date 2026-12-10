#pragma once

#include <array>
#include <chrono>
#include <memory>
#include <vector>
#include <wrl.h>
#include <d3d12.h>

#include "graphics/texture/RenderTexture.h"
#include "graphics/texture/DepthTexture.h"
#include "graphics/texture/PlanarReflection.h"
#include "graphics/CloudSeaSettings.h"
#include "graphics/VolumeCloudSettings.h"
#include "graphics/VolumeCloudQuality.h"
#include "graphics/cloud/CloudVolume.h"
#include "graphics/SeaSkySettings.h"
#include "graphics/TransitionStyle.h"

#include "LightTypes.h"
#include "Matrix.h"
#include "Method.h"
#include "BlendMode.h"
#include "graphics/particle/GPUParticle.h"
#include "primitive/ShapeMesh.h"

class UnifiedPipeline;
class DirectXCommon;
class ModelInstance;
class Sprite;
class Skybox;
class PrimitiveDrawer;
class RibbonDrawer;
class SpriteBatchDrawer;
struct SpriteVertex;
class RibbonTrail;
class ParticleManager;
class Camera;
class ArcRing;
class EnergyOrb;
struct EnergyRibbonStyle;
class EnergyRibbonParamsRing;
class ShieldDome;
class TornadoMesh;
class StandardMeshes;
class CloudNoiseTextures;
class CloudObjectGpuData;
struct ID3D12Resource;
class TextureResource;

// GPU 定数バッファ型
struct CameraForGPU {
  Vector3 worldPosition{};
  float pad = 0.0f;
};

static constexpr int kMaxDirLights = 4;
struct alignas(16) DirectionalLightCB {
  float color[4];
  float direction[3];
  float intensity;
  int32_t enabled;
  float pad0[3];
};

struct alignas(16) DirectionalLightGroupCB {
  int32_t count;
  float padCount[3];
  DirectionalLightCB lights[kMaxDirLights];
  int32_t enabled;
  float padEnabled[3];
};

struct alignas(16) PointLightCB {
  float color[4];
  float position[3];
  float intensity;
  float radius;
  float decay;
  int32_t enabled;
  float pad0;
};

static constexpr int kMaxPointLights = 16;
struct alignas(16) PointLightGroupCB {
  int32_t count;
  float padCount[3];
  PointLightCB lights[kMaxPointLights];
  int32_t enabled;
  float padEnabled[3];
};

static constexpr int kMaxSpotLights = 8;
struct alignas(16) SpotLightCB {
  float color[4];
  float position[3];
  float intensity;
  float direction[3];
  float distance;
  float decay;
  float cosAngle;
  int32_t enabled;
  float pad0;
};

struct alignas(16) SpotLightGroupCB {
  int32_t count;
  float padCount[3];
  SpotLightCB lights[kMaxSpotLights];
  int32_t enabled;
  float padEnabled[3];
};

class Renderer {
public:
  template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

  // シングルトンの取得（実体は.cpp）
  static Renderer *GetInstance();

  void Initialize(DirectXCommon *dx);

  // シーン層向け API
  void SetCamera(const Camera &camera);
  void SetDirectionalLights(const std::vector<DirLight> &lights,
                            bool groupEnabled);
  void SetPointLights(const std::vector<PointLight> &lights, bool groupEnabled);
  void SetSpotLights(const std::vector<SpotLight> &lights, bool groupEnabled);

  float GetScreenWidth() const;
  float GetScreenHeight() const;
  float GetAspectRatio() const;

  DirectXCommon *GetDX() const { return dx_; }
  // ボリューム雲が共通で使う 3D ノイズ(起動時に生成済み。生成に失敗していたら IsInitialized() が false)
  const CloudNoiseTextures *GetCloudNoise() const { return cloudNoise_.get(); }
  const Matrix4x4 &GetViewMatrix() const { return view_; }
  const Matrix4x4 &GetProjectionMatrix() const { return proj_; }

  ComPtr<ID3D12Resource> CreateBuffer(size_t size);
  ComPtr<ID3D12Resource> CreateUploadBuffer(size_t size);
  ComPtr<ID3D12Resource> CreateUAVBuffer(size_t size);

  // 環境マップ設定（CubeMap）を追加
  void SetEnvironmentMap(const std::shared_ptr<TextureResource>& texture) {
    environmentMap_ = texture;
  }

  // 描画メソッド群
  void DrawModel(ModelInstance *model);
  // 島が蘇る見た目(次の島の解放)で描く。DrawModel と同じ描き方で、ピクセルシェーダーだけが IslandRevive.PS.hlsl。
  // 蘇りの値は、ModelInstance::SetCrackParam で渡す(読み替えの取り決めは、IslandRevive.PS.hlsl の冒頭)。反射パスでは、通常の描き方になる
  void DrawIslandReviveModel(ModelInstance *model);
  void DrawSprite(Sprite *sprite);
  // たくさんの四角形(文字など)を、1 回の描画命令でまとめて描く(BitmapFont が使う)。
  // vertices は quadCount * 4 個で、1 クワッドの並びは Sprite の単位四角形と同じ(左下、左上、右下、右上)。
  // 位置は画面ピクセル座標(Sprite と同じ座標系)。texture はアトラスの SRV、color は全クワッド共通の乗算色。
  // 頂点は内部の共有バッファへコピーされるので、呼び出し後に配列を使い回してよい。
  // 1 フレームの上限(SpriteBatchDrawer::kMaxQuads / kMaxDraws)を超えた分は描かない。
  // 雲の合成のあとは、DrawSprite と同じく深度なしのパイプラインに切り替わる
  void DrawSpriteQuads(const SpriteVertex *vertices, uint32_t quadCount,
                       D3D12_GPU_DESCRIPTOR_HANDLE texture, const Vector4 &color,
                       BlendMode blendMode = BlendMode::Alpha);
  void DrawSkybox(Skybox *skybox);
  // 手続き生成の空(グラデーション・太陽・雲)を全画面で描く(最奥)。sunDirection は太陽へ向かう向き、
  // time は雲が風で流れるアニメーション用の秒。雲の位置はカメラ位置から求める。
  // worldOffset: カメラ位置に足す「ワールドの原点のずれ」。描画用の座標を小さく保つために巻き戻している場合、
  // 巻き戻した分を渡すと、雲の模様が巻き戻しをまたいで連続する(巻き戻していなければ {0,0,0})
  void DrawSky(const Vector3 &sunDirection, float time, const Vector3 &worldOffset = {0.0f, 0.0f, 0.0f});
  // 水面を全画面パスで描く(空の直後・オブジェクトの前)。time は波のアニメーション用の秒
  // worldOffset は DrawSky と同じ(波の模様が巻き戻しをまたいで連続する)。
  // worldWrapLength: 巻き戻し 1 回分の長さ(z)。worldOffset.z はその整数倍で渡す。波の位相はこの 2 つから厳密に求める
  // (大きな座標を float に載せると sin の位相が荒れるため)。巻き戻していなければ 0
  void DrawWater(const Vector3 &sunDirection, float time, const Vector3 &worldOffset = {0.0f, 0.0f, 0.0f}, float worldWrapLength = 0.0f);
  // 雲海(空と、自機の下に広がる雲の海)を全画面パスで描く(最奥。スカイボックスの代わり)。
  // カメラは SetCamera で渡したものを使う。雲の模様の位置はカメラ位置から求める(ワールドに固定され、自機が進むと後ろへ流れる)。
  // 座標が大きくなっても模様が崩れないよう、カメラ位置は「整数のマス番号 + 小数」に分けてシェーダーへ渡す
  void DrawCloudSea(const CloudSeaSettings &settings);
  // 新方式の雲海の背景(空)を全画面パスで描く(最奥。旧方式の DrawCloudSea の代わり)。
  // 空のグラデーション・太陽・雲の切れ間の下の層だけを描く(雲は、AddVolumeCloud の層が担う)。カメラは SetCamera で渡したものを使う
  void DrawSeaSky(const SeaSkySettings &settings);
  // 同じフレームに依頼できるボリューム雲の最大数
  static constexpr size_t kMaxVolumeClouds = 4;
  // ボリューム雲(箱や層)を、このフレームに描くよう依頼する。毎フレーム、シーンの Draw の中で、描きたい数だけ呼ぶ
  // (最大 kMaxVolumeClouds 個。それ以上は無視する)。
  // 実際の描画は EndRenderScene の中で、物体とパーティクルを描いたあと・ポストエフェクトの前に行う
  // (シーンの深度を読んで、物体の手前の雲だけを重ねるため)。カメラは SetCamera で渡したものを使う。
  // 重なる雲は、奥(遠い方)から手前の順に追加すること(追加した順に重ねるため)。
  // 同じフレームの雲は、解像度の分母をそろえて描く(深度の縮小を 1 回で済ませるため。いちばん粗い分母に合わせる)。
  // sunDirection: 太陽へ向かう向き(正規化は内部で行う)、time: 雲が風で流れるアニメーション用の秒。
  // 3D ノイズの生成に失敗しているときや、settings.enabled が false のときは何もしない
  void AddVolumeCloud(const VolumeCloudSettings &settings, const Vector3 &sunDirection, float time);
  // 地形の雲(CloudVolume の一覧)を、まとめて 1 回で描くよう依頼する。AddVolumeCloud と同じ並びの 1 件として扱うので、
  // 重ねる順は呼んだ順(雲海の層より後に呼ぶ)。1 フレームに 1 回まで(2 回目以降は無視する)。
  // look: 全部の雲で共通の見た目(箱の位置と大きさは使わない)。濃さは look.density に雲ごとの倍率を掛ける。
  // volumes は、このフレームの描画が終わるまで(EndRenderScene まで)生きていること
  void AddCloudObjects(const VolumeCloudSettings &look, const std::vector<CloudVolume> &volumes, const Vector3 &sunDirection,
                       float time);
  // 依頼済みのボリューム雲を、今ここで描いてシーンへ合成する(通常は EndRenderScene の中で描かれる)。
  // 雲は深度を見て重ねるので、深度を持たないスプライトは、先に描くと雲に隠れる。雲より手前に出したいスプライト
  // (見出しなど)は、この関数を呼んだあと、EndRenderScene の前に DrawSprite する。
  // この関数の後ろのスプライトは、深度なしの専用パイプラインで描かれる(Alpha ブレンドのみ対応)。BeginRenderScene で解除される
  void FlushVolumeClouds();
  // ボリューム雲の品質の自動調整(実測の GPU 時間に合わせて、解像度とステップ数を上げ下げする。全ての雲に同じ段を適用する)。
  // AddVolumeCloud に渡した設定は「基準」で、描くときだけ、今の段に合わせて軽くした値で上書きされる。
  // 設定や現在の段の確認用(調整 UI が使う)
  // ボリューム雲の品質の自動調整(段と、GPU 時間)を読み取り専用で返す
  const VolumeCloudQuality &GetVolumeCloudQuality() const { return volumeCloudQuality_; }
  // 品質の自動調整の設定を差し替える(調整窓は、GetConfig のコピーを編集して、ここで戻す)
  void SetVolumeCloudQualityConfig(const VolumeCloudQualityConfig &config) { volumeCloudQuality_.SetConfig(config); }
  // depthTest: 深度テストあり(書き込みなし)で描く。Alpha ブレンドのみ対応(他では無視)
  // filter: 描くグループの選び方(既定はすべて)
  void DrawParticles(ParticleManager *pm,
                     BlendMode blendMode = BlendMode::Alpha,
                     bool depthTest = false,
                     ParticleDrawFilter filter = ParticleDrawFilter::All);
  // blendMode: GPU パーティクルの描画に使うブレンドモード（デフォルト Alpha）
  // writeDepth: true なら粒が深度を書く。ボリューム雲の合成の前に描く粒で、雲のもやでかすませたいときに使う
  // (雲の合成は深度を見るので、深度を書かない粒は、視線の奥まで続く雲に覆われてしまう)
  void DrawGPUParticles(BlendMode blendMode = BlendMode::Alpha, bool writeDepth = false);
  // GPU パーティクルの発光パス: 同じ粒を、加算で、熱さの色・速度の向きの尾・ちらつきつきで描く。
  // FlushVolumeClouds で雲を合成したあと(描画先が色だけ)に呼ぶ。深度は、シーンの深度を読んで自分で比べる(島などの後ろの粒は隠れる)。
  // DrawGPUParticles(同じフレームで先に呼ぶ。粒の更新を兼ねる)のあとに呼ぶこと。雲を合成していないフレームは何もしない。
  // 見出しなどのスプライトより前に呼ぶ(発光が見出しの上に重ならないように)
  void DrawGPUParticleGlow(const GPUGlowParams &params);
  // GPU パーティクルを、ボリューム雲の合成のあとに描く(雲の中・雲の前に浮かぶ粒を、雲に隠されないようにする)。
  // 粒の更新(Emit / Update の compute)は今ここで行い、描画だけを EndRenderScene の雲の合成のあとへ回す。
  // 雲のあとの描画先は深度が無いので、物体との前後の隠れはなく、粒は常に手前へ重なる(雲の依頼が無いフレームは、通常どおり深度テストする)。
  // 毎フレーム、描きたいときに呼ぶ。1 フレームに複数回呼ぶと、更新だけが重なるので、1 回にすること
  void DrawGPUParticlesAfterClouds(BlendMode blendMode = BlendMode::Alpha);
  void DrawLine(const Vector3 &start, const Vector3 &end, const Vector4 &color);
  void DrawGrid(float size, int divisions, const Vector4 &color);
  void RenderPrimitives();
  // エフェクト用描画メソッド（中身はDrawModelとほぼ同じだがパイプラインが違う）
  // writeDepth: true のとき、深度バッファへ書き込む(アルファが 0.5 以下の画素は捨てるので、文字や模様の形のまま書かれる)。
  //             ボリューム雲のように、深度を見て後から描かれるものが、このモデルの手前だけに描かれるようになる。
  //             半透明のエフェクトの後ろを透けさせたいときは false のまま使う
  void DrawEffectModel(ModelInstance *model, bool writeDepth = false);
  // 演出用の形のメッシュ(輪、筒など。ShapeMesh)を描く。形は MeshShapes で作り、位置と見た目は ShapeMesh::SetTransform / SetMaterial で、
  // 描く前に決めておく。cull で面の描き方(両面 / 表だけ)を選ぶ(形と独立)。加算合成で、深度は見る(書かない)
  void DrawShapeMesh(const ShapeMesh *mesh, D3D12_GPU_DESCRIPTOR_HANDLE textureHandle, ShapeCull cull);
  // 切れ目のある輪(板 1 枚 + シェーダー)を描く。形と色は ArcRing::SetParams、位置と向きは SetBillboardTransform で、描く前に決めておく。
  // アルファ合成で、深度は見る(書かない)。シーンの Draw の中で、物体を描いたあとに呼ぶ
  void DrawArcRing(ArcRing *ring);
  // ArcRing の板と定数バッファを、このレンダラーのデバイスで作る(アプリ側が、デバイスを直接触らずに済むようにする窓口)。失敗したら false
  bool InitializeArcRing(ArcRing &ring);
  // 渦巻く光の玉(板 1 枚 + シェーダー)を描く。形と色は EnergyOrb::SetParams、位置と向きは SetBillboardTransform で、描く前に決めておく。
  // アルファ合成で、深度は見ない。雲の合成のあと(描画先が色だけのとき)にだけ描く(それ以外では、何も描かない)
  void DrawEnergyOrb(EnergyOrb *orb);
  // EnergyOrb の板と定数バッファを、このレンダラーのデバイスで作る。失敗したら false
  bool InitializeEnergyOrb(EnergyOrb &orb);
  // エネルギーのリボン(光の帯)を描く。帯の形は RibbonTrail、色と模様は style で決める。
  // アルファ合成で、深度は見ない。雲の合成のあと(描画先が色だけのとき)にだけ描く(それ以外では、何も描かない)
  void DrawEnergyRibbon(const RibbonTrail &trail, const EnergyRibbonStyle &style);
  // シールドのドーム(三角形の格子の球)を描く。形と状態は ShieldDome::SetParams / SetTransform で、描く前に決めておく。
  // 通常は、深度テストで、手前の物の後ろを隠す。雲の合成のあと(FlushVolumeClouds のあと)は、シーンの深度を読んで隠す
  void DrawShieldDome(ShieldDome *dome);
  // ShieldDome のメッシュと定数バッファを、このレンダラーのデバイスで作る。失敗したら false
  bool InitializeShieldDome(ShieldDome &dome);
  // 竜巻を描く。形と色は TornadoMesh::SetParams / SetTransform で、描く前に決めておく。
  // アルファ合成で、シーンの深度を読んで手前の物の後ろは隠す。雲の合成のあと(描画先が色だけのとき)にだけ描く(それ以外では、何も描かない)
  void DrawTornado(TornadoMesh *tornado);
  // TornadoMesh のメッシュと定数バッファを、このレンダラーのデバイスで作る。失敗したら false
  bool InitializeTornado(TornadoMesh &tornado);
  // 軌跡(リボン)を、カメラに面を向けた帯として描く。シーンの Draw の中で、描きたい軌跡の数だけ呼ぶ。
  // blendMode: Add(既定。加算で光らせる。暗い背景向き)か Alpha(通常のアルファ合成。明るい背景でも、色が白く飛ばない)。それ以外は Add として描く
  void DrawRibbon(const RibbonTrail &trail, BlendMode blendMode = BlendMode::Add);

  enum class PostProcessMode {
    Normal,
    Grayscale,
    Sepia,
    Vignette,
    BoxFilter,
    GaussianFilter,
    LuminanceBasedOutline,
    DepthBasedOutline,
    RadialBlur,
    Dissolve,
    Random
  };
  void DrawFullscreen(D3D12_GPU_DESCRIPTOR_HANDLE textureHandle, PostProcessMode mode = PostProcessMode::Normal, D3D12_GPU_DESCRIPTOR_HANDLE depthOrMaskTextureHandle = {});
  // Vignette(画面の周囲を、色に寄せる)。周囲ほど暗く(= 色に近く)なる。色は黒、強さは 1 の既定(従来どおりの暗転)
  void SetVignetteParam(float scale, float powValue);
  // 色と強さ付き。周囲を color へ寄せる(黒なら暗転、赤なら赤い枠)。strength は 0(効果なし)〜 1(最大)
  void SetVignetteParam(float scale, float powValue, const Vector3& color, float strength);
  void SetBoxFilterParam(int32_t k);
  void SetGaussianFilterParam(int32_t k, float sigma, const Vector2& direction);
  void SetDepthBasedOutlineParam(const Matrix4x4& projectionInverse);
  void SetRadialBlurParam(const Vector2& center, float blurWidth);
  void SetDissolveParam(float threshold, float edgeRange, const Vector3& edgeColor, const Vector3& maskColor);
  void SetDissolveMaskTexture(const std::shared_ptr<TextureResource>& tex) { dissolveMaskTexture_ = tex; }
  void SetRandomParam(float time);

  // --- 平面反射(水面に映る物体) ---
  // 反射用の描画先を作る(2 回目以降は何もしない)。大きさは本編の描画先と同じにする(画面座標が揃うため)
  void InitializePlanarReflection(uint32_t width, uint32_t height);
  // 反射パスの開始/終了。水面を描く(DrawWater)前に毎フレーム行う(物体が無くても、背景を透明にするために呼ぶ)。
  // 間に呼んだ DrawModel は、planeHeight を軸に上下反転した鏡像として反射用の描画先へ描かれる。
  // 本編の描画先は BeginRenderScene で切り替わるので、この 2 つは BeginRenderScene より前に呼ぶこと
  void BeginReflectionPass(float planeHeight);
  void EndReflectionPass();

  // --- 高レベル レンダリングAPI ---
  void InitializePostProcess(uint32_t width, uint32_t height);
  void BeginRenderScene();
  void EndRenderScene(const Matrix4x4& projInverse);
  
  PostProcessMode GetPostProcessMode() const { return postProcessMode_; }
  void SetPostProcessMode(PostProcessMode mode) { postProcessMode_ = mode; }

  // --- プレイ中のレンズの水滴 ---
  // ここまでに描いた画面を屈折させて、レンズに付いた水滴を重ねる(画面遷移の水滴と同じシェーダー)。
  // HUD など、歪ませたくないものより前に呼ぶ(この関数のあとに描いたものは歪まない)。
  // edge: 水滴を画面の縁へ寄せる設定と、数と見た目。wetness: 濡れ具合(0 から 1。大きいほど水滴が多い)。
  // wetSeconds: 水滴が付き始めてからの秒(大粒が流れる位置に使う)。
  // 依頼済みのボリューム雲は、ここで先に合成する(FlushVolumeClouds と同じ。以降のスプライトは深度なしで描かれる)。
  // wetness が 0 以下のときと、画面遷移の覆いの間(遷移の水滴を優先する)は、何もしない
  void DrawLensDrops(const LensEdgeStyle &edge, float wetness, float wetSeconds);

  // --- 画面遷移の覆い ---
  // ポストエフェクトのあと(画面へ出す直前)に、覆い具合 cover(0 = 透明、1 = 完全に覆う)で style の効果をかける。
  // 毎フレーム、シーンの Draw の前に呼ぶ。cover が 0 以下のフレームは何もしない
  // time: 遷移を始めてからの経過(秒)。覆い具合と違い、晴れる間も増え続ける(雲の流れ、水滴の流れに使う)
  // duration: 遷移全体の長さ(秒)。雲を抜ける遷移が、time / duration で層をどこまで昇ったかを決める
  void SetTransition(const TransitionStyle &style, float cover, float time, float duration);
  void ClearTransition() { transitionCover_ = 0.0f; }

  // 水滴の縁寄せの、ImGui での調整用の上書き(有効にすると、すべての遷移の設定を、この値で上書きする)。
  // 以前は、ヘッダの関数内 static(グローバルな状態)に持っていた。読むのはこのクラスの描画だけなので、メンバとして持たせた。
  // 書き換えは Set だけを通す(呼び出し側は、Get の値をコピーして編集し、Set で戻す)
  const LensEdgeDebugOverride &GetLensEdgeOverride() const { return lensEdgeOverride_; }
  void SetLensEdgeOverride(const LensEdgeDebugOverride &override) { lensEdgeOverride_ = override; }

  D3D12_GPU_DESCRIPTOR_HANDLE GetPostProcessTextureSrv() const {
      if (postProcessTexture_) return postProcessTexture_->GetSrvGpuHandle();
      return {};
  }

  void DispatchSkinning(ModelInstance* instance);

  ~Renderer();

private:
  Renderer();

  void InitSkinningPipeline_();

  DirectXCommon *dx_ = nullptr;
  
  // CS Skinning
  ComPtr<ID3D12RootSignature> skinningRootSignature_;
  ComPtr<ID3D12PipelineState> skinningPipelineState_;

  Matrix4x4 view_ = MakeIdentity4x4();
  Matrix4x4 proj_ = MakeIdentity4x4();

  ComPtr<ID3D12Resource> cameraCB_;
  CameraForGPU *cameraMapped_ = nullptr;

  ComPtr<ID3D12Resource> directionalLightCB_;
  DirectionalLightGroupCB *directionalLightMapped_ = nullptr;

  ComPtr<ID3D12Resource> pointLightCB_;
  PointLightGroupCB *pointLightMapped_ = nullptr;

  ComPtr<ID3D12Resource> spotLightCB_;
  SpotLightGroupCB *spotLightMapped_ = nullptr;

  std::unique_ptr<UnifiedPipeline> objPipelineOpaque_;
  std::unique_ptr<UnifiedPipeline> islandRevivePipeline_; // 島が蘇る見た目(DrawIslandReviveModel)
  // DrawModel の本体。pipelineOverride が nullptr でなければ、通常のモデルのパイプラインの代わりに使う(反射パスを除く)
  void DrawModelInternal_(ModelInstance *model, UnifiedPipeline *pipelineOverride);
  // ライト(平行光、点光源、スポットライト)とカメラの定数バッファを、ルートパラメータ 3 〜 6 に設定する。
  // モデルの描画と、エフェクトのモデルの描画が共有する(シェーダがこれらを参照するので、光らない見た目でも設定が要る)
  void BindLightAndCameraCBs_(ID3D12GraphicsCommandList *cmdList);
  std::unique_ptr<UnifiedPipeline> objPipelineWireframe_;
  std::unique_ptr<UnifiedPipeline> objPipelineMirrored_; // 反射パス用(鏡映で巻き順が逆になるので、表裏の判定を反転)
  std::unique_ptr<UnifiedPipeline> skinnedPipelineOpaque_;
  std::unique_ptr<UnifiedPipeline> skinnedPipelineWireframe_;
  std::unique_ptr<UnifiedPipeline> skyboxPipeline_;
  std::unique_ptr<UnifiedPipeline> skyPipeline_;
  std::unique_ptr<UnifiedPipeline> waterPipeline_;
  std::unique_ptr<UnifiedPipeline> cloudSeaPipeline_;
  std::unique_ptr<UnifiedPipeline> transitionPipeline_;
  std::unique_ptr<UnifiedPipeline> lensDropsPipeline_; // 画面遷移の 2 つ目のパス(レンズの水滴)

  std::unique_ptr<UnifiedPipeline> spritePipelineAlpha_;
  std::unique_ptr<UnifiedPipeline> spritePipelineAlphaColorOnly_; // 深度バッファなしで描く版(雲の合成のあとに使う)
  bool spriteColorOnly_ = false; // true の間、スプライトは深度なしのパイプラインで描く
  bool gpuParticlesAfterCloudsPending_ = false; // true の間、EndRenderScene の雲の合成のあとに GPU パーティクルを描く
  BlendMode gpuParticlesAfterCloudsBlend_ = BlendMode::Alpha;
  std::unique_ptr<UnifiedPipeline> spritePipelineAdd_;
  std::unique_ptr<UnifiedPipeline> spritePipelineSub_;
  std::unique_ptr<UnifiedPipeline> spritePipelineMul_;
  std::unique_ptr<UnifiedPipeline> spritePipelineScreen_;

  std::unique_ptr<UnifiedPipeline> particlePipelineAlpha_;
  std::unique_ptr<UnifiedPipeline> particlePipelineAlphaDepth_; // 深度テストあり版
  std::unique_ptr<UnifiedPipeline> particlePipelineAlphaColorOnly_; // 雲の合成のあと(描画先が色だけ)の版
  std::unique_ptr<UnifiedPipeline> particlePipelineAdd_;
  std::unique_ptr<UnifiedPipeline> particlePipelineSub_;
  std::unique_ptr<UnifiedPipeline> particlePipelineMul_;
  std::unique_ptr<UnifiedPipeline> particlePipelineScreen_;

  UnifiedPipeline *GetSpritePipeline_(BlendMode mode);
  UnifiedPipeline *GetParticlePipeline_(BlendMode mode);

  std::shared_ptr<TextureResource> environmentMap_;

  struct TransformCB {
    Matrix4x4 WVP;
  };

  std::unique_ptr<UnifiedPipeline> primitivePipeline_;
  std::unique_ptr<PrimitiveDrawer> primitiveDrawer_;
  ComPtr<ID3D12Resource> primitiveTransformCB_;
  TransformCB *primitiveTransformMapped_ = nullptr;

  std::unique_ptr<UnifiedPipeline> effectPipeline_; // エフェクト用
  std::unique_ptr<UnifiedPipeline> effectDepthPipeline_; // エフェクト用(深度を書き込む版。DrawEffectModel の writeDepth)
  // 演出用の形のメッシュ(DrawShapeMesh)。添え字は ShapeCull(面の描き方)の値
  std::unique_ptr<UnifiedPipeline> shapeMeshPipelines_[kShapeCullCount];
  // 多くの描画物が共有する、決まった形のメッシュ(ビルボードの板、スプライトの板)
  std::unique_ptr<StandardMeshes> standardMeshes_;
  std::unique_ptr<UnifiedPipeline> arcRingPipeline_; // 切れ目のある輪(DrawArcRing)
  std::unique_ptr<UnifiedPipeline> arcRingColorOnlyPipeline_; // 同、雲の合成のあと(描画先が色だけ)の版
  std::unique_ptr<UnifiedPipeline> energyOrbColorOnlyPipeline_; // 渦巻く光の玉(DrawEnergyOrb)。雲の合成のあと(描画先が色だけ)の版だけ
  std::unique_ptr<UnifiedPipeline> tornadoColorOnlyPipeline_;     // 竜巻(DrawTornado)。雲の合成のあと(描画先が色だけ)の版だけ
  std::unique_ptr<UnifiedPipeline> shieldDomePipeline_;           // シールドのドーム(DrawShieldDome)
  std::unique_ptr<UnifiedPipeline> shieldDomeColorOnlyPipeline_;  // 同、雲の合成のあとの版(シーンの深度を読む)
  std::unique_ptr<UnifiedPipeline> ribbonAlphaColorOnlyPipeline_; // リボン(アルファ合成)の、雲の合成のあとの版
  std::unique_ptr<UnifiedPipeline> ribbonPipeline_;
  std::unique_ptr<UnifiedPipeline> ribbonAlphaPipeline_; // リボン(通常のアルファ合成版。DrawRibbon の blendMode が Alpha のとき)
  std::unique_ptr<RibbonDrawer> ribbonDrawer_;
  std::unique_ptr<UnifiedPipeline> energyRibbonColorOnlyPipeline_; // エネルギーのリボン(DrawEnergyRibbon)。雲のあと(描画先が色だけ)の版だけ
  std::unique_ptr<EnergyRibbonParamsRing> energyRibbonParams_;     // 帯ごとのパラメータの置き場(描くたびに、次の枠へ書く)
  std::unique_ptr<SpriteBatchDrawer> spriteBatchDrawer_; // 文字などのクワッドをまとめて描く(共有バッファ)
  ComPtr<ID3D12Resource> ribbonTransformCB_;
  TransformCB *ribbonTransformMapped_ = nullptr;
  std::unique_ptr<UnifiedPipeline> copyImagePipeline_;
  std::unique_ptr<UnifiedPipeline> grayscalePipeline_;
  std::unique_ptr<UnifiedPipeline> sepiaPipeline_;
  std::unique_ptr<UnifiedPipeline> vignettePipeline_;
  std::unique_ptr<UnifiedPipeline> boxFilterPipeline_;
  std::unique_ptr<UnifiedPipeline> gaussianFilterPipeline_;
  std::unique_ptr<UnifiedPipeline> luminanceBasedOutlinePipeline_;
  std::unique_ptr<UnifiedPipeline> pipelineDepthBasedOutline_;
  std::unique_ptr<UnifiedPipeline> radialBlurPipeline_;
  std::unique_ptr<UnifiedPipeline> randomPipeline_;

  PostProcessMode postProcessMode_ = PostProcessMode::Normal;

  struct alignas(16) VignetteParam {
    float scale;
    float powValue;
    float pad[2];
    float tint[4]; // 周囲を寄せる色(rgb)と、効果の強さ(w)
  };
  ComPtr<ID3D12Resource> vignetteParamCB_;
  VignetteParam* vignetteParamMapped_ = nullptr;

  struct alignas(16) SkyParam {
    Matrix4x4 invViewProj;
    Vector3 sunDirection;
    float time;
    Vector3 cameraPosition;
    float pad;
  };
  ComPtr<ID3D12Resource> skyParamCB_;
  SkyParam* skyParamMapped_ = nullptr;

  // CloudSea.hlsli の cbuffer CloudSeaParam と同じ並び(16 バイト区切り)にすること
  // ノイズの層ごとに、カメラ位置を「整数のマス番号 + マス内の小数」に分けた値を持つ(倍率が層ごとに違うため)
  struct CloudSeaCellOrigin {
    int32_t cell[2];
    float frac[2];
  };
  struct alignas(16) CloudSeaParam {
    Matrix4x4 invViewProj;
    Vector3 cameraPosition;
    float seaHeight;
    Vector3 sunDirection;
    float thickness;
    CloudSeaCellOrigin base;   // 主ノイズ
    CloudSeaCellOrigin lowA;   // 大きなうねり 1 層目
    CloudSeaCellOrigin lowB;   // 大きなうねり 2 層目
    CloudSeaCellOrigin floor;  // 切れ間から見える下の雲層
    float bump;
    float scale;
    float threshold;
    float softness;
    float density;
    float fog;
    float steps;
    float jitter;
    float swellHeight;
    float swellBlend;
    float billow;
    float shadowStrength;
    float shadowLength;
    float gapDarkness;
    float aerial;
    float contrast;
    float lowRatioA;
    float lowRatioB;
    float floorRatio;
    float padding;
  };
  // カメラ位置にノイズ空間の倍率を掛け、整数のマス番号と小数に分ける(double で計算し、座標が大きくなっても精度を保つ)
  static void SplitCloudSeaCell(const Vector3 &cameraPosition, double cellsPerUnit, CloudSeaCellOrigin &out);
  ComPtr<ID3D12Resource> cloudSeaParamCB_;
  CloudSeaParam* cloudSeaParamMapped_ = nullptr;

  // Transition.PS.hlsl の cbuffer TransitionParam と同じ並び(16 バイト区切り)にすること
  struct alignas(16) TransitionParam {
    Matrix4x4 invViewProj;
    Matrix4x4 viewProj;
    float cameraPosition[3];
    float slabBottom;
    float sunDirection[3];
    float slabTop;
    float color[3];
    float cover;
    float kind;
    float softness;
    float noiseScale;
    float blurStrength;
    float center[2];
    float aspect;
    float time;
    float duration;
    float padding[3];
    float mistFog[4];  // 霧: (彩度の落とし量, ぼかしの最大半径, 覆い具合 1 の視程, 覆い具合 0 の視程)
    float mistFog2[4]; // 霧: (深度の無い背景の距離, 最後の覆いを始める覆い具合, 太陽側の明るさ, デバッグ表示の番号)
    float mistDrop[4]; // 水滴: (濡れ具合, 霧の倍率, 水滴が付き始めてからの秒, レンズ水滴のパスを使うか 0 / 1)
    float mistPlane[4]; // 霧: (深度の無い背景の水平面の高さ, 水平面を使うか 0 / 1, 未使用, 未使用)
    float lensEdge[4];  // 水滴の縁寄せ: (縁の内側, 縁の外側, 揺らぎの幅, 中央に残す割合)
    float lensEdge2[4]; // 水滴の縁寄せ: (揺らぎの細かさ, 縁のぼかしの最大半径, 大粒のマスクのべき, 縁寄せを使うか 0 / 1)
    float lensEdge3[4]; // 水滴の数と見た目: (小粒の数の倍率, 大粒の数の倍率, 屈折の倍率, ハイライトの倍率)
    float lensEdge4[4]; // 水滴の見た目: (中の明るさ, 影の縁の暗さ, 影の青み, 未使用)
  };
  ComPtr<ID3D12Resource> transitionParamCB_;
  TransitionParam* transitionParamMapped_ = nullptr;
  TransitionStyle transitionStyle_{};
  LensEdgeDebugOverride lensEdgeOverride_{}; // 水滴の縁寄せの、調整用の上書き(無効のときは、遷移ごとの値を使う)
  float transitionCover_ = 0.0f;
  float transitionTime_ = 0.0f;
  float transitionDuration_ = 1.0f;

  // 画面遷移の覆いを、ポストエフェクト後のテクスチャ(postProcessTexture_)へ上書きでかける
  void ApplyTransitionPass_();
  // 水滴のシェーダー(LensDrops.PS.hlsl)が読む項目のうち、水滴の量と形の分を埋める(画面遷移とプレイ中で共通)
  static void FillLensDropParam_(TransitionParam &param, const LensEdgeStyle &edge, float wetness, float wetSeconds);

  // プレイ中の水滴の定数バッファ。同じフレームの画面遷移の値と上書きし合わないように、遷移とは別に持つ
  ComPtr<ID3D12Resource> lensDropParamCB_;
  TransitionParam *lensDropParamMapped_ = nullptr;

  // SeaSky.PS.hlsl の cbuffer SeaSkyParam と同じ並び(16 バイト区切り)にすること
  struct alignas(16) SeaSkyParam {
    Matrix4x4 invViewProj;
    Vector3 cameraPosition;
    float floorHeight;
    Vector3 sunDirection;
    float gapDarkness;
  };
  std::unique_ptr<UnifiedPipeline> seaSkyPipeline_;
  ComPtr<ID3D12Resource> seaSkyParamCB_;
  SeaSkyParam *seaSkyParamMapped_ = nullptr;

  // VolumeCloud.hlsli の cbuffer VolumeCloudParam と同じ並び(16 バイト区切り)にすること
  struct alignas(16) VolumeCloudParam {
    Matrix4x4 invViewProj;
    Vector3 cameraPosition;
    float time;
    Vector3 sunDirection;
    float extinction;
    Vector3 boxCenter;
    float noiseScale;
    Vector3 boxHalfSize;
    float detailScale;
    Vector3 windVelocity;
    float threshold;
    float edgeFade;
    float erosion;
    float steps;
    float lightSteps;
    float lightStepLength;
    float phaseG;
    float sunIntensity;
    float ambientIntensity;
    float fullSize[2];  // シーンの描画先の大きさ(画素)
    float lowSize[2];   // 雲を描く低解像度の範囲の大きさ(画素)
    float divisor;      // 解像度の分母
    float shapeMode;    // 外形の種類(0 = 箱、1 = 層)
    float layerBottom;  // 層: 下面の高さ
    float layerTop;     // 層: 上面の高さ
    float maxDistance;  // 層: 描く距離の上限
    float fogDensity;   // 層: 霞の強さ
    float highlightKnee; // 明るい部分の圧縮を始める値
    float shadowLift;   // 影の持ち上げ
    // 着地の反応(層のみ)。VolumeCloudImpact と同じ意味
    float impactCenter[2];
    float impactAge;
    float impactStrength;
    float impactCraterRadius;
    float impactCraterDepth;
    float impactRingWidth;
    float impactRingHeight;
    float impactRingSpeed;
    float impactRefillSeconds;
    float impactRingFadeSeconds;
    float impactRingEase;
    float impactRingWobble;
    float impactRingBreak;
    float seaFill;
    float seaFillThreshold;
    float seaFillRelief;
    float rimStrength;
    float rimWidth;
    float rimPower;
    float moundAmplitude;
    float moundScale;
    float debugView;
    float objectCount;  // 地形の雲を描くときの、雲の数
    // 地形の雲の縁の見せ方(CloudEdgeLook)
    float edgeRimStrength; // 縁の色の強さ(0 で付けない)
    float edgeRimRadius;   // 縁の幅(低解像度の画素)
    float edgeRimLight;    // 縁の色(0 = 濃い色、1 = 明るい色)
    float edgeHardness;    // 薄い部分の幅を狭くする度合い
    // 地形の雲の模様の動き(CloudMotion)
    float motionStyle;
    float motionSpeed;
  };
  std::unique_ptr<UnifiedPipeline> volumeCloudDepthPipeline_;     // パス 1: 深度を低解像度へ縮める
  std::unique_ptr<UnifiedPipeline> volumeCloudPipeline_;          // パス 2: 雲を低解像度で描く
  std::unique_ptr<UnifiedPipeline> volumeCloudCompositePipeline_; // パス 3: 拡大してシーンへ重ねる
  std::unique_ptr<UnifiedPipeline> cloudObjectsPipeline_;         // 地形の雲のパス 2
  std::unique_ptr<CloudObjectGpuData> cloudObjectData_;           // 地形の雲の一覧と残量マス(GPU 側)
  // 低解像度の描画先。解像度の分母を実行中に変えられるよう、シーンと同じ大きさで作り、左上の一部だけを使う
  std::unique_ptr<RenderTexture> volumeCloudDistanceLow_; // R32_FLOAT: 物体までの距離
  std::unique_ptr<RenderTexture> volumeCloudColorLow_;    // R16G16B16A16_FLOAT: 雲の光と alpha
  uint32_t sceneWidth_ = 0;  // シーンの描画先の大きさ(InitializePostProcess で決まる)
  uint32_t sceneHeight_ = 0;
  // このフレームに依頼されたボリューム雲(AddVolumeCloud の順)。描いたら空にする
  struct VolumeCloudRequest {
    VolumeCloudSettings settings;
    Vector3 sunDirection;
    float time;
    const std::vector<CloudVolume> *objects = nullptr; // 地形の雲の依頼なら、その一覧(箱や層の依頼は nullptr)
  };
  std::vector<VolumeCloudRequest> volumeCloudRequests_;
  // 定数バッファは、雲 1 つにつき 1 つ(同じフレームに複数の雲を描くとき、設定が上書きされないように)
  ComPtr<ID3D12Resource> volumeCloudParamCBs_[kMaxVolumeClouds];
  VolumeCloudParam *volumeCloudParamMapped_[kMaxVolumeClouds] = {};
  VolumeCloudQuality volumeCloudQuality_;
  std::chrono::steady_clock::time_point volumeCloudLastTime_{}; // 品質の自動調整を前回更新した時刻(経過時間を渡すため)
  bool volumeCloudHasLastTime_ = false;

  // ボリューム雲の全画面パス。シーンの色へプリマルチプライドでブレンドする(依頼がなければ何もしない)
  // 雲を描いて合成したら true(描く依頼が無い・準備ができていないときは false)
  bool DrawVolumeCloudPass_();
  // 雲 1 つ分の定数バッファの中身を埋める。divisor: 解像度の分母(同じフレームの雲で共通)
  static void FillVolumeCloudParam_(VolumeCloudParam &param, const VolumeCloudSettings &settings, const Vector3 &sunDirection,
                                    float time, const Matrix4x4 &invViewProj, const Vector3 &cameraPosition,
                                    uint32_t sceneWidth, uint32_t sceneHeight, int32_t divisor);

  struct alignas(16) WaterParam {
    Matrix4x4 invViewProj;
    Vector3 cameraPosition;
    float time;
    Vector3 sunDirection;
    float worldWrapLength;
    Vector3 localCameraPosition;
    float worldWrapCount;
  };
  ComPtr<ID3D12Resource> waterParamCB_;
  WaterParam* waterParamMapped_ = nullptr;

  struct alignas(16) RandomParam {
    float time;
    float pad[3];
  };
  ComPtr<ID3D12Resource> randomParamCB_;
  RandomParam* randomParamMapped_ = nullptr;

  struct alignas(16) BoxFilterParam {
    int32_t k;
    float pad[3];
  };
  ComPtr<ID3D12Resource> boxFilterParamCB_;
  BoxFilterParam* boxFilterParamMapped_ = nullptr;

  struct alignas(16) GaussianFilterParam {
    int32_t k;
    float sigma;
    float direction[2];
  };
  ComPtr<ID3D12Resource> gaussianFilterParamCB_;
  GaussianFilterParam* gaussianFilterParamMapped_ = nullptr;

  struct DepthBasedOutlineParam {
      Matrix4x4 projectionInverse;
  };
  ComPtr<ID3D12Resource> depthBasedOutlineParamCB_;
  DepthBasedOutlineParam* depthBasedOutlineParamMapped_ = nullptr;

  struct alignas(16) RadialBlurParam {
    Vector2 center;
    float blurWidth;
    float padding;
  };
  ComPtr<ID3D12Resource> radialBlurParamCB_;
  RadialBlurParam* radialBlurParamCBMap_ = nullptr;

  std::unique_ptr<UnifiedPipeline> dissolvePipeline_;
  struct alignas(16) DissolveParam {
    float threshold;
    float edgeRange;
    float padding[2];
    Vector3 edgeColor;
    float padding2;
    Vector3 maskColor;
    float padding3;
  };
  ComPtr<ID3D12Resource> dissolveParamCB_;
  DissolveParam* dissolveParamMapped_ = nullptr;
  std::shared_ptr<TextureResource> dissolveMaskTexture_;

  // レンダリング・ポストプロセス用バッファ
  std::unique_ptr<PlanarReflection> planarReflection_;
  std::unique_ptr<CloudNoiseTextures> cloudNoise_; // ボリューム雲用の 3D ノイズ
  std::unique_ptr<RenderTexture> renderTexture_;
  std::unique_ptr<DepthTexture> depthTexture_;
  std::unique_ptr<RenderTexture> postProcessTexture_;
  std::unique_ptr<RenderTexture> gaussianTempTexture_;
};