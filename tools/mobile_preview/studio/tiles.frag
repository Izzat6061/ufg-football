// The widest blur within 16 x 16 pixels: x what lies before the focus, y all.
in vec2 uv;
out vec2 wide;
uniform sampler2D map_depth;
uniform vec2 planes,size;
uniform vec3 focus;
float linear(float d){return 2.0*planes.x*planes.y/(planes.y+planes.x-(2.0*d-1.0)*(planes.y-planes.x));}
void main(){
  ivec2 at=ivec2(gl_FragCoord.xy)*16;
  wide=vec2(0.0);
  for(int y=1;y<16;y+=2)for(int x=1;x<16;x+=2){
    float z=linear(texelFetch(map_depth,min(at+ivec2(x,y),ivec2(size)-1),0).r);
    float c=min(focus.y*abs(z-focus.x)/z*.5,focus.z);
    wide=max(wide,vec2(z<focus.x?c:0.0,c));
  }
}
