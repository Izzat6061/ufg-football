// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "geometrydata.hpp"

#include "base/geometry/trianglemeshutils.hpp"
#include "systems/isystemobject.hpp"

namespace blunted {

GeometryData::GeometryData() {
  aabb.aabb.Reset();
  aabb.dirty = false;
  isDynamic = false;
}

GeometryData::~GeometryData() {
  // printf("ANNIHILATING TMESH\n");
  for (unsigned int i = 0; i < triangleMeshes.size(); i++) {
    delete[] triangleMeshes.at(i).vertices;
  }
}

GeometryData::GeometryData(const GeometryData& src) {
  for (unsigned int i = 0; i < src.triangleMeshes.size(); i++) {
    // shallow copy
    MaterializedTriangleMesh mesh = src.triangleMeshes.at(i);

    // 'deepen' vertices
    mesh.vertices = new float[src.triangleMeshes.at(i).verticesDataSize];
    memcpy(mesh.vertices, src.triangleMeshes.at(i).vertices,
           src.triangleMeshes.at(i).verticesDataSize * sizeof(float));

    triangleMeshes.push_back(mesh);
  }
  aabb.aabb = src.GetAABB();
  aabb.dirty = false;
  isDynamic = src.isDynamic;  // 2027.45: was left uninitialised in copies (UBSan, player models)
}

bool SortTriangleMeshes(const MaterializedTriangleMesh& tm1, const MaterializedTriangleMesh& tm2) {
  return tm1.material.diffuseTexture->GetIdentString() <
         tm2.material.diffuseTexture->GetIdentString();
}

void GeometryData::DeleteTriangleMeshes() {
  for (unsigned int i = 0; i < triangleMeshes.size(); i++) {
    delete[] triangleMeshes.at(i).vertices;
    triangleMeshes.clear();
  }
}

void GeometryData::SetTriangleMesh(Material material, float* vertices, int verticesDataSize,
                                   const std::vector<unsigned int>& indices) {
  DeleteTriangleMeshes();
  AddTriangleMesh(material, vertices, verticesDataSize, indices);
}

void GeometryData::AddTriangleMesh(Material material, float* vertices, int verticesDataSize,
                                   const std::vector<unsigned int>& indices) {
  assert(indices.size() % 3 == 0);
  MaterializedTriangleMesh mesh;
  mesh.material = material;
  mesh.vertices = vertices;
  mesh.verticesDataSize = verticesDataSize;
  mesh.indices = indices;

  triangleMeshes.push_back(mesh);
  aabb.aabb.Reset();
  aabb.dirty = true;
}

std::vector<MaterializedTriangleMesh> GeometryData::GetTriangleMeshes() {
  return triangleMeshes;
}

std::vector<MaterializedTriangleMesh>& GeometryData::GetTriangleMeshesRef() {
  return triangleMeshes;
}

AABB GeometryData::GetAABB() const {
  // The GPU can pose limbs outside the static bind mesh (dives, celebrations).
  // Conservative local bounds avoid clipping at the screen/shadow edges.
  if(!triangleMeshes.empty()&&triangleMeshes.front().material.mobileSkin){
    AABB bounds;bounds.SetMinXYZ(Vector3(-4,-4,-2));bounds.SetMaxXYZ(Vector3(4,4,4));return bounds;
  }
  if (aabb.dirty) {
    aabb.aabb.Reset();
    for (int i = 0; i < (signed int)triangleMeshes.size(); i++) {
      const auto& mesh=triangleMeshes.at(i);
      AABB bounds=GetTriangleMeshAABB(mesh.vertices,mesh.verticesDataSize,mesh.indices);
#ifdef __ANDROID__
      // Cards rotate by at most one portrait half-width outside the static row.
      if(mesh.material.diffuseTexture && mesh.material.diffuseTexture->GetIdentString().find("crowd01.png")!=std::string::npos){
        bounds.SetMinXYZ(bounds.minxyz-Vector3(.7f,.7f,0));
        bounds.SetMaxXYZ(bounds.maxxyz+Vector3(.7f,.7f,0));
      }
#endif
      aabb.aabb += bounds;
    }
    aabb.dirty = false;
  }
  return aabb.aabb;
}

}  // namespace blunted
