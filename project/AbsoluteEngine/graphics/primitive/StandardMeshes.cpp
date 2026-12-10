#include "StandardMeshes.h"
#include "QuadMeshes.h"

bool StandardMeshes::Initialize(ID3D12Device *device) {
  using namespace QuadMeshes;
  return billboardQuad_.Upload(device, kBillboardVertices, kVertexCount, kBillboardIndices, kIndexCount) &&
         spriteQuad_.Upload(device, kSpriteVertices, kVertexCount, kSpriteIndices, kIndexCount);
}
