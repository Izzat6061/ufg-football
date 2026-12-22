in vec2 uv;
out vec4 colour;
uniform sampler2D map_lit;
uniform vec3 texel;
vec3 pick(vec2 p){vec4 c=texture(map_lit,p);return texel.z>.5?c.rgb/max(c.a,1e-5):c.rgb;}
void main(){
  vec2 t=texel.xy;
  vec3 a=pick(uv)*4.0+pick(uv+vec2(-t.x,-t.y))+pick(uv+vec2(t.x,-t.y))+pick(uv+vec2(-t.x,t.y))+pick(uv+t);
  colour=vec4(min(a/8.0,vec3(24.0)),1.0);
}
