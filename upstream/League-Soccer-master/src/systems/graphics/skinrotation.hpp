#ifndef UFG_SKIN_ROTATION_HPP
#define UFG_SKIN_ROTATION_HPP
#include "base/math/vector3.hpp"

namespace blunted {
// Render-only cache of the existing Vector3::Rotate quaternion transform.
// Bone selection, weights, translation, normalization and animation timing stay
// in HumanoidBase. Build once per joint, reuse for every position/tangent/normal.
struct SkinRotation {
  float m[9];
  explicit SkinRotation(const Quaternion& q) {
    const float x=q.elements[0],y=q.elements[1],z=q.elements[2],w=q.elements[3];
    const float xx=2*x*x,yy=2*y*y,zz=2*z*z;
    const float xy=2*x*y,xz=2*x*z,yz=2*y*z;
    const float wx=2*w*x,wy=2*w*y,wz=2*w*z;
    m[0]=1-yy-zz;m[1]=xy-wz;m[2]=xz+wy;
    m[3]=xy+wz;m[4]=1-xx-zz;m[5]=yz-wx;
    m[6]=xz-wy;m[7]=yz+wx;m[8]=1-xx-yy;
  }
  void Rotate(Vector3& v) const {
    const float x=v.coords[0],y=v.coords[1],z=v.coords[2];
    v.coords[0]=m[0]*x+m[1]*y+m[2]*z;
    v.coords[1]=m[3]*x+m[4]*y+m[5]*z;
    v.coords[2]=m[6]*x+m[7]*y+m[8]*z;
  }
};
}
#endif
