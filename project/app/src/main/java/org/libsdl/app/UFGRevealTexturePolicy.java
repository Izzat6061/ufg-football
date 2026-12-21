// UFG_MODIFIED_NOTICE: Authored repeating eye UVs on the 3D reveal, 2026-11-17.
package org.libsdl.app;
final class UFGRevealTexturePolicy {
  static boolean repeats(UFGRevealAsset asset, String texture, int axis) {
    if (axis < 0 || axis > 1)
      throw new IllegalArgumentException("UV axis");
    for (UFGRevealAsset.Part part : asset.parts)
      if (texture.equals(part.texture))
        for (int v = 0; v < part.vertices.length; v += asset.stride) {
          float uv = part.vertices[v + 6 + axis];
          if (uv < 0 || uv > 1)
            return true;
        }
    return false;
  }
}
