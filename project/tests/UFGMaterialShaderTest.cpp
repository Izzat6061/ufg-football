#include "systems/graphics/rendering/mobile_material_shader.hpp"
#include <fstream>
#include <iterator>
#include <cassert>
#include <cstdio>
int main(int argc, char** argv) {
  assert(argc == 4);
  const auto read = [](const char* n) {
    std::ifstream f(n);
    assert(f);
    return std::string(std::istreambuf_iterator<char>(f), {});
  };
  const std::string vertex = read(argv[2]), fragment = read(argv[3]);
  using namespace ufg;
  assert(SpecializeMobileMaterial(vertex, MaterialShader::Generic) == vertex);
  assert(SpecializeMobileMaterial(fragment, MaterialShader::Generic) == fragment);
  const MaterialShader kinds[] = {MaterialShader::Static, MaterialShader::Player,
                                  MaterialShader::Pitch, MaterialShader::Atlas,
                                  MaterialShader::Vat, MaterialShader::Shadow,
                                  MaterialShader::Cutout, MaterialShader::Depth};
  for (auto k : kinds) {
    assert(MaterialShaderForName(MaterialShaderName(k)) == k);
    for (const auto& entry : {std::make_pair("vert", vertex), std::make_pair("frag", fragment)}) {
      auto specialized = SpecializeMobileMaterial(entry.second, k);
      assert(specialized.find("crowdparams.x") == std::string::npos);
      assert(specialized.find("uniform float playerskin;") == std::string::npos);
      // 2027.34: the planar shadow switch is a constant in every specialised program.
      assert(specialized.find("uniform float planarshadow;") == std::string::npos);
      assert((specialized.find("const float planarshadow=1.0;") != std::string::npos) ==
             (k == MaterialShader::Shadow));
      // 2027.59: so is the depth picture of the players' own shadows.
      assert(specialized.find("uniform float depthonly;") == std::string::npos);
      // 2027.53: the opaque programs contain no discard at all; those with holes keep it.
      if (std::string(entry.first) == "frag") {
        const bool opaque = k == MaterialShader::Static || k == MaterialShader::Pitch ||
                            k == MaterialShader::Shadow || k == MaterialShader::Depth;
        assert((specialized.find("discard;") == std::string::npos) == opaque);
        assert((specialized.find("uniform float goalnet;") != std::string::npos) ==
               (k == MaterialShader::Cutout));
      }
      std::ofstream f(std::string(argv[1]) + "/" + MaterialShaderName(k) + "." + entry.first);
      assert(f);
      f << specialized;
    }
  }
  assert(MobileMaterialShader(true, false, false, false) == MaterialShader::Player);
  assert(MobileMaterialShader(false, true, false, false) == MaterialShader::Pitch);
  assert(MobileMaterialShader(false, false, true, false) == MaterialShader::Atlas);
  assert(MobileMaterialShader(false, false, false, true) == MaterialShader::Vat);
  assert(MobileMaterialShader(false, false, false, false, true) == MaterialShader::Cutout);
  assert(MobileMaterialShader(false, false, false, false, false) == MaterialShader::Static);
  assert(MobileMaterialShader(true, false, false, false, true) == MaterialShader::Player);
  std::puts(
      "PASS actual production material specialization: eight complete vertex/fragment programs, generic unchanged, correct exclusive material dispatch");
}
