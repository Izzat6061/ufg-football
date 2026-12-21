// UFG 20.14: isolated player reveal; does not replace any match shader.
attribute vec3 position,normal;
attribute vec2 uv;
attribute vec3 bones,weights;
uniform mat4 skin[13],vp;
uniform float distanceZ,mirror;
varying vec3 world,n;
varying vec2 tex;
void main(){
 mat4 s=skin[int(bones.x)]*weights.x+skin[int(bones.y)]*weights.y+skin[int(bones.z)]*weights.z;
 vec3 p=(s*vec4(position,1.)).xyz;
 vec3 nn=normalize((s*vec4(normal,0.)).xyz);
 world=vec3(p.x,p.z,-p.y+distanceZ);
 n=vec3(nn.x,nn.z,-nn.y);
 if(mirror>.5){world.y=-world.y;n.y=-n.y;}
 tex=uv;gl_Position=vp*vec4(world,1.);
}
