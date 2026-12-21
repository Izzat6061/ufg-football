// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_MATERIAL
#define _HPP_MATERIAL

#include "scene/resources/surface.hpp"
#include "types/mobile_skin_palette.hpp"

namespace blunted {

struct Material {
  std::shared_ptr<ufg::MobileSkinPalette> mobileSkin;
  boost::intrusive_ptr<Resource<Surface>> diffuseTexture;
  boost::intrusive_ptr<Resource<Surface>> normalTexture;
  boost::intrusive_ptr<Resource<Surface>> specularTexture;
  boost::intrusive_ptr<Resource<Surface>> illuminationTexture;
  float shininess;
  float specular_amount;
  Vector3 self_illumination;
};

}  // namespace blunted

#endif
