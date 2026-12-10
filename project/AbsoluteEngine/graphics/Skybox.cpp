#include "Skybox.h"
#include "DirectXCommon.h"
#include "Renderer.h"
#include "../resources/AssetManager.h"
#include "TextureResource.h"
#include <d3d12.h>
#include <cassert>

bool Skybox::Initialize(const std::string &texturePath) {
  auto *device = Renderer::GetInstance()->GetDX()->GetDevice();

  std::vector<Vertex> vertices;
  std::vector<uint32_t> indices;
  CreateVertices_(vertices, indices);

  // メッシュと定数バッファ(定数バッファの中身は、MaterialCB / TransformCB の既定の値で始まる)
  if (!mesh_.Upload(device, vertices, indices) || !material_.Initialize(device) || !transform_.Initialize(device)) {
    return false;
  }

  // テクスチャ
  texture_ = AbsoluteEngine::AssetManager::GetInstance()->Load<TextureResource>(texturePath);

  return true;
}

void Skybox::Update(const Matrix4x4 &view, const Matrix4x4 &proj,
                    const Vector3 &camPos, const Vector3 &scale) {
  TransformCB *cb = transform_.Get();
  if (!cb)
    return;
  Matrix4x4 world = MakeAffineMatrix(scale, Vector3{0, 0, 0}, camPos);
  cb->World = world;
  cb->WVP = Multiply(world, Multiply(view, proj));
  cb->WorldInverseTranspose = Transpose(Inverse(world));
}

void Skybox::Draw() { Renderer::GetInstance()->DrawSkybox(this); }

void Skybox::SetColor(const Vector4 &color) {
  if (MaterialCB *cb = material_.Get())
    cb->color = color;
}

void Skybox::CreateVertices_(std::vector<Vertex> &vertices,
                             std::vector<uint32_t> &indices) {
  vertices.resize(24);

  indices = {
      // right
      0,
      1,
      2,
      2,
      1,
      3,
      // left
      4,
      5,
      6,
      6,
      5,
      7,
      // front
      8,
      9,
      10,
      10,
      9,
      11,
      // back
      12,
      13,
      14,
      14,
      13,
      15,
      // top
      16,
      17,
      18,
      18,
      17,
      19,
      // bottom
      20,
      21,
      22,
      22,
      21,
      23,
  };

  // right (+X)
  vertices[0].position = {1.0f, 1.0f, 1.0f, 1.0f};
  vertices[1].position = {1.0f, 1.0f, -1.0f, 1.0f};
  vertices[2].position = {1.0f, -1.0f, 1.0f, 1.0f};
  vertices[3].position = {1.0f, -1.0f, -1.0f, 1.0f};

  // left (-X)
  vertices[4].position = {-1.0f, 1.0f, -1.0f, 1.0f};
  vertices[5].position = {-1.0f, 1.0f, 1.0f, 1.0f};
  vertices[6].position = {-1.0f, -1.0f, -1.0f, 1.0f};
  vertices[7].position = {-1.0f, -1.0f, 1.0f, 1.0f};

  // front (+Z)
  vertices[8].position = {-1.0f, 1.0f, 1.0f, 1.0f};
  vertices[9].position = {1.0f, 1.0f, 1.0f, 1.0f};
  vertices[10].position = {-1.0f, -1.0f, 1.0f, 1.0f};
  vertices[11].position = {1.0f, -1.0f, 1.0f, 1.0f};

  // back (-Z)
  vertices[12].position = {1.0f, 1.0f, -1.0f, 1.0f};
  vertices[13].position = {-1.0f, 1.0f, -1.0f, 1.0f};
  vertices[14].position = {1.0f, -1.0f, -1.0f, 1.0f};
  vertices[15].position = {-1.0f, -1.0f, -1.0f, 1.0f};

  // top (+Y)
  vertices[16].position = {-1.0f, 1.0f, -1.0f, 1.0f};
  vertices[17].position = {1.0f, 1.0f, -1.0f, 1.0f};
  vertices[18].position = {-1.0f, 1.0f, 1.0f, 1.0f};
  vertices[19].position = {1.0f, 1.0f, 1.0f, 1.0f};

  // bottom (-Y)
  vertices[20].position = {-1.0f, -1.0f, 1.0f, 1.0f};
  vertices[21].position = {1.0f, -1.0f, 1.0f, 1.0f};
  vertices[22].position = {-1.0f, -1.0f, -1.0f, 1.0f};
  vertices[23].position = {1.0f, -1.0f, -1.0f, 1.0f};
}
