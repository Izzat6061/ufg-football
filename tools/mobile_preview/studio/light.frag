// The light of the film: four banks of floodlights with soft shadows, the light of the sky and of
// the grass, occlusion, and the blades of the turf near the lens.
in vec2 uv;
out vec4 lit;
uniform sampler2D map_base,map_albedo,map_normal,map_depth,map_grass;
uniform sampler2DArrayShadow map_shadow;
uniform sampler2DArray map_shadow_depth;
uniform mat3 camera;
uniform vec3 eye;
uniform vec4 lens;       // tangent of the half picture, jitter (ndc)
uniform vec2 planes,size;
uniform vec3 toLight[4];
uniform float strength[4];
uniform mat4 lightMatrix[4];
uniform vec3 region;     // half width and depth of the shadow maps (m), a texel
uniform vec4 ball;
uniform float seed;
const float PI=3.14159265;
const vec3 LAMP=vec3(1.0,.985,.94);
float linear(float d){return 2.0*planes.x*planes.y/(planes.y+planes.x-(2.0*d-1.0)*(planes.y-planes.x));}
float noise(vec2 p){p+=seed;return fract(52.9829189*fract(dot(p,vec2(.06711056,.00583715))));}
float hash(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float value(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);
  return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
vec2 project(vec3 v){return (vec2(v.x,v.y)/(-v.z)/lens.xy-lens.zw)*.5+.5;}

float occlusion(vec3 rel,vec3 n,float away,float grain,float radius){
  float sum=0.0;
  vec3 t=normalize(abs(n.z)<.9?cross(n,vec3(0,0,1)):cross(n,vec3(1,0,0))),b=cross(n,t);
  const int N=9;
  for(int i=0;i<N;i++){
    float u=(float(i)+.5)/float(N),a=(float(i)*2.399963+grain*6.2831853);
    float r=sqrt(u);
    vec3 dir=t*(cos(a)*r)+b*(sin(a)*r)+n*sqrt(max(1.0-u,.03));
    float reach=radius*(.12+.88*fract(grain+float(i)*.618));
    vec3 v=(rel+n*(.004+away*.0008)+dir*reach)*camera;
    float d=linear(texture(map_depth,project(v)).r),before=-v.z-d;
    sum+=before>.006+away*.0012?1.0-smoothstep(radius*.7,radius*1.8,before):0.0;
  }
  return 1.0-sum/float(N);
}
float shadow(int i,vec3 world,vec3 n,float grain){
  vec3 at=(lightMatrix[i]*vec4(world+n*.014,1.0)).xyz;
  if(any(greaterThan(abs(at.xy),vec2(.985))))return 1.0;
  vec3 s=at*.5+.5;
  s.z-=.010/(2.0*region.y);
  float c0=cos(grain*6.2831853),s0=sin(grain*6.2831853);
  mat2 turn=mat2(c0,s0,-s0,c0);
  // how far above is what stands in the light?
  float blockers=0.0,sum=0.0,wide=.22/(2.0*region.x);
  for(int k=0;k<6;k++){
    float r=sqrt((float(k)+.5)/6.0),a=float(k)*2.399963;
    float d=texture(map_shadow_depth,vec3(s.xy+turn*vec2(cos(a),sin(a))*r*wide,float(i))).r;
    if(d<s.z){blockers+=1.0;sum+=d;}
  }
  if(blockers<.5)return 1.0;
  float gap=(s.z-sum/blockers)*2.0*region.y;
  float soft=clamp(gap*.055,.005,.16)/(2.0*region.x);
  soft=max(soft,region.z*1.2);
  float light=0.0;
  for(int k=0;k<6;k++){
    float r=sqrt((float(k)+.5)/6.0),a=float(k)*2.399963+1.0;
    light+=texture(map_shadow,vec4(s.xy+turn*vec2(cos(a),sin(a))*r*soft,float(i),s.z));
  }
  return light/6.0;
}
// the ball is a sphere: its shadow and its closeness are known exactly
float ballShade(vec3 world,vec3 l,float grain){
  vec3 to=ball.xyz-world;
  float along=dot(to,l);
  if(along<=0.02)return 1.0;
  float miss=length(to-l*along);
  float soft=.004+along*.055;
  return smoothstep(ball.w-soft,ball.w+soft,miss);
}
float ballNear(vec3 world,vec3 n){
  vec3 to=ball.xyz-world;float d=length(to);
  return 1.0-clamp(dot(n,to/max(d,1e-3))*.5+.5,0.0,1.0)*min(ball.w*ball.w/(d*d),1.0)*1.0;
}
// The lines of the pitch where proceduralpitch.cpp paints them, sharp at any distance. wide: how much
// of the turf a pixel sees along x and y.
float stripe(float d,float wide){return clamp((.060-abs(d))/max(wide,.004)+.5,0.0,1.0)*min(1.0,.13/max(wide,.004));}
float chalkAt(vec2 p,vec2 wide){
  vec2 a=abs(p);
  float c=0.0,round_=max(wide.x,wide.y);
  if(a.x<55.06&&a.y<36.06)c=max(max(stripe(a.x-55.0,wide.x),stripe(a.y-36.0,wide.y)),stripe(p.x*2.0,wide.x*2.0));
  if(a.x>38.44&&a.x<55.0&&a.y<20.21)c=max(c,max(stripe(a.x-38.5,wide.x),stripe(a.y-20.15,wide.y)));
  if(a.x>49.44&&a.x<55.0&&a.y<9.22)c=max(c,max(stripe(a.x-49.5,wide.x),stripe(a.y-9.16,wide.y)));
  c=max(c,stripe(length(p)-9.15,round_));
  float spot=length(vec2(a.x-44.0,a.y));
  if(a.x<38.5)c=max(c,stripe(spot-9.15,round_));
  if(a.x<55.0&&a.y<36.0)c=max(c,stripe(length(a-vec2(55.0,36.0))-1.0,round_));
  float dot_=min(length(p),spot);
  return max(c,clamp((.13-dot_)/max(round_,.004)+.5,0.0,1.0));
}
vec3 turf(vec3 world,vec3 view,float chalk,float far){
  float lane=floor((world.x+55.0)/5.5);
  float dir=mod(lane,2.0)<1.0?1.0:-1.0;
  float border=abs(fract((world.x+55.0)/5.5+(value(world.xy*1.7)-.5)*.018)-.5);
  // the blades of one lane lean away from the lens, those of the next one towards it
  float lean=dir*(.35+.65*clamp(abs(view.y)*1.3,0.0,1.0));
  float cross_=mod(floor((world.y+38.5)/7.0),2.0)<1.0?1.0:-1.0;
  float tone=1.0+.17*lean+.045*cross_;
  float patch_=value(world.xy*.09)*.6+value(world.xy*.31+9.0)*.4;
  float clump=value(world.xy*2.3+3.0);
  float detail=smoothstep(60.0,8.0,far);
  float fine=value(world.xy*13.0)*.5+value(world.xy*31.0+5.0)*.5*smoothstep(30.0,6.0,far)+.25*(1.0-smoothstep(30.0,6.0,far));
  vec3 grass=mix(vec3(.020,.066,.012),vec3(.036,.086,.013),patch_*.6+clump*.4);
  grass*=tone*(.88+.24*clump)*mix(1.0,.62+.76*fine,detail);
  float worn=exp(-dot((world.xy-vec2(sign(world.x)*50.0,0.0))*vec2(.28,.17),(world.xy-vec2(sign(world.x)*50.0,0.0))*vec2(.28,.17)));
  grass=mix(grass,vec3(.080,.100,.032),.30*worn*patch_);
  return mix(grass,vec3(.62,.64,.60),chalk*.92);
}
float ggx(vec3 n,vec3 v,vec3 l,float rough){
  vec3 h=normalize(v+l);
  float a=rough*rough,a2=a*a,nh=max(dot(n,h),0.0),d=nh*nh*(a2-1.0)+1.0;
  float nv=max(dot(n,v),.05),nl=max(dot(n,l),0.0),k=(rough+1.0)*(rough+1.0)/8.0;
  float g=1.0/((nv*(1.0-k)+k)*(nl*(1.0-k)+k));
  return min(a2/(PI*d*d)*g*.25*nl,6.0);
}
void main(){
  ivec2 at=ivec2(gl_FragCoord.xy);
  vec4 base=texelFetch(map_base,at,0),albedo=texelFetch(map_albedo,at,0),surface=texelFetch(map_normal,at,0);
  float raw=texelFetch(map_depth,at,0).r;
  if(!(base.r+base.g+base.b<120.0))base=vec4(0.0);
  if(raw>=1.0){lit=vec4(base.rgb,1.0);return;}
  float kind=surface.w,away=linear(raw),grain=noise(gl_FragCoord.xy);
  vec3 ray=camera*vec3((uv*2.0-1.0+lens.zw)*lens.xy,-1.0);
  vec3 rel=ray*away,world=eye+rel,view=-normalize(rel),n=surface.xyz;
  if(!(dot(n,n)>.01))n=-ray;
  n=normalize(n);
  float distance_=length(rel);

  // --- the blades: along the ray from the tips of the grass down to what is seen there
  const float TALL=.030;
  float blade=-1.0,tone=.5,shine=0.0;
  bool grass=kind>.35&&kind<.45;
  float chalk=grass?albedo.r:0.0;
  if(eye.z>TALL+.02&&ray.z<0.0&&world.z<TALL&&distance_<26.0&&abs(world.x)<56.0&&abs(world.y)<37.0&&(grass||kind<.35||kind>.55)&&kind<.65){
    float enter=(eye.z-TALL)/(-ray.z);
    float leave=min(away,eye.z/(-ray.z));
    if(enter<leave){
      const int N=18;
      float pixel=distance_*2.0*lens.y/size.y;                  // metres
      float level=log2(max(pixel*1.1/(.40/1024.0),1.0));
      float step_=(leave-enter)/float(N),t=enter+step_*fract(grain+.37);
      float last=0.0;
      for(int i=0;i<N;i++,t+=step_){
        vec3 p=eye+ray*t;
        float h=p.z/TALL;
        vec2 g=textureLod(map_grass,p.xy/.40,level).rg;
        if(g.r*.98>h){
          blade=max(h,0.0);tone=g.g;
          world=vec3(p.xy,p.z);
          float e=.40/1024.0*exp2(level)*1.5;
          vec2 slope=vec2(textureLod(map_grass,(p.xy+vec2(e,0))/.40,level).r,textureLod(map_grass,(p.xy+vec2(0,e))/.40,level).r)-g.r;
          n=normalize(vec3(-slope*.55/max(1.0,level*.6+.4),.9));
          break;
        }
      }
      if(blade<0.0&&grass)blade=.05;
      if(blade>=0.0)grass=true;
    }
  }
  if(grass&&blade<0.0)blade=.55;

  vec3 colour=base.rgb;
  bool body=kind>.05&&kind<.35,thing=kind>.55&&kind<.65;
  bool isBall=thing&&distance(world,ball.xyz)<ball.w*1.25;
  if(isBall)n=normalize(world-ball.xyz);
  float near=away<60.0?1.0:0.0;
  float ao=1.0;
  if(near>0.0&&(kind<.65))ao=occlusion(rel,grass?vec3(0,0,1):n,away,grain,grass?.30:body?.22:kind>.45&&kind<.55?.50:.30);
  if(grass||body||thing){
    float open=ao*(isBall?1.0:ballNear(world,grass?vec3(0,0,1):n));
    vec3 A=albedo.rgb,sum=vec3(0.0),spec=vec3(0.0);
    float rough=.62,f0=.035,sheen=0.0,wrap=0.0,through=0.0;
    vec3 bleed=vec3(0.0);
    if(grass){
      vec2 wide=vec2(1.0)*distance_*2.0*lens.y/size.y;          // a pixel on the turf, longer where it lies flat
      vec2 flat_=normalize(view.xy+1e-5);
      wide*=mix(vec2(1.0),vec2(1.0/max(abs(view.z),.02)),abs(flat_));
      chalk=chalkAt(world.xy+(vec2(value(world.xy*60.0),value(world.xy*60.0+9.0))-.5)*.018,wide)*(.80+.30*value(world.xy*45.0));
      A=turf(world,view,chalk,distance_);
      float deep=mix(.34,1.42,pow(clamp(blade,0.0,1.0),.85));
      float fade=smoothstep(26.0,14.0,distance_);
      A*=mix(1.0,deep*(.80+.40*tone),fade*(1.0-.55*chalk));
      A*=mix(vec3(1.0),mix(vec3(1.10,1.0,.80),vec3(.90,1.0,1.10),tone),.5*fade);
      rough=.62;f0=.014;wrap=.25;through=.55*(1.0-chalk);
      n=normalize(mix(vec3(0,0,1),n,fade*.8));
      open=mix(open,1.0,.15);
    }else if(kind<.15){                                       // cloth
      rough=.74;f0=.030;sheen=.055;wrap=.12;
      float luma=dot(A,vec3(.2126,.7152,.0722));
      A=mix(vec3(luma),A,1.02);A*=mix(.52,.78,smoothstep(.05,.6,luma));
    }else if(kind<.25){                                       // skin, or a boot, or hair
      float warm=A.r/max(A.g,.004),tan_=smoothstep(1.08,1.28,warm)*(1.0-smoothstep(3.2,4.2,warm))*smoothstep(.95,1.15,A.g/max(A.b,.004))*smoothstep(.02,.06,A.r);
      rough=mix(mix(.60,.40,smoothstep(.02,.12,A.g)),.50,tan_);f0=mix(.035,.032,tan_);wrap=.30*tan_;
      bleed=vec3(.55,.13,.06)*tan_;
      {float l0=dot(A,vec3(.2126,.7152,.0722));A=mix(A,mix(vec3(l0),A,.90)*min(1.0,.205/max(l0,.01)),tan_);}
      {float hi=max(A.r,max(A.g,A.b)),grey=1.0-smoothstep(.10,.30,(hi-min(A.r,min(A.g,A.b)))/max(hi,.01));A*=1.0-.55*grey*smoothstep(.25,.55,hi)*step(1.45,world.z);}
      A=mix(A,pow(A,vec3(1.18))*.86,tan_);
      A=mix(A,min(A*vec3(1.0,.86,.76),vec3(.45,.31,.235)),smoothstep(1.02,1.09,warm)*(1.0-smoothstep(2.6,3.4,warm))*smoothstep(.10,.30,A.g));
    }else if(isBall){rough=.38;f0=.045;A=min(A*.92,.66);}
    else{rough=.45;f0=.04;A=min(A,.50);}
    for(int i=0;i<4;i++){
      vec3 l=toLight[i];
      float nl=dot(n,l),face=grass?1.0:smoothstep(-.12,.10,nl);
      float s=1.0;
      if(face>0.0||through>0.0||wrap>0.0){
        if(away<region.x*2.4)s=shadow(i,world,grass?vec3(0,0,1):n,fract(grain+float(i)*.381966));
        if(!isBall)s=min(s,ballShade(world,l,grain));
      }
      float lambert=clamp((nl+wrap)/(1.0+wrap),0.0,1.0);
      if(wrap>0.0)lambert*=lambert*(1.0-wrap)+wrap;
      vec3 key=LAMP*strength[i];
      sum+=key*lambert*s;
      // the red under the skin where the light ends
      sum+=key*bleed*.30*exp(-abs(nl)*7.0)*s;
      // light that comes through the blades towards the lens
      if(through>0.0)sum+=key*vec3(.75,1.0,.28)*through*.55*pow(max(dot(-view,l),0.0),3.0)*blade*s;
      spec+=key*ggx(n,view,l,rough)*s*(f0+(1.0-f0)*(grass?.0:1.0)*pow(1.0-max(dot(view,normalize(view+l)),0.0),5.0));
      if(sheen>0.0){float h=1.0-max(dot(n,view),0.0);sum+=key*sheen*h*h*h*(.4+.6*max(dot(l,-view),0.0))*s*4.0;}
    }
    // The sky, the stands and the grass all around.
    float up=n.z*.5+.5;
    vec3 ground=vec3(.050,.100,.030),sky=vec3(.105,.125,.175)*(grass?.70:1.0);
    vec3 fill=mix(ground,sky,up)*.62;
    if(body||isBall){
      // a big soft lamp beside the lens: faces turned to us have eyes
      vec3 lamp=normalize(view+vec3(0,0,.65)+.55*normalize(cross(vec3(0,0,1),view)));
      float reach=1.0-smoothstep(7.0,26.0,distance_);
      fill+=vec3(1.0,.95,.88)*(.05+.26*reach)*clamp(dot(n,lamp)*.72+.28,0.0,1.0);
      spec+=vec3(1.0,.96,.90)*.30*reach*ggx(n,view,lamp,rough)*f0*1.6;
    }
    float hidden=mix(1.0,open,.95);
    vec3 multi=max(vec3(hidden),((A*2.04-.33)*hidden+(A*-4.80+.64))*hidden*hidden+(A*2.76+.69)*hidden);
    colour=A*(sum*mix(.55,1.0,open)*1.02+fill*multi)+spec*mix(.35,1.0,open);
    if(!grass&&!body&&!isBall&&!thing)colour=base.rgb;
    // the boards shine on the grass before them
    if(grass){
      float edge=min(40.0-abs(world.y),59.0-abs(world.x));
      colour+=A*vec3(.70,.78,1.0)*1.6*exp(-max(edge,0.0)/2.2);
    }
  }else if(kind<.65){
    // people and concrete keep their own light; what is close together is dark between
    colour*=mix(1.0,ao*ao,kind>.45?.85:.55)*.40;
  }
  // a little air between the lens and the far side
  float air=1.0-exp(-distance_*.0021);
  colour=mix(colour,vec3(.014,.026,.056),air*(grass||body||thing?.55:.30));
  if(any(isnan(colour))||any(isinf(colour)))colour=vec3(0.0);
  lit=vec4(max(colour,0.0),1.0);
}
