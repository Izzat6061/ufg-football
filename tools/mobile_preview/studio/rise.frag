in vec2 uv;
out vec4 colour;
uniform sampler2D map_small,map_own;
uniform vec2 texel;
void main(){
  vec3 a=texture(map_small,uv).rgb*4.0;
  for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)if(x!=0||y!=0)
    a+=texture(map_small,uv+vec2(x,y)*texel).rgb*(x*y==0?2.0:1.0);
  colour=vec4(texture(map_own,uv).rgb*.42+a/16.0*.80,1.0);
}
