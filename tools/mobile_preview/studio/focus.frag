// The depth of field: every pixel gathers the discs of its neighbours that reach it.
in vec2 uv;
out vec4 colour;
uniform sampler2D map_lit,map_depth,map_tiles;
uniform vec2 planes,size;
uniform vec3 focus;  // distance, diameter of a far point (pixels), the widest radius
uniform float seed;
float linear(float d){return 2.0*planes.x*planes.y/(planes.y+planes.x-(2.0*d-1.0)*(planes.y-planes.x));}
float noise(vec2 p){p+=seed;return fract(52.9829189*fract(dot(p,vec2(.06711056,.00583715))));}
vec3 sane(vec3 c){return c.r+c.g+c.b<150.0?max(c,0.0):vec3(0.0);}
float radius(float z){return max(min(focus.y*abs(z-focus.x)/z*.5,focus.z)-.35,0.0);}
void main(){
  vec4 own=vec4(sane(texelFetch(map_lit,ivec2(gl_FragCoord.xy),0).rgb),1.0);
  vec2 tile=texelFetch(map_tiles,ivec2(gl_FragCoord.xy)/16,0).xy;
  if(tile.y<.75){colour=own;return;}
  float z=linear(texelFetch(map_depth,ivec2(gl_FragCoord.xy),0).r),r=radius(z);
  float reach=max(max(r,tile.x),.0);
  if(reach<.6){colour=own;return;}
  float turn=noise(gl_FragCoord.xy)*6.2831853;
  vec3 sum=own.rgb;float weight=1.0;
  float ownArea=1.0/max(r*r,1.0);
  sum*=ownArea;weight*=ownArea;
  const int N=30;
  for(int i=0;i<N;i++){
    float d=sqrt((float(i)+.6)/float(N))*reach,a=float(i)*2.399963+turn;
    vec2 p=uv+vec2(cos(a),sin(a))*d/size;
    float zs=linear(texture(map_depth,p).r),rs=radius(zs);
    if(zs>z)rs=min(rs,r+.6*rs*step(focus.x,z)*0.0);   // what lies behind does not flow over it
    float w=smoothstep(d-1.0,d+.6,rs)/max(rs*rs,1.0);
    if(w<=0.0)continue;
    vec3 c=sane(texture(map_lit,p).rgb);
    sum+=c*w*reach*reach/float(N)*1.0;weight+=w*reach*reach/float(N);
  }
  colour=vec4(sum/weight,1.0+min(reach,8.0));  // alpha-1: how far from sharp
}
