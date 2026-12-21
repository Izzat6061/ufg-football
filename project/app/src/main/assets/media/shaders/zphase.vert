#version 150
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.

#pragma optimize(on)

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
uniform float playerskin;
uniform vec3 skinColumns[52];

in vec4 position;
in vec3 tangent;
in vec3 bitangent;

void main(void) {
  vec4 posed=position;
  if(playerskin>0.5){
    vec3 p=vec3(0.0);
    for(int b=0;b<3;b++){
      int j=int(tangent[b]+0.5)*4;
      mat3 r=mat3(skinColumns[j],skinColumns[j+1],skinColumns[j+2]);
      p+=(r*position.xyz+skinColumns[j+3])*bitangent[b];
    }
    posed=vec4(p,1.0);
  }
  gl_Position = projectionMatrix * viewMatrix * modelMatrix * posed;
}
