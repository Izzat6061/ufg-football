in vec2 uv;
out vec2 wide;
uniform sampler2D map_tiles;
void main(){
  ivec2 at=ivec2(gl_FragCoord.xy),end=textureSize(map_tiles,0)-1;
  vec2 own=texelFetch(map_tiles,at,0).xy;
  wide=own;
  for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){
    vec2 t=texelFetch(map_tiles,clamp(at+ivec2(x,y),ivec2(0),end),0).xy;
    // only what is wide enough to reach this tile
    float far=float(max(abs(x),abs(y))-1)*16.0;
    if(t.x>far)wide.x=max(wide.x,t.x);
    if(max(abs(x),abs(y))<2)wide.y=max(wide.y,t.y);
  }
  wide.y=max(wide.y,wide.x);
}
