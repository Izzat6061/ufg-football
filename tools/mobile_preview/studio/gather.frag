// One picture of the open shutter into the frame: every pixel takes the samples close to it.
in vec2 uv;
out vec4 sum;
uniform sampler2D map_lit;
uniform vec2 size,jitter;
void main(){
  vec2 at=uv*size-jitter;
  ivec2 mid=ivec2(floor(at)),end=ivec2(size)-1;
  sum=vec4(0.0);
  for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
    ivec2 p=mid+ivec2(x,y);
    vec2 d=vec2(p)+.5-at;
    vec4 t=texelFetch(map_lit,clamp(p,ivec2(0),end),0);
    float w=exp(-dot(d,d)*mix(3.4,.30,smoothstep(1.6,3.5,t.a)));  // what is not sharp anyway: without grain
    vec3 c=t.rgb;
    w/=1.0+max(c.r,max(c.g,c.b));                      // no crawling edges against lamps
    sum+=vec4(c*w,w);
  }
}
