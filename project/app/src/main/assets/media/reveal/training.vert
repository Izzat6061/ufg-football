attribute vec3 position,normal;
attribute vec2 uv;
attribute vec3 bones,weights;
uniform mat4 skin[13],vp;
uniform vec4 actor;
varying vec3 world,n;
varying vec2 tex;
void main(){
 mat4 s=skin[int(bones.x)]*weights.x+skin[int(bones.y)]*weights.y+skin[int(bones.z)]*weights.z;
 vec3 p=(s*vec4(position,1.)).xyz;
 vec3 nn=normalize((s*vec4(normal,0.)).xyz);
 vec3 local=vec3(p.x,p.z,-p.y);vec3 normalLocal=vec3(nn.x,nn.z,-nn.y);
 world=vec3(local.x*actor.w+local.z*actor.z+actor.x,local.y,-local.x*actor.z+local.z*actor.w+actor.y);
 n=vec3(normalLocal.x*actor.w+normalLocal.z*actor.z,normalLocal.y,-normalLocal.x*actor.z+normalLocal.z*actor.w);
 tex=uv;gl_Position=vp*vec4(world,1.);
}
