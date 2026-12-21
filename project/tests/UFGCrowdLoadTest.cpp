// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Runs the production ASE parser, mesh builder, tangent calculation and resource
// lookup. Only image decoding/SDL IO are replaced: this is not a GPU/phone test.
#include "loaders/aseloader.hpp"
#include "managers/resourcemanagerpool.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>

// Force the production loader's existing std::ifstream fallback on the host.
extern "C" SDL_RWops* SDL_RWFromFile(const char*, const char*) {
  return nullptr;
}
extern "C" size_t SDL_RWread(SDL_RWops*, void*, size_t, size_t) {
  std::abort();
}
extern "C" int SDL_RWclose(SDL_RWops*) {
  std::abort();
}

namespace blunted {
Surface::Surface() : surface(nullptr) {}
Surface::~Surface() {}
Surface::Surface(const Surface&) : surface(nullptr) {}
}

static void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

class ImageReferenceLoader : public blunted::Loader<blunted::Surface> {
public:
  void Load(const std::string& filename,
            boost::intrusive_ptr<blunted::Resource<blunted::Surface>>) override {
    std::ifstream image(filename, std::ios::binary);
    check(image.good(), ("missing material image: " + filename).c_str());
  }
};

int main(int argc, char** argv) {
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  using namespace blunted;
  ResourceManagerPool pool;
  ImageReferenceLoader images;
  auto manager = std::make_shared<ResourceManager<Surface>>("host image references");
  manager->RegisterLoader("png", &images);
  manager->RegisterLoader("jpg", &images);
  pool.RegisterManager(e_ResourceType_Surface, manager);
  const char* filename = argc > 1 ? argv[1] : "media/objects/crowd/supporter.ase";
  boost::intrusive_ptr<Resource<GeometryData>> mesh(new Resource<GeometryData>(filename));
  ASELoader loader;
  loader.Load(filename, mesh);
  auto& parts = mesh->GetResource()->GetTriangleMeshesRef();
  check(!parts.empty(), "ASE must build at least one materialized mesh");
  size_t triangles = 0;
  for (auto& part : parts) {
    check(part.verticesDataSize > 0 && part.verticesDataSize % 45 == 0,
          "complete position/normal/UV/tangent streams");
    for (int i = 0; i < part.verticesDataSize; ++i) {
      if (!std::isfinite(part.vertices[i])) {
        std::fprintf(stderr, "Non-finite stream %d, triangle %d, component %d\n",
                     i / (part.verticesDataSize / 5), (i % (part.verticesDataSize / 5)) / 9, i % 3);
        check(false, "non-finite loaded vertex attribute");
      }
    }
    check(bool(part.material.diffuseTexture), "diffuse resource resolved");
    triangles += part.verticesDataSize / 45;
  }
  if (argc == 1) {
    check(triangles == 34077, "expected donor supporter triangle count");
    check(bool(parts[0].material.normalTexture), "VAT resource resolved");
    const auto bounds = mesh->GetResource()->GetAABB();
    const float height = bounds.maxxyz.coords[2] - bounds.minxyz.coords[2];
    check(height > 1.0f && height < 2.5f, "supporter uses human meter scale");
    const auto& part = parts[0];
    const int uvOffset = part.verticesDataSize / 5 * 2;
    for (int i = 2; i < part.verticesDataSize / 5; i += 3)
      check(part.vertices[uvOffset + i] >= 1 && part.vertices[uvOffset + i] <= 22452,
            "VAT vertex identifiers survive production ASE loading");

    // Permanent regression for the v9 crash: remove only optional SCENE
    // metadata from the real parsed file and build it again with the engine.
    std::ifstream source(filename);
    std::unique_ptr<s_tree> noScene(tree_readblock(source));
    for (auto it = noScene->entries.begin(); it != noScene->entries.end(); ++it) {
      if ((*it)->name == "SCENE") {
        delete *it;
        noScene->entries.erase(it);
        break;
      }
    }
    check(tree_find(noScene.get(), "SCENE") == nullptr, "missing-SCENE regression fixture");
    boost::intrusive_ptr<Resource<GeometryData>> withoutMetadata(
        new Resource<GeometryData>("no-scene"));
    loader.Build(noScene.get(), withoutMetadata);
    check(withoutMetadata->GetResource()->GetTriangleMeshesRef()[0].verticesDataSize ==
              part.verticesDataSize,
          "missing optional SCENE metadata must not crash or change geometry");
    std::puts("PASS: missing-SCENE regression builds identical-size donor geometry");
  }
  std::printf(
      "PASS: production ASELoader: %s, %zu triangles, finite mesh streams and existing material files\n",
      filename, triangles);
}
