#pragma once
#include <string>
namespace ufg {
// Static specialization of the same shader equations. No texture, mesh,
// precision, lighting, animation sample or output-resolution reduction.
// 2027.34: Shadow = the player shader flattened onto the turf along the sun (planar shadow).
// 2027.53: Static and Pitch are fully opaque programs without a single `discard`: with one in the
// program a tile-based phone GPU cannot reject hidden pixels before shading them. The few static
// materials with holes (goal net, logos cut out by alpha) use Cutout.
// 2027.59: Depth = the player shader drawn from the sun into his own shadow map.
enum class MaterialShader { Generic, Static, Player, Pitch, Atlas, Vat, Shadow, Cutout, Depth };
inline MaterialShader MobileMaterialShader(bool player, bool pitch, bool atlas, bool vat,
                                           bool cutout = false) {
  return player  ? MaterialShader::Player
         : vat   ? MaterialShader::Vat
         : atlas ? MaterialShader::Atlas
         : pitch ? MaterialShader::Pitch
         : cutout ? MaterialShader::Cutout
                  : MaterialShader::Static;
}
inline const char* MaterialShaderName(MaterialShader kind) {
  switch (kind) {
    case MaterialShader::Static:
      return "mobile_static";
    case MaterialShader::Player:
      return "mobile_player";
    case MaterialShader::Pitch:
      return "mobile_pitch";
    case MaterialShader::Atlas:
      return "mobile_atlas";
    case MaterialShader::Vat:
      return "mobile_vat";
    case MaterialShader::Shadow:
      return "mobile_shadow";
    case MaterialShader::Cutout:
      return "mobile_cutout";
    case MaterialShader::Depth:
      return "mobile_depth";
    default:
      return "mobile";
  }
}
inline MaterialShader MaterialShaderForName(const std::string& name) {
  for (auto k : {MaterialShader::Static, MaterialShader::Player, MaterialShader::Pitch,
                 MaterialShader::Atlas, MaterialShader::Vat, MaterialShader::Shadow,
                 MaterialShader::Cutout, MaterialShader::Depth})
    if (name == MaterialShaderName(k))
      return k;
  return MaterialShader::Generic;
}
inline std::string SpecializeMobileMaterial(std::string source, MaterialShader kind) {
  if (kind == MaterialShader::Generic)
    return source;
  auto replace = [&](const std::string& from, const std::string& to) {
    size_t at = 0;
    while ((at = source.find(from, at)) != std::string::npos) {
      source.replace(at, from.size(), to);
      at += to.size();
    }
  };
  const bool shadow = kind == MaterialShader::Shadow;
  replace("uniform float planarshadow;",
          shadow ? "const float planarshadow=1.0;" : "const float planarshadow=0.0;");
  const bool depth = kind == MaterialShader::Depth;
  replace("uniform float depthonly;",
          depth ? "const float depthonly=1.0;" : "const float depthonly=0.0;");
  replace("uniform float playerskin;", kind == MaterialShader::Player || shadow || depth
                                           ? "const float playerskin=1.0;"
                                           : "const float playerskin=0.0;");
  replace("uniform float pitchsurface;", kind == MaterialShader::Pitch
                                             ? "const float pitchsurface=1.0;"
                                             : "const float pitchsurface=0.0;");
  replace("crowdparams.x", kind == MaterialShader::Vat     ? "2.0"
                           : kind == MaterialShader::Atlas ? "1.0"
                                                           : "0.0");
  // 2027.62: said outright; not every compiler finds out that the lawn's branch is dead elsewhere.
  if (kind != MaterialShader::Pitch)
    replace("uniform float turforiginal;", "const float turforiginal=0.0;");
  if (kind != MaterialShader::Cutout)
    replace("uniform float goalnet;", "const float goalnet=0.0;");
  if (kind == MaterialShader::Static || kind == MaterialShader::Pitch || shadow || depth)
    replace("discard;", ";");
  return source;
}
}
