#pragma once
#include <string>
namespace ufg {
// Static specialization of the same shader equations. No texture, mesh,
// precision, lighting, animation sample or output-resolution reduction.
// 2027.34: Shadow = the player shader flattened onto the turf along the sun (planar shadow).
enum class MaterialShader { Generic, Static, Player, Pitch, Atlas, Vat, Shadow };
inline MaterialShader MobileMaterialShader(bool player, bool pitch, bool atlas, bool vat) {
  return player  ? MaterialShader::Player
         : vat   ? MaterialShader::Vat
         : atlas ? MaterialShader::Atlas
         : pitch ? MaterialShader::Pitch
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
    default:
      return "mobile";
  }
}
inline MaterialShader MaterialShaderForName(const std::string& name) {
  for (auto k : {MaterialShader::Static, MaterialShader::Player, MaterialShader::Pitch,
                 MaterialShader::Atlas, MaterialShader::Vat, MaterialShader::Shadow})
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
  replace("uniform float playerskin;", kind == MaterialShader::Player || shadow
                                           ? "const float playerskin=1.0;"
                                           : "const float playerskin=0.0;");
  replace("uniform float pitchsurface;", kind == MaterialShader::Pitch
                                             ? "const float pitchsurface=1.0;"
                                             : "const float pitchsurface=0.0;");
  replace("crowdparams.x", kind == MaterialShader::Vat     ? "2.0"
                           : kind == MaterialShader::Atlas ? "1.0"
                                                           : "0.0");
  return source;
}
}
