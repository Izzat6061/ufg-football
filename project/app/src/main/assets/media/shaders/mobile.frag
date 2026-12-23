#version 150
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
uniform sampler2D map_albedo;
uniform highp sampler2D map_normal;
uniform sampler2D map_specular;
uniform sampler2D map_illumination;
uniform vec3 materialparams;
uniform vec3 materialbools;
// x: animated crowd material, y: shared realtime seconds.
uniform vec2 crowdparams;
uniform float crowdenergy;
// Set from the exact pitch material name, not from green pixel detection.
uniform float pitchsurface;
uniform float playerskin;
uniform float goalnet;  // 2027.48: set per material by opengl_renderer3d.cpp (goalnetting.png)
uniform float depthonly; // 2027.59: 1 in the "mobile_depth" variant
uniform float planarshadow; // 2027.34: 1 in the "mobile_shadow" variant (planar sun shadow)
// 2027.37: 1 = the ORIGINAL League Soccer turf (config "ufg_turf" "original", the default):
// the pitch is lit and graded with the original desktop renderer's formulas and none of the
// UFG turf code below runs for it. 0 = the UFG turf (kept intact, config "ufg_turf" "ufg").
uniform float turforiginal;
uniform vec3 origsunpos,origsuncolor;
uniform float origsunradius,origfogscale;
uniform vec2 origviewport;
uniform float adboard; // 2026.21.9 LED advertising boards
uniform float rain;    // 2026.21.13 0..1 rain intensity
uniform float keylight; // 2027.56 the film (trailer): a lamp beside the lens for the players near it
uniform float evening; // 1 = evening match under floodlights (2026.21.3)
uniform mat4 viewMatrix;
uniform sampler2D map_pitchdetail;
// x: reciprocal source-photo linear luminance, y: 80x physical-field tiling.
// Zero x keeps the tested base path if detail upload is unavailable.
uniform vec2 pitchdetailparams;
uniform float pitchdetailanisotropy;
// Singular values of the UV Jacobian: rotation invariant and bounded by actual hardware filtering.
float pitchFootprint(vec2 uv){
  vec2 dx=dFdx(uv),dy=dFdy(uv);
  float trace=dot(dx,dx)+dot(dy,dy),det=dx.x*dy.y-dx.y*dy.x;
  float disc=sqrt(max(trace*trace-4.0*det*det,0.0));
  float major=sqrt(max(.5*(trace+disc),0.0));
  float minor=sqrt(max(.5*(trace-disc),0.0));
  return max(minor,major/clamp(pitchdetailanisotropy,1.0,16.0));
}
uniform float crowddetailcolumns;
in vec4 frag_position;
in vec3 frag_normal;
in vec3 frag_texcoord;
in vec3 frag_tangent;
in vec3 frag_bitangent;
in vec3 frag_world_position;
flat in uint frag_crowd_seed;
flat in vec2 frag_crowd_shirt_band;
flat in vec3 frag_crowd_atlas;
flat in vec4 frag_crowd_cells;
flat in vec3 frag_crowd_cloth;
in vec3 frag_card_light,frag_card_haze,frag_card_air;  // 2027.62: the cards of the supporters (simple.vert)
in float frag_local_height;
in vec2 frag_glove;
in vec4 frag_bind;
// 2027.59 the players. materialparams.x says what a part is made of (donorplayers.cpp).
uniform sampler2D map_relief,map_mesh;    // tools/graphics/garment_relief.py: the folds, the fabric
uniform highp sampler2DShadow map_selfshadow;
uniform vec3 shadowcenter,shadowtile;     // his box in the world; his place in the map: x, y, size
uniform vec2 shadowstate;                 // x: how strong (0: he has none), y: one texel
uniform float kitsoak;                    // 2027.60: how wet the players are by now, 0..1
uniform vec2 playerdetail;                // x: folds of the clothes 0/1, y: which way round (-1 / 1)
out vec4 stdout;
// 2027.55 the pictures of the supporters store the shirt as shade*(1,0,1) plus the rest: skin, hair
// and denim never have both red and blue over green, so the shirt - and nothing else - takes the
// colour of the team, also between texels and in the mip levels (tools/crowd/make_supporters.py).
vec3 fanCloth(vec3 c,vec3 cloth){
  float shade=max(min(c.r,c.b)-c.g,0.0);
  return max(c-vec3(shade,0.0,shade),0.0)+cloth*shade*1.55;
}
// 2027.57 nobody comes to a match in a plain T-shirt only: scarves of the club, shirts with sleeves
// of the second colour, a band or stripes, a cap here and there, and folds in the cloth. p: the
// place on the body in metres (x to the left hand, y back, z up) of the person standing.
vec3 fanDress(vec3 c,vec3 p,bool front,bool near){
  vec3 cloth=frag_crowd_cloth,accent=frag_bitangent;
  uint h=frag_crowd_seed;
  uint cut=(h>>9)%12u;
  float shirt=max(min(c.r,c.b)-c.g,0.0);
  if(near){
    if(cut<4u)cloth=mix(cloth,accent,smoothstep(.198,.206,abs(p.x))*smoothstep(1.13,1.15,p.z));  // sleeves
    float fold=sin(p.z*34.0+3.0*sin(p.x*13.0+float(h&31u)))*sin(p.x*21.0+p.z*9.0);
    cloth*=1.0+.13*fold;
  }
  if(cut==4u||cut==5u)cloth=mix(cloth,accent,smoothstep(1.150,1.156,p.z)*smoothstep(1.246,1.240,p.z));
  if(cut==6u&&front)cloth=mix(cloth,accent,smoothstep(.42,.52,abs(fract(p.x*9.0)-.5)*2.0)*smoothstep(.20,.19,abs(p.x)));
  vec3 dressed=max(c-vec3(shirt,0.0,shirt),0.0)+cloth*shirt*1.55;
  if((h>>5)%10u<3u&&p.z>1.0&&p.z<1.56){
    // the scarf: once round the neck, both ends on the chest, with bars and a fringe
    float hem=1.02+.09*float((h>>19)&1u),middle=abs(abs(p.x)-.070);
    float ring=smoothstep(1.418,1.426,p.z)*smoothstep(1.526,1.518,p.z)*smoothstep(.132,.124,abs(p.x));
    float ends=front&&shirt>.02&&p.z<1.44?step(hem,p.z):0.0;
    float worn=max(ring,ends*smoothstep(.044,.038,middle));
    float bar=ring>.5||p.z>hem+.20?0.0:step(.58,fract((p.z-hem)*14.0+.1));
    vec3 wool=mix(accent,mix(vec3(.012),frag_crowd_cloth,.18),bar);
    float round_=ring>.5?.66+.42*sin((p.z-1.418)*29.0):.74+.30*smoothstep(.042,.010,middle);
    if(near)round_*=.93+.07*sin(p.z*420.0)*sin(p.x*420.0);
    if(ring<.5&&p.z<hem+.035)round_*=.55+.45*step(.5,fract(p.x*70.0));
    // it lies on the shirt: a soft shade along its edges
    dressed*=1.0-.38*ends*smoothstep(.062,.044,middle);
    dressed=mix(dressed,wool*round_*.95,worn*step(.02,max(c.r,max(c.g,c.b))));
  }
  return dressed;
}
// 2027.34 one sun for every surface, the players' planar shadows (simple.vert) and the ball's
// shadow: ~47 degrees high, from behind the far left stand (the near half of a TV frame is lit,
// shadows fall towards the camera-right like an afternoon broadcast).
const vec3 UFG_SUN=vec3(-.5505,.4004,.7307);
// 2027.59 -------------------------------------------------------------------------------------------
// The light on a player. The clothes have folds, the skin lets the light through, his own arm and
// head throw a shadow on him; the level of the picture is the one of 2027.57.
const vec3 UFG_BANK=vec3(.5505,-.4004,.7307);  // evening: the lamps over the opposite corner
float ufgSelfShadow(vec3 world,vec3 n){
  if(shadowstate.x<=0.0)return 1.0;
  vec3 at=(world+n*.016-shadowcenter)/1.35;
  vec3 p=vec3(dot(at,vec3(-.58822,-.80873,0.0)),dot(at,vec3(.59094,-.42981,.68073)),-dot(at,UFG_SUN))*.5+.5;
  if(any(lessThan(p.xy,vec2(.01)))||any(greaterThan(p.xy,vec2(.99)))||p.z>=1.0)return 1.0;
  vec2 uv=shadowtile.xy+p.xy*shadowtile.z;
  vec2 r=vec2(shadowstate.y*1.35);
  float lit=texture(map_selfshadow,vec3(uv+r*vec2(-.45,-1.25),p.z))+texture(map_selfshadow,vec3(uv+r*vec2(1.25,-.45),p.z))
           +texture(map_selfshadow,vec3(uv+r*vec2(.45,1.25),p.z))+texture(map_selfshadow,vec3(uv+r*vec2(-1.25,.45),p.z));
  return mix(1.0,lit*.25,shadowstate.x);
}
// Slope across and up the cloth, and how open it lies (garment_relief.py). Two views, front and back,
// blended along the sides; every other player wears it the other way round.
vec3 ufgFolds(){
  float x=clamp(frag_bind.x*playerdetail.y/.60+.5,.004,.996),y=clamp((1.66-frag_bind.z)/1.66,.001,.999);
  vec3 r=mix(texture(map_relief,vec2(x*.5,y)).rgb,texture(map_relief,vec2(x*.5+.5,y)).rgb,smoothstep(-.35,.35,frag_bind.y));
  r.xy=(r.xy*2.0-1.0)*.60;
  if(abs(r.x)+abs(r.y)<.012)r.xy=vec2(0.0);  // 8 bits have no exact middle
  r.x*=playerdetail.y;
  if(frag_bind.z<.475){  // knitted ribs of the socks
    float rib=frag_bind.x/.0042,w=fwidth(rib);
    r.x+=.30*cos(rib*6.2831853)*(1.0-smoothstep(.25,.6,w));
  }
  return r;
}
// The fabric from near: a fine perforated knit, 6.5 mm from hole to hole, gone in the distance (it
// would only flicker). Laid on from the front and from the side, whichever the cloth faces.
vec3 ufgMesh(){
  vec2 front=frag_bind.xz/vec2(.0065,.0112583),side=frag_bind.wz/vec2(.0065,.0112583);
  float w=smoothstep(.45,.75,abs(frag_bind.y)),f=length(fwidth(front)),s=length(fwidth(side)),seen=1.0-smoothstep(.38,.90,mix(s,f,w));
  if(seen<=0.0||frag_bind.z<.475)return vec3(0.0);
  vec3 m=mix(texture(map_mesh,side).rgb,texture(map_mesh,front).rgb,w)*2.0-1.0;
  return vec3(m.xy*.55,m.z)*seen;
}
float ufgGloss(float nh,float nv,float nl,float lh,float rough,float f0){  // GGX
  float a=rough*rough,a2=a*a,d=nh*nh*(a2-1.0)+1.0,k=a*.5,f=1.0-lh,f2=f*f;
  return a2/(3.14159*d*d)*(.25/((nv*(1.0-k)+k)*(nl*(1.0-k)+k)))*(f0+(1.0-f0)*f2*f2*f)*nl;
}
// UFG 2026.21 turf: cheap value noise for large-scale grass variation.
float turfHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float sq2(vec2 v){return dot(v,v);}
float turfNoise(vec2 p){
  vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);
  return mix(mix(turfHash(i),turfHash(i+vec2(1,0)),f.x),mix(turfHash(i+vec2(0,1)),turfHash(i+vec2(1,1)),f.x),f.y);
}
// 2027.50 night air: light from the eight floodlight racks (four over each side stand, the
// stadium model's lights01_front*: 12 m wide at y=+-50, z 37.6-39) scattered by a light haze
// along the view ray - the closed-form in-scatter of a point light, 1/(h^2+t^2) integrated
// over the ray. Gives the halo ("bloom") around each rack, soft beams/haze over the stands
// and pitch and a lit veil in the night air, with no extra pass. Same formula in the sky.
float ufgRackScatter(vec3 e,vec3 d,float len,vec3 p){
  vec3 v=p-e;float tc=dot(v,d);float h2=max(dot(v,v)-tc*tc,.35);float h=sqrt(h2);
  // atan((len-tc)/h)+atan(tc/h) written as one two-argument atan (the sum lies in 0..pi):
  // the same value with half of the 32 atans per pixel (2027.53).
  return atan(len*h,h2-(len-tc)*tc)/h;
}
vec3 ufgNightAir(vec3 e,vec3 d,float len){
  float s=0.0;
  for(int i=0;i<8;i++){
    float x=(i&3)==0?-45.0:((i&3)==1?-22.0:((i&3)==2?22.0:45.0));
    float y=i<4?50.0:-50.0;
    // each 12 m rack as two points 6 m apart: an elongated halo along the bar
    s+=ufgRackScatter(e,d,len,vec3(x-3.0,y-.4,38.3))+ufgRackScatter(e,d,len,vec3(x+3.0,y-.4,38.3));
  }
  return vec3(.80,.88,1.0)*s;
}
// 2027.54 the lit lawn of an evening match: the banks of lamps along the roofs mirrored softly by
// the blades. The reflected ray is followed to the plane of the roof edge on its way (y = +-50,
// x = +-70) and compared with the height of the lamps, so the shine lies where the eye expects it
// and moves with the camera. Two divisions and two exponentials, no lights, no textures.
float ufgLawnShine(vec3 p,vec3 toEye){
  vec3 r=vec3(-toEye.xy,toEye.z);
  float ty=(50.0-p.y*sign(r.y))/max(abs(r.y),.02),tx=(70.0-p.x*sign(r.x))/max(abs(r.x),.02);
  float hy=(p.z+r.z*ty-33.0)/20.0,hx=(p.z+r.z*tx-29.0)/18.0;
  // soft ends: the two rows of lamps meet in the corners of the roof
  float sy=exp(-hy*hy)*(1.0-smoothstep(44.0,92.0,abs(p.x+r.x*ty)));
  float sx=exp(-hx*hx)*(1.0-smoothstep(30.0,72.0,abs(p.y+r.y*tx)));
  return max(sy,.8*sx);
}
// 2027.54 evening colours of the grass: from the daylight olive to a deep, saturated emerald.
vec3 ufgNightTurf(vec3 c,vec3 p,vec3 toEye,float grass){
  float spot=1.0-smoothstep(24.0,80.0,length(p.xy*vec2(.82,1.15)));
  float l=dot(c,vec3(.2126,.7152,.0722));
  // The mower's lanes read stronger under lamps than in the flat light of the day.
  float lanes=clamp(pow(max(l,.001)/.125,1.35),.45,1.7);
  vec3 lawn=max(mix(vec3(l),c,1.12),0.0)*vec3(.21,.66,.25)*lanes/max(l/.125,.2);
  lawn=lawn*(.68+.66*spot);
  lawn+=vec3(.010,.036,.014)*ufgLawnShine(p,toEye)*lanes*(.5+.5*spot);
  // chalk under white lamps: without the warm cast of the daylight
  return mix(mix(c,vec3(l),.8)*vec3(.95,1.0,1.06)*(.94+.22*spot),lawn,grass);
}
// 2027.60 a wet pitch ------------------------------------------------------------------------------
// 2027.62: what lies in the lawn for good is read from a picture of the whole ground, 128 x 96 m
// (mobile_turf_map.hpp): x the patches (-.06..+.06), y the worn places, z how deep the hollows are where
// water stands (wetpitch.hpp; the ball slows there), w the clumps of the blades.
uniform sampler2D map_turf;
vec4 ufgTurfMap(vec2 p){
  return texture(map_turf,p/vec2(128.0,96.0)+.5)*vec4(.12,1.0,3.4,1.0)-vec4(.06,0.0,1.5,0.0);
}
// The finished turf colour c under rain. Wet blades are darker and deeper in colour, they mirror the
// grey sky at a flat angle and at night the lamps, broken up by the clumps of the grass; where water
// stands the mirror closes. `grain`: the picture of the blades around 1, `grass`: 0 on the chalk.
vec3 ufgWetTurf(vec3 c,vec3 p,vec3 toEye,float grain,float grass,vec4 ground){
  float wet=smoothstep(0.0,.55,rain),pool=rain>.6?smoothstep(1.82-rain,2.17-rain,ground.z):0.0;
  float l=dot(c,vec3(.2126,.7152,.0722));
  c=mix(vec3(l),c,1.0+.10*wet*grass)*(1.0-.27*wet*mix(.45,1.0,grass));
  float flatness=1.0-clamp(toEye.z,0.0,1.0),fresnel=.02+.98*flatness*flatness*flatness*flatness*flatness;
  float clump=.5+.5*ground.w,blades=clamp(1.0+(grain-1.0)*1.7,.35,1.9);
  vec3 sky=evening>.5?vec3(.085,.105,.140):vec3(.40,.44,.47);
  // single drops on the blades catch the light, near enough to be seen one by one
  float near=1.0-smoothstep(.010,.034,max(length(dFdx(p.xy)),length(dFdy(p.xy))));
  float glint=0.0;
  if(near>0.0){
    vec2 cell=floor(p.xy*34.0);
    float one=turfHash(cell),beat=fract(one*37.0+crowdparams.y*(.35+.5*one));
    glint=step(.955,one)*near*(.35+.65*smoothstep(.75,1.0,beat))*(1.0-smoothstep(.10,.42,length(fract(p.xy*34.0)-.5)));
  }
  float mirror=mix(.42*blades*clump,1.0,pool);
  float ripple=0.0;
  if(pool>.02){  // the drops keep the water moving
    float t=crowdparams.y;
    ripple=sin(p.x*23.0+t*6.1+3.0*sin(p.y*11.0-t*2.3))*sin(p.y*27.0-t*5.3+2.0*sin(p.x*9.0+t*1.7));
    c*=1.0-.22*pool*grass;
  }
  c+=sky*fresnel*mirror*(1.35+.35*ripple*pool)*wet;
  if(evening>.5){
    // each bank of lamps leaves a broken bright trail towards the eye
    float shine=ufgLawnShine(p,toEye);
    float banks=.62+.38*cos((p.x-toEye.x/max(abs(toEye.y),.05)*(50.0-abs(p.y)))*.2094);
    c=mix(c,c*vec3(.62,.70,.84),wet*grass);  // soaked grass swallows the light of the lamps
    c+=vec3(.80,.90,1.0)*shine*wet*(.050*blades*clump*banks+.12*pool*(.7+.3*ripple))*(.45+2.6*flatness);
    // the screens lie in the wet grass in front of them as long soft trails
    float boards=min(40.0-abs(p.y),59.0-abs(p.x));
    c+=vec3(.70,.78,1.0)*exp(-max(boards,0.0)/7.0)*step(-1.0,boards)*wet*(.020+.10*fresnel)*blades;
    c+=vec3(.85,.93,1.0)*glint*wet*.34;
  }else c+=vec3(.85,.90,.95)*glint*wet*.22+vec3(.75,.80,.85)*pow(flatness,3.0)*.055*wet*blades*clump;
  return c;
}
void main() {
  if(depthonly>.5){stdout=vec4(1.0);return;}
  if(planarshadow>.5){
    // 2027.34 sun shadow of a player on the turf, drawn once per pixel (depth-tested plane, no
    // double darkening where limbs overlap). Output space colour, blended over the lit turf:
    // a cool sky-lit shade ~60% of the sunlit level, a little lighter from the shoulders up
    // (penumbra widens with distance from the ground contact).
    float a=.40*mix(1.0,.80,smoothstep(.4,1.9,frag_local_height));
    // 2027.60: under rain clouds there is next to no sun to be shaded from; the lamps stay.
    a*=1.0-(evening>.5?.35:.96)*smoothstep(0.0,.55,rain);
    stdout=vec4(.035,.060,.080,a*1.12);
    return;
  }
  vec2 sampleUV = frag_texcoord.st;
  vec4 base;
  if (crowdparams.x > 0.5 && crowdparams.x < 1.5) {
    // Cells of 128x256 in 4096x2048. Neighbours must never enter the implicit derivatives or the
    // mip footprint of a cell.
    vec2 q=vec2(frag_crowd_atlas.y>.5?1.0-frag_texcoord.x:frag_texcoord.x,frag_texcoord.y);
    q=clamp(q,vec2(.75/128.0,.75/256.0),vec2(1.0-.75/128.0,1.0-.75/256.0));
    vec2 dx=dFdx(frag_texcoord.xy)*vec2(128.0,256.0),dy=dFdy(frag_texcoord.xy)*vec2(128.0,256.0);
    float footprint=sqrt(max(dot(dx,dx),dot(dy,dy)));
    float lod=log2(max(.8*min(footprint,10.0),1.0));
    base=textureLod(map_albedo,(frag_crowd_cells.xy+q)/vec2(32.0,8.0),lod);
    if(footprint<9.0&&frag_crowd_atlas.x>.02)  // far away nobody sees the frame between two frames
      base=mix(base,textureLod(map_albedo,(frag_crowd_cells.zw+q)/vec2(32.0,8.0),lod),frag_crowd_atlas.x);
    base.a=smoothstep(.16,.44,base.a);
    if(base.a<.12)discard;
    if(footprint<9.0){
      float facing=floor(frag_crowd_cells.y*.5);  // 0 front, 1 half turned, 2 from the side, 3 back
      base.rgb=fanDress(base.rgb,vec3((q.x-.5)*1.2-.03*facing,0.0,(1.0-q.y)*2.4-.04),facing<1.5,false);
    }else base.rgb=fanCloth(base.rgb,mix(frag_crowd_cloth,frag_bitangent,(frag_crowd_seed>>5)%5u<2u?.16:.05));
    // the legs stand in the shade of the row in front
    base.rgb*=mix(1.0,.55,smoothstep(.50,.92,frag_texcoord.y));
    // 2027.62: the light, the haze and the lens come from simple.vert (fanCardLight), one value a corner
    // of the card; what is left is the colour itself, step by step as at the end of this file.
    float l=dot(base.rgb,vec3(.2126,.7152,.0722));
    vec3 c=mix(vec3(l),base.rgb,1.02)*.60;
    c=max(c+(c-l*.60)*.22,0.0)*frag_card_light;
    c=c*(1.0+.12*c)/(1.0+.24*c)*.92;
    c=mix(c,vec3(.24,.235,.22),frag_card_air.y);
    if(evening>.5&&frag_world_position.z<32.0){
      float nl=dot(c,vec3(.2126,.7152,.0722));
      c=mix(vec3(nl),c,.95)*vec3(.86,.93,1.16)*(.72+1.5*nl/(nl+.10));
    }
    c=mix(c,evening>.5?vec3(0.010,0.018,0.052):vec3(0.50,0.57,0.64),frag_card_air.x)+frag_card_haze;
    l=dot(c,vec3(.2126,.7152,.0722));
    c*=mix(vec3(.975,.99,1.035),vec3(1.03,1.0,.965),smoothstep(.04,.45,l));
    float sat=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));
    c=clamp(mix(c,vec3(l),.06*smoothstep(.25,.6,sat))*frag_card_air.z,0.0,1.0);
#ifdef UFG_LINEAR_OUTPUT
    vec3 r1=sqrt(c),r2=sqrt(r1),r3=sqrt(r2);
    c=mix(0.662002687*r1+0.684122060*r2-0.323583601*r3-0.022541147*c,c*12.92,lessThanEqual(c,vec3(0.0031308)));
#endif
    stdout=vec4(c,base.a);
    return;
  }else if(adboard>1.5){
    // 2027.28 LED perimeter screens: all adverts in one atlas (8 pages). Each 16 m section runs
    // its own programme - an advert for 7 s, then a bright scan line rolls down and reveals the
    // next one - with a fine LED grid and a faint refresh flicker, like real stadium boards.
    // 2027.35: 10 pages (2048x128 each); Profi University - the stadium sponsor - is pages 8
    // and 9 and every other slot of the playlist, alternating its dark and orange versions
    // (tools/graphics/led_atlas.py keeps the page list).
    const float pages=10.0,period=7.0,wipe=.55;
    const int playlist[16]=int[16](8,0,9,1,8,2,9,3,8,4,9,5,8,6,9,7);
    bool sideBoard=abs(frag_world_position.y)>(frag_world_position.z>5.0?58.3:39.0);
    float along=sideBoard?frag_world_position.x:frag_world_position.y;
    // 2027.51: the ribbon screen between the tiers (z 9.2-10, all round the stadium) uses the
    // same atlas, laid out by world position: one advert per 12.8 m, its own programme.
    bool ribbon=frag_world_position.z>5.0;
    // 2027.54: left to right as seen from the pitch on all four sides (it was mirrored on two).
    float reads=sideBoard?sign(frag_world_position.y):-sign(frag_world_position.x);
    float ledS=ribbon?reads*along/12.8:frag_texcoord.s;
    float section=floor((along+64.0)/16.0)+(frag_world_position.y>39.0?0.0:frag_world_position.y<-39.0?5.0:frag_world_position.x>0.0?11.0:17.0)+(ribbon?23.0:0.0);
    float clock=crowdparams.y+section*1.7;
    float slot=floor(clock/period),local=clock-slot*period;
    float v=clamp(frag_texcoord.t,.001,.999);
    float roll=clamp((local-(period-wipe))/wipe,0.0,1.0);
    int slotIndex=int(mod(slot+section,16.0));
    if(v<roll)slotIndex=(slotIndex+1)%16;
    float page=float(playlist[slotIndex]);
    vec2 uv=vec2(ledS+crowdparams.y*.03,(page+v)/pages);
    vec2 dx=dFdx(vec2(ledS,frag_texcoord.t/pages)),dy=dFdy(vec2(ledS,frag_texcoord.t/pages));
    base=textureGrad(map_albedo,vec2(fract(uv.x),uv.y),dx,dy);
    // 2027.35 LED glow: a blurred (higher mip) copy of the same advert added where it is bright,
    // so white letters and the orange mark bloom softly into the black module like a real
    // perimeter screen. One extra fetch on the boards only. The blur stays inside the page row.
    vec3 halo=textureGrad(map_albedo,vec2(fract(uv.x),uv.y),dx*7.0,vec2(dy.x*7.0,min(abs(dy.y)*7.0,.25/pages))).rgb;
    base.rgb+=halo*halo*(evening>.5?.45:.20);  // 2027.51: stronger glow at night
    float scan=roll>0.0&&roll<1.0?exp(-abs(v-roll)*38.0):0.0;
    base.rgb=mix(base.rgb,vec3(1.0),scan*.85);
    vec2 cell=fract(vec2(ledS,frag_texcoord.t)*vec2(900.0,28.0));
    base.rgb*=.82+.18*smoothstep(.0,.25,min(min(cell.x,1.0-cell.x),min(cell.y,1.0-cell.y))*2.0);
    base.rgb*=.96+.04*sin(crowdparams.y*41.0+section*2.3);
    // 2027.51 screen modules: a hairline seam every 1 m (0.8 m on the ribbon) between the
    // cabinets, so the boards read as built LED screens and not as printed pictures.
    float mod1=fract(along/(ribbon?.8:1.0));
    float seamAA=max(fwidth(along/(ribbon?.8:1.0))*1.2,.004);
    base.rgb*=.55+.45*smoothstep(0.0,seamAA,min(mod1,1.0-mod1)-.006);
  }else if(adboard>.5){
    // LED boards: the advert scrolls slowly along the board (continuous derivatives across
    // the wrap), with a fine LED pixel grid.
    vec2 uv=vec2(frag_texcoord.s+crowdparams.y*.045,frag_texcoord.t);
    base=textureGrad(map_albedo,fract(uv),dFdx(uv),dFdy(uv));
    vec2 cell=fract(frag_texcoord.st*vec2(900.0,28.0));
    base.rgb*=.86+.14*smoothstep(.0,.25,min(min(cell.x,1.0-cell.x),min(cell.y,1.0-cell.y))*2.0);
  }else base=texture(map_albedo,sampleUV,playerskin>0.5?-.85:(pitchsurface>0.5?-.55:0.0));
  if(crowdparams.x>1.5)base.rgb=fanDress(base.rgb,frag_tangent,frag_tangent.y<.02,true);
  if(goalnet>.5){
    // 2027.48 goal net: the texture is thin white threads (alpha 1) around holes (alpha 0),
    // ~16% coverage. Far away the mip levels average that to a flat alpha of ~.16, which passed
    // the .12 test everywhere - the whole net became a solid white sheet ("a white plastic
    // bag"). Now: up close an antialiased alpha test on the threads; as the texels shrink below
    // a pixel, a screen-door of the averaged coverage, so a distant net is a light veil with
    // the stadium behind it. The threads are off-white rope, not glowing paper.
    float texels=max(length(dFdx(frag_texcoord.st)),length(dFdy(frag_texcoord.st)))*256.0;
    float sharp=clamp((base.a-.5)/max(fwidth(base.a),.02)+.5,0.0,1.0);
    float coverage=mix(sharp,clamp(base.a*1.15,0.0,1.0),smoothstep(.6,2.2,texels));
    ivec2 q=ivec2(gl_FragCoord.xy)&3;
    const float bayer[16]=float[16](0.,8.,2.,10.,12.,4.,14.,6.,3.,11.,1.,9.,15.,7.,13.,5.);
    if(coverage<=(bayer[q.y*4+q.x]+.5)/16.0)discard;
    base.a=1.0;
    base.rgb*=.80;
  }
  if (base.a < 0.12) discard;
  if(pitchsurface>0.5&&turforiginal>0.5){
    // ORIGINAL League Soccer turf: the pitch textures come from the original procedural
    // generator (proceduralpitch.cpp, UFG branches off) and are shaded with the original
    // deferred passes' code, carried over line by line into this forward pass:
    //   simple.frag      - G-buffer: albedo, specular (map * materialparams.y), bump normal
    //   lighting.frag    - the match's sun (Match::SetRandomSunParams: position, colour,
    //                      radius), 0.6*N.L + 0.4*pow(N.L*.5+.5,1.7), x1.90, Blinn specular
    //   ambient.frag     - + albedo * (1 + self illumination) * SSAO
    //   postprocess.frag - * SSAO, fog (fogScale from the camera FOV), brightness 1.12,
    //                      saturation 1.07*(.85+SSAO*.15), AlternateContrast .18, vignette.
    // 2027.38 SSAO: ambient.frag's estimator (32 uniform-hemisphere samples of radius 0.18 m
    // around the normal, range falloff, x1.5-0.5) on the turf, whose only occluder within
    // 0.18 m is the pitch plane itself: its expected value is closed-form - the share of the
    // hemisphere below the plane is tilt/pi (lune), x~0.85 for the range falloff - so the phone
    // gets the same AO without a depth pre-pass or 32 depth reads per pixel. Players' contact
    // occlusion comes from the contact shadows. Not carried over: the sun shadow map (shaded = 1;
    // the players' planar sun shadows stand in for it).
    // -- simple.frag
    vec3 bumpO;
    if(materialbools.x==1.0)bumpO=normalize(texture(map_normal,frag_texcoord.st).xyz*2.0-1.0);
    else bumpO=vec3(0,0,1);
    float specO;
    if(materialbools.y==1.0)specO=texture(map_specular,frag_texcoord.st).x*materialparams.y;
    else specO=materialparams.y;
    float illuminationO;
    if(materialbools.z==1.0)illuminationO=texture(map_illumination,frag_texcoord.st).x;
    else illuminationO=materialparams.z;
    vec3 normal=normalize(bumpO.x*frag_tangent+bumpO.y*frag_bitangent+bumpO.z*frag_normal);
    float shininess=materialparams.x;
    // -- lighting.frag
    vec3 worldPosition=frag_world_position;
    float dist=distance(origsunpos,worldPosition);
    vec3 lightDir=normalize(origsunpos-worldPosition);
    float nDotLD=dot(lightDir,normal);
    float scatter_nDotLD=nDotLD*0.5+0.5;
    scatter_nDotLD=pow(scatter_nDotLD,1.7);
    nDotLD=max(nDotLD,0.0);
    float resulting_nDotLD=nDotLD*0.6+scatter_nDotLD*0.4;
    float falloff=max(0.0,origsunradius-dist)/origsunradius;
    falloff=falloff*falloff;
    float brightness=1.90;
    vec3 lighted=resulting_nDotLD*falloff*origsuncolor*brightness;
    vec3 viewDir=-normalize(frag_position.xyz*mat3(viewMatrix));
    vec3 halfDir=normalize(lightDir+viewDir);
    float shininessFactor=shininess*128.0+1.0;
    float energyConservation=(shininessFactor+8.0)/(8.0*3.14159265);
    vec3 specular=pow(max(0.0,dot(normal,halfDir)),shininessFactor)*specO*falloff*origsuncolor*energyConservation;
    float shaded=1.0;
    // 2027.48 lived-in turf (owner: "the pitch is too perfect, like a cartoon"): +-3.5% tone in
    // 8-25 m patches, +-2.5% in 3-6 m clumps and a slightly worn, browner goalmouth and centre
    // circle. Grass pixels only (the chalk lines stay clean); albedo, before the original grade.
    vec4 ground=ufgTurfMap(frag_world_position.xy);
    {
      float grassO=smoothstep(.004,.03,base.g-max(base.r,base.b));
      base.rgb*=mix(vec3(1.0),(1.0+ground.x)*mix(vec3(1.0),vec3(1.07,.95,.78),ground.y*.22),grassO);
    }
    vec3 accum=(base.rgb*lighted+specular)*shaded;
    // -- ambient.frag
    float tiltO=sqrt(max(2.0-2.0*normal.z,0.0))*(1.0+.0833*(1.0-normal.z));  // acos, right to .001 up to 60 degrees
    float SSAO=1.0-0.85*tiltO/3.14159265;
    float ssaoStrength=1.0;
    SSAO=SSAO*ssaoStrength*1.5-0.5*ssaoStrength;
    SSAO=clamp(SSAO,0.0,1.0);
    // 2027.38: the ambient term carried over exactly (2027.37 had albedo x1 here by mistake,
    // which washed out the sun shading and with it the original mowing check):
    vec3 ambientBase=base.rgb;
    vec3 baseDesaturated=vec3((ambientBase.r+ambientBase.g+ambientBase.b)/3.0);
    ambientBase=baseDesaturated*0.35+ambientBase*0.65;
    ambientBase*=vec3(1.0,1.0,1.03)*0.20;
    accum+=vec3(clamp(ambientBase*(1.0+illuminationO),0.0,1.0))*SSAO;
    // -- postprocess.frag
    vec3 fragColor=accum*SSAO;
    float fragDepth=-frag_position.z;
    // 2027.43: the PC fog (near-white 0.85/0.85/0.9, up to 25% from ~20 m with a wide lens) made
    // the whole turf milky in the presentation and drone shots (owner: "the turf looks like
    // fog"). Now a faint haze of the sky horizon colour, only far away - as the UFG turf.
    vec3 fogColor=vec3(0.50,0.57,0.64);
    float fogFactor=smoothstep(45.0,160.0,fragDepth)*0.05*(1.15-origfogscale);
    fragColor=fragColor*(1.0-fogFactor)+fogColor*fogFactor;
    if(evening>.5){
      // 2027.48 evening under floodlights (original turf): a cool, emerald-green pitch lit by
      // the four banks of lamps - full light in the middle, ~15% less towards the corners - and
      // the LED boards' cool spill on the grass in front of them. Against the dark stands and
      // the night sky this reads as a floodlit evening match, not daylight with a dark sky.
      vec2 wq=frag_world_position.xy;
      // 2027.54: the light and the colour of the grass now come from ufgNightTurf below; here
      // only the spill of the boards.
      float toBoards=min(40.0-abs(wq.y),59.0-abs(wq.x));
      // 2027.51: the screens are the brightest thing at pitch level - a wider, stronger spill,
      // pulsing a little with the adverts.
      float spillN=exp(-max(toBoards,0.0)/2.6)*step(-1.0,toBoards);
      fragColor+=vec3(.70,.74,1.0)*spillN*(.15+.03*sin(crowdparams.y*.9+wq.x*.1+wq.y*.1));
    }
    float pBrightness=1.12;
    float contrastBias=0.18;
    float saturation=1.07*(0.85+SSAO*0.15);
    vec3 brtColor=fragColor*pBrightness;
    vec3 intensity=vec3(dot(brtColor,vec3(0.2125,0.7154,0.0721)));
    fragColor=mix(intensity,brtColor,saturation);  // ContrastSaturationBrightness, con 1.0
    vec3 curve=clamp(fragColor,0.0,1.0);  // (1-cos(pi x))/2 is x*x*(3-2x) to within a hundredth
    fragColor=fragColor*(1.0-contrastBias)+curve*curve*(3.0-2.0*curve)*contrastBias;
    if(evening>.5)
      fragColor=ufgNightTurf(max(fragColor,0.0),frag_world_position,
        -normalize(frag_position.xyz*mat3(viewMatrix)),smoothstep(.20,.42,1.0-max(base.r,base.b)/max(base.g,.001)));  // chalk is only faintly green
    if(rain>0.0){
      vec3 toEyeW=-normalize(frag_position.xyz*mat3(viewMatrix));
      float overcast=smoothstep(0.0,.55,rain);
      float grassW=smoothstep(.12,.30,1.0-max(base.r,base.b)/max(base.g,.001));
      if(evening<.5)fragColor*=mix(vec3(1.0),vec3(.80,.86,.90),overcast);  // no warm sun
      float grainW=clamp(dot(base.rgb,vec3(.2126,.7152,.0722))/max(dot(textureLod(map_albedo,frag_texcoord.st,5.0).rgb,vec3(.2126,.7152,.0722)),.01),.3,2.0);
      fragColor=ufgWetTurf(fragColor,frag_world_position,toEyeW,grainW,grassW,ground);
      fragColor=mix(fragColor,evening>.5?vec3(.030,.036,.050):vec3(.40,.43,.45),overcast*.10*smoothstep(25.0,120.0,fragDepth));
    }
    vec2 uv=gl_FragCoord.xy/origviewport*2.0-1.0;
    float distSq=dot(uv,uv);
    float vignette=max(0.0,1.0-distSq*0.06);
    fragColor*=vignette;
    vec3 c=clamp(fragColor,0.0,1.0);
#ifdef UFG_LINEAR_OUTPUT
    vec3 o1=sqrt(c),o2=sqrt(o1),o3=sqrt(o2);
    vec3 oS=0.662002687*o1+0.684122060*o2-0.323583601*o3-0.022541147*c;
    c=mix(oS,c*12.92,lessThanEqual(c,vec3(0.0031308)));
#endif
    stdout=vec4(c,base.a);
    return;
  }
  if(playerskin>0.5&&frag_glove.x>0.5){
    // 2027.6 keeper gloves, drawn over the bare hands: a black wrist strap with a lime
    // edge, then a white glove. The hand texture's own shading keeps fingers and creases.
    float t=frag_glove.y;
    float luma=dot(base.rgb,vec3(.2126,.7152,.0722));
    float crease=clamp(luma/.42,.82,1.10);
    vec3 glove=vec3(.90,.91,.93);
    float strap=1.0-smoothstep(.20,.26,t);
    glove=mix(glove,vec3(.05,.055,.06),strap);
    float edge=smoothstep(.17,.20,t)*(1.0-smoothstep(.24,.27,t));
    glove=mix(glove,vec3(.55,.85,.10),edge);
    float tips=smoothstep(.78,.92,t);
    glove=mix(glove,vec3(.80,.82,.85),tips*.6);
    base.rgb=glove*crease;
  }
  // 2026.21: stands were too bright and white; shade supporters like a
  // covered stand (darker, slightly desaturated), clothing colours kept.
  if(crowdparams.x>0.5){
    float crowdLuma=dot(base.rgb,vec3(.2126,.7152,.0722));
    // 2026.21.5: a touch more colour and contrast so the stands read as people rather than
    // a grey mass, at the same average brightness.
    // 2027.9: eFootball-like stands - a dense, crisp, colourful crowd with deep contrast.
    // 2027.17: calmer, darker stands (the 2027.9 colour/contrast boost read as too bright and
    // busy next to the pitch): +8% colour, a gentle contrast, 15% darker.
    // 2027.22: clothing colours +18% and a firmer contrast so people read as people, not a
    // grey mass; the average level stays where 2027.17 put it.
    // 2027.36: the reference stands are crisp, individual people (high local contrast) in the
    // clubs' colours; same average level, firmer contrast than before.
    // 2027.55: the new people have their own light, real skin and denim: less colour, same level.
    base.rgb=mix(vec3(crowdLuma),base.rgb,1.02)*.60;
    base.rgb=max(base.rgb+(base.rgb-vec3(crowdLuma*.60))*.22,0.0);
  }
  bool concrete=frag_texcoord.z < -100.0 && crowdparams.x<.5 && pitchsurface<.5;
  if(concrete)base.rgb*=.70; // 2027.17: concrete a little darker (was .80), calmer stadium
  float turfMask=0.0,detailHeight=1.0,detailFade=0.0,detailLight=1.0;
  if(pitchsurface>0.5&&pitchdetailparams.x>0.0){
    float low=min(base.r,min(base.g,base.b)),chroma=max(base.r,max(base.g,base.b))-low;
    float chalk=smoothstep(0.25,0.50,low)*(1.0-smoothstep(0.03,0.08,chroma));
    turfMask=(1.0-chalk)*smoothstep(0.001,0.012,base.g-max(base.r,base.b));
    vec2 detailUV=frag_world_position.xy/vec2(105.0,68.0)*pitchdetailparams.y;
    vec2 photoDx=dFdx(detailUV),photoDy=dFdy(detailUV);
    float footprint=pitchFootprint(detailUV);
    float microFade=1.0-smoothstep(.035,.12,footprint*2.75);
    vec3 photoMacro=texture(map_pitchdetail,detailUV,-.45).rgb;
    vec3 photoMicro=photoMacro;
    if(microFade>0.0)photoMicro=textureGrad(map_pitchdetail,detailUV*2.75,photoDx*(2.75*exp2(-.35)),photoDy*(2.75*exp2(-.35))).rgb;
    float macroH=clamp(dot(photoMacro,vec3(.2126,.7152,.0722))*pitchdetailparams.x,0.0,2.0);
    float microH=clamp(dot(photoMicro,vec3(.2126,.7152,.0722))*pitchdetailparams.x,0.0,2.0);
    detailFade=1.0-smoothstep(.085,.26,footprint);
    detailHeight=mix(macroH,macroH*.68+microH*.32,microFade);
    // Fine blade grain (micro) over a calm macro: the photo's 1-2 m mottling made the turf
    // look blotchy.
    // 2027.33: twice the blade grain - the reference turf has a crisp texture, ours was flat.
    detailLight=1.0+(.06*(macroH-1.0)*detailFade+.22*(microH-1.0)*microFade)*turfMask;  // 2027.36: grain as on the reference
    // Neutral sunlit foliage grade: reduce neon chroma, retain source texture
    // and chalk masks. No painted grass overlay or displaced field lines.
    float luma=dot(base.rgb,vec3(.2126,.7152,.0722));
    // 2027.9: eFootball-like turf (measured on a reference frame): brighter, warm natural
    // green (sRGB ~90,127,58), soft but visible mowing lanes (+-7%).
    // 2027.33: the owner's reference frame (a top console football game) measures the turf at
    // sRGB ~50,120,70 - a saturated, slightly blue green; ours was an olive ~68,102,48. Fuller
    // colour and the hue pulled from yellow towards blue-green (linear-light gains).
    vec3 graded=max((vec3(luma)+(base.rgb-vec3(luma))*1.06)*vec3(.80,1.70,2.55),vec3(0.0));
    base.rgb=mix(base.rgb,graded,turfMask);
    // Contrast the existing achromatic chalk mask, with a pixel-footprint AA
    // transition. No new or displaced field lines / extra line geometry.
    float aa=max(fwidth(low),.025);
    float line=smoothstep(.22-aa,.22+aa,low)*(1.0-smoothstep(.03,.08,chroma));
    // 2027.34: painted chalk sits on the blades: it takes the grass grain and lets ~16% of the
    // green through, instead of a flat white strip.
    float chalkGrain=1.0+.16*(microH-1.0)*microFade+.06*(macroH-1.0)*detailFade;
    base.rgb=mix(base.rgb,vec3(max(low,.90))*chalkGrain,line*.84);
  }
  vec3 normal = normalize(frag_normal);
  if (crowdparams.x > 1.5) {
    vec3 facet = normalize(cross(dFdx(frag_world_position), dFdy(frag_world_position)));
    if (!gl_FrontFacing) facet = -facet;
    normal = normalize(mix(normal, facet, frag_glove.x));
  } else if (materialbools.x > 0.5 && crowdparams.x < 0.5) {
    vec3 bump = texture2D(map_normal, frag_texcoord.st).xyz * 2.0 - 1.0;
    if (pitchsurface > 0.5) {
      // Dry cut turf: fine directional normals, filtered by the pixel footprint.
      // Base normal path remains independent of the photographic colour grade.
      vec2 grainUV = frag_world_position.xy * vec2(0.18, 0.52);
      vec2 footprint = fwidth(frag_world_position.xy) * vec2(3.0, 7.0);
      float detailFade = 1.0 - smoothstep(0.16, 0.75, max(footprint.x, footprint.y));
      vec2 grain=vec2(0.0);
      if(pitchdetailparams.x<=0.0)grain=texture2D(map_normal, grainUV).xy*2.0-1.0;
      bump.xy = bump.xy * 0.65 + grain * (0.11 * detailFade);
      bump.z = max(bump.z, 0.92);
    }
    normal = normalize(bump.x * frag_tangent + bump.y * frag_bitangent + bump.z * frag_normal);
  }
  if(pitchsurface>0.5&&pitchdetailparams.x>0.0){
    // Reuse the SAME photographic fetch for its height derivatives. The small
    // 1.2 mm relief is expressed in world metres and fades before aliasing.
    vec2 dx=dFdx(frag_world_position.xy),dy=dFdy(frag_world_position.xy);
    float determinant=dx.x*dy.y-dx.y*dy.x;
    vec2 slope=vec2(dFdx(detailHeight)*dy.y-dFdy(detailHeight)*dx.y,
                   dFdy(detailHeight)*dx.x-dFdx(detailHeight)*dy.x)/max(abs(determinant),.000001)*sign(determinant);
    normal=normalize(normal+vec3(clamp(-slope*.0012,vec2(-.065),vec2(.065))*detailFade*turfMask,0.0));
  }
  // Raise the shaded-side fill slightly while keeping sunlit whites at 1.0.
  // 2027.34: the turf keeps its level with the lower sun (.76+.24*.90 before).
  float light = 0.78 + 0.27 * max(dot(normal, UFG_SUN), 0.0);
  vec3 playerLit=vec3(0.0),playerShine=vec3(0.0);
  if(playerskin>.5){
    float kind=materialparams.x;  // donorplayers.cpp: .03 print, .06 cloth, .10 skin, .14 hair, .18 boots, .22 eyes
    bool cloth=kind<.08||frag_glove.x>.5,skin=!cloth&&kind<.12,hair=kind>.12&&kind<.16,boot=kind>.16&&kind<.20;
    float open=1.0-clamp(frag_texcoord.z,0.0,1.0);  // baked: how much of the sky the body leaves free here
    if(cloth&&playerdetail.x>0.0&&frag_glove.x<.5){
      vec3 fold=ufgFolds();
      if(kind>.045){
        vec3 knit=ufgMesh();
        fold.xy+=knit.xy;base.rgb*=1.0+knit.z*.34;
      }
      vec3 g=(frag_tangent*fold.x+frag_bitangent*fold.y)*playerdetail.x*(1.0+.22*kitsoak);
      normal=normalize(normal-(g-normal*dot(g,normal)));
      open*=mix(1.0,fold.z,playerdetail.x);
    }
    vec3 toEye=-normalize(frag_position.xyz*mat3(viewMatrix));
    float ndl=dot(normal,UFG_SUN),nv=clamp(dot(normal,toEye),.02,1.0);
    float shade=ufgSelfShadow(frag_world_position,normalize(frag_normal))*mix(.55,1.0,open);
    vec3 key,shaded=vec3(shade);
    if(skin){
      // Under the skin the light wanders, the red one farthest: no hard edge between light and shade,
      // and a warm one.
      vec3 w=vec3(.46,.27,.20);
      key=clamp((vec3(ndl)+w)/(1.0+w),0.0,1.0);
      shaded=vec3(shade*(1.0+.55*(1.0-shade)),shade*(1.0+.08*(1.0-shade)),shade);
      float luma=dot(base.rgb,vec3(.2126,.7152,.0722)),fair=smoothstep(1.06,1.25,base.r/max(base.b,.001));
      // no skin throws back more than about half of the light: the fair ones were chalk
      base.rgb=mix(base.rgb,mix(vec3(luma),base.rgb,1.0+.30*smoothstep(.22,.55,luma))/(1.0+max(luma-.24,0.0)*1.30),fair);
    }else key=vec3(clamp((ndl+.25)/1.25,0.0,1.0));
    key*=key*(3.0-2.0*key);
    float up=normal.z*.5+.5,low=mix(.80,1.03,smoothstep(.0,1.10,frag_local_height));
    float bank=evening>.5?clamp(dot(normal,UFG_BANK)*.75+.25,0.0,1.0):0.0;
    if(rain>0.0&&evening<.5){  // 2027.60 under the clouds: soft light from the whole sky
      float overcast=smoothstep(0.0,.55,rain)*.80;
      key=mix(key,vec3(.40+.34*normal.z),overcast);
      shaded=mix(shaded,vec3(.62+.38*open),overcast);
    }
    playerLit=vec3(mix(.42,.575,up)*open)+key*shaded*(evening>.5?.59:.655)+vec3(.15*bank*open);
    playerLit*=low;
    float sun=key.g*shade;
    vec3 tint=mix(vec3(.90,1.0,.88),vec3(1.0,1.0,1.04),up)*mix(vec3(.97,.99,1.04),vec3(1.03,1.0,.95),sun);
    if(evening>.5)tint*=vec3(.94,.98,1.05);
    float rim=1.0-nv,rim3=rim*rim*rim;
    float edge=(.13*rim3*smoothstep(.2,1.0,frag_local_height)+(evening>.5?.11*rim*rim:0.0))*open;
    if(cloth)edge+=.10*rim3*open;  // the nap of the cloth
    float head=smoothstep(1.38,1.58,frag_local_height);
    playerLit+=vec3(edge+.07*head*nv);
    if(keylight>0.0){  // 2027.56: the lamp above the lens, a few metres deep
      float near=1.0-smoothstep(6.0,17.0,length(frag_position.xyz));
      float lamp=clamp(dot(normal,normalize(toEye+vec3(0.0,0.0,.55)))*.8+.2,0.0,1.0)*mix(.6,1.0,open);
      float pale=dot(base.rgb,vec3(.2126,.7152,.0722));
      playerLit+=vec3(keylight*near*lamp*mix(.30,.52,head)*(1.0-.62*smoothstep(.12,.62,pale)));
      tint*=mix(vec3(1.0),vec3(1.05,1.0,.93),keylight*near*.8);
    }
    playerLit*=tint;
    // What shines: damp skin, the smooth knit, hair along its strands, the leather of the boots.
    // 2027.60: the shirt soaks from the shoulders down, clings and shines a little in the folds; the
    // hair turns dark; the skin is damp, not varnished.
    float wet=kitsoak;
    if(cloth&&wet>0.0){
      float patchy=.5+.25*sin(frag_bind.x*19.0+3.0*sin(frag_bind.z*8.0))+.25*sin(frag_bind.z*15.0+2.0*sin(frag_bind.x*11.0+frag_bind.y*9.0));
      wet=smoothstep(-.10,.45,wet*1.45-.55*patchy-.45*(1.0-smoothstep(.2,1.45,frag_local_height)));
    }
    float rough=skin?.60:cloth?.78:boot?.36:.20,f0=skin?.026:cloth?.030:.045;
    if(wet>0.0){
      float lk=dot(base.rgb,vec3(.2126,.7152,.0722));
      if(cloth)base.rgb=max(mix(vec3(lk),base.rgb,1.0+.12*wet),0.0)*(1.0-mix(.44,.20,smoothstep(.18,.70,lk))*wet);
      else if(hair)base.rgb*=1.0-.38*wet;
      else if(skin)base.rgb*=1.0-.05*wet;
      rough*=1.0-(cloth?.30:skin?.24:.20)*wet;
      f0*=1.0+(cloth?.55:.25)*wet;
    }
    float gleam=0.0;
    for(int i=0;i<2;i++){
      vec3 l=i==0?UFG_SUN:UFG_BANK;
      float power=i==0?shade*1.9*(evening>.5?1.0:1.0-.55*smoothstep(0.0,.55,rain)):(evening>.5?1.2:.35)*open,nl=clamp(dot(normal,l),0.0,1.0);
      if(nl<=0.0)continue;
      vec3 h=normalize(l+toEye);
      if(hair){
        vec3 strand=normalize(cross(normal,frag_tangent)+normal*.12);
        float t=dot(strand,h);
        gleam+=pow(max(1.0-t*t,0.0),14.0)*.045*power*smoothstep(0.0,.5,nl)*clamp(dot(base.rgb,vec3(.3,.6,.1))*3.0,.03,.30);
      }else gleam+=ufgGloss(clamp(dot(normal,h),0.0,1.0),nv,nl,clamp(dot(l,h),0.0,1.0),rough,f0)*power;
    }
    playerShine=vec3(1.0,.985,.95)*min(gleam,.9)*(cloth?.45:skin?.62*smoothstep(.012,.05,dot(base.rgb,vec3(.2126,.7152,.0722))):1.0);  // hair painted on the head stays dull
  }
  // Offline hemisphere AO on the two static concrete tribunes. Tagged spare
  // UV.z carries a neutral scalar; no dynamic crowd shadows or extra texture.
  if(frag_texcoord.z < -100.0 && crowdparams.x < 0.5 && pitchsurface < 0.5)
    light *= clamp(frag_texcoord.z + 102.0, 0.45, 1.0);
  if(concrete){
    // Soft contact at the occupied seat grid, on top of actual baked AO.
    float row=abs(fract((abs(frag_world_position.y)-44.8)/.8+.5)-.5)*.8;
    float seat=abs(fract(frag_world_position.x/(4.0/3.0)+.5)-.5)*(4.0/3.0);
    float contact=(1.0-smoothstep(.04,.35,row))*(1.0-smoothstep(.12,.58,seat));
    light*=1.0-.16*contact;
  }
  if(crowdparams.x>1.5)light*=mix(.78,1.0,smoothstep(.03,.38,frag_local_height));
  // 2027.34 stand depth: the sun is behind the far stand, so its seats sit in their own roof's
  // shade (-14%), and on every stand the rows deep under the roof fall darker than the front
  // rows (up to -24% at the back wall). Static and analytic: no shadow maps, no extra pass.
  if(crowdparams.x>.5||concrete){
    vec2 wp=frag_world_position.xy;
    bool sideStand=abs(wp.y)*1.35>abs(wp.x);
    float depthInStand=sideStand?abs(wp.y):abs(wp.x);
    float underRoof=smoothstep(sideStand?47.0:62.0,sideStand?64.0:80.0,depthInStand);
    float awayFromSun=sideStand?step(0.0,wp.y):step(wp.x,0.0);
    light*=(1.0-.24*underRoof)*(1.0-.14*awayFromSun);
  }
  // 2027.8 roof underside (flat grey before): steel trusses every 7.5 m across the stand,
  // purlins along it, and shade deepening towards the back wall, like the PC stadium.
  if(pitchsurface<.5&&playerskin<.5&&crowdparams.x<.5&&normal.z<-.55&&frag_world_position.z>9.0){
    vec2 wp=frag_world_position.xy;
    bool side=abs(wp.y)*1.35>abs(wp.x);
    float across=side?wp.x:wp.y, depth=side?abs(wp.y):abs(wp.x);
    float aaT=max(fwidth(across)*1.5,.02),aaP=max(fwidth(depth)*1.5,.02);
    float truss=1.0-smoothstep(.10,.10+aaT,abs(fract(across/7.5+.5)-.5)*7.5);
    float purlin=1.0-smoothstep(.05,.05+aaP,abs(fract(depth/2.2+.5)-.5)*2.2);
    float back=smoothstep(side?46.0:62.0,side?66.0:84.0,depth);
    light*=(1.0-.38*back)*(1.0-.30*truss)*(1.0-.12*purlin*(1.0-truss));
    if(evening>.5)light*=.22;  // 2027.50 (.34 in 2027.48): the roof's underside is in the dark at night
  }
  if(pitchsurface>0.5){
    // Neutral directional response of 5.5 m mower lanes, not painted stripes
    // or an RGB overlay. Soft borders avoid a tiled/carpet appearance.
    // 2027.10: crisp, straight mower lanes like eFootball - the edge is antialiased over one
    // pixel instead of blurred over 70 cm (the soft wavy edges read as painted/cartoon).
    // 2027.34: real mower lanes are not ruler-straight - the border wanders a few cm.
    float lane=(frag_world_position.x+52.5)/5.5+(turfNoise(frag_world_position.xy*vec2(.9,.35))-.5)*.016;
    float phase=fract(lane);
    float laneAA=max(fwidth(lane)*1.25,.002);
    float edge=smoothstep(0.0,laneAA,min(phase,1.0-phase));
    float direction=mod(floor(lane),2.0)<1.0?1.0:-1.0;
    float smallest=min(base.r,min(base.g,base.b));
    float chroma=max(base.r,max(base.g,base.b))-smallest;
    float chalk=smoothstep(0.25,0.50,smallest)*(1.0-smoothstep(0.03,0.08,chroma));
    // Blades in alternate lanes lean towards +y/-y: a lane looks bright when
    // the camera looks along its lean and dark against it, like real turf.
    vec3 viewDir=normalize(frag_position.xyz*mat3(viewMatrix));
    float along=clamp(viewDir.y*1.6,-1.0,1.0);
    float mowing=pitchdetailparams.x>0.0?.145:.10;  // 2027.36: reference lanes differ ~25%  // 2027.22: softer lanes (were .14/.10); 2027.31 kept
    // 2027: a continuous response. sign(along) flipped exactly at the screen centre when the
    // footballer camera looked along the pitch - half the turf lighter, a seam in the middle.
    // Visible from every camera (eFootball keeps its lanes behind the goal too); the lean
    // only strengthens them when looking along the pitch. No sign flip: no seam.
    light*=1.0+mowing*direction*edge*(1.0-chalk)*(.62+.38*abs(along));
    // Lanes mown towards the camera catch the sky: paler, warmer, slightly silvery (measured
    // on the eFootball frame: light lanes 109,143,77 vs dark 80,113,52 sRGB).
    // 2027.31: the lit lanes are a lighter, fresher green - not the silvery-violet tint
    // (1.20,1.04,1.32) that looked like a plastic film laid over the grass.
    float litLane=max(direction,0.0)*edge*(1.0-chalk)*(.62+.38*abs(along));
    base.rgb*=mix(vec3(1.0),vec3(1.06,1.10,.96),litLane);
    // Large-scale irregularity (8-25 m patches) and goalmouth/centre wear.
    vec2 wp=frag_world_position.xy;
    float patches=turfNoise(wp*.07); // one octave: ~4 ALU hashes per pixel
    float wear=exp(-sq2((wp-vec2(sign(wp.x)*48.0,0.0))*vec2(.22,.17)))+
               .6*exp(-sq2(wp*vec2(.16,.16)));
    // A clean, tournament-quality surface: only a hint of large-scale variation and wear.
    light*=1.0+(patches-.5)*.035*(1.0-chalk);
    // 2027.34 natural unevenness: 3-6 m clumps of slightly fresher (blue-green) and drier
    // (yellow-green) grass, +-3%, and a lighter tone along each lane's centre where the roller
    // presses the blades flattest. Same noise function, one more fetch-free octave.
    float clumps=turfNoise(wp*.23+vec2(17.0,5.0));
    // (Applied as light plus a +-1.5% hue: a stronger tint on the albedo is amplified by the
    // linear-light turf grade and darkened the whole pitch on the preview.)
    light*=1.0+((clumps-.5)*.05+.03*(1.0-abs(phase*2.0-1.0)))*(1.0-chalk);
    base.rgb*=mix(vec3(1.015,1.0,.985),vec3(.985,1.0,1.015),clumps);
    base.rgb=mix(base.rgb,base.rgb*vec3(1.10,.96,.80),clamp(wear,0.0,1.0)*.14*(1.0-chalk));
    if(pitchdetailparams.x>0.0){
      light*=detailLight*(1.0+.025*turfMask);
      // Soft directional grass sheen, not a white plastic/gloss overlay.
      float alignment=max(dot(normal,normalize(vec3(-.35,-.67,1.28))),0.0);
      float a2=alignment*alignment,a4=a2*a2,a8=a4*a4;
      light+=.018*a8*a4*(.7+.3*direction*edge)*turfMask;
    }
  }
  float emission = materialparams.z;
  if (materialbools.z > 0.5) emission *= texture2D(map_illumination, frag_texcoord.st).r;
  float spec = materialparams.y;
  if (materialbools.y > 0.5) spec *= texture2D(map_specular, frag_texcoord.st).r;
  float facing = max(normal.z, 0.0);
  float facing2 = facing * facing;
  float facing4 = facing2 * facing2;
  float facing8 = facing4 * facing4;
  float gloss = pitchsurface > 0.5 ? 0.0015 : 0.035;
  if(evening>.5){
    // Floodlights: the pitch is the brightest thing in the stadium, stands
    // and roofs fall into shade, a warm-white key with stronger player rims.
    if(pitchsurface>.5){
      float spot=1.0-smoothstep(30.0,75.0,length(frag_world_position.xy*vec2(.85,1.25)));
      light*=.82+.22*spot;
    }else if(crowdparams.x>.5||frag_texcoord.z<-100.0){
      light*=.33;  // 2027.54 (.40 in 2027.48, .46 before): the stands sit back in the dark
      // 2027.51 the lamp row over the ribbon screen lights the first rows of the upper tier and
      // the screens light the front of the lower one.
      vec3 wq=frag_world_position;
      bool sideQ=abs(wq.y)*1.35>abs(wq.x);
      float dq=sideQ?abs(wq.y)-58.8:abs(wq.x)-78.8;
      float upperFront=(1.0-smoothstep(0.0,8.0,dq))*smoothstep(9.8,10.2,wq.z)*(1.0-smoothstep(12.0,15.5,wq.z));
      float dl=sideQ?abs(wq.y)-40.0:abs(wq.x)-59.0;
      float lowerFront=(1.0-smoothstep(0.0,13.0,dl))*(1.0-smoothstep(1.5,6.0,wq.z));
      light*=1.0+1.6*upperFront+1.5*lowerFront;
    }else if(playerskin<=.5){
      light*=.62;
    }
  }
  // 2027 stadium shadow (as on the PC/GRF renderer, which casts the stands' shadow across the
  // turf): an analytic shadow of the main stand roof for the turf and the players, from a low
  // afternoon sun behind the near stand. Roof edge ~48 m from the halfway line, ~26 m high.
  // Daylight and dry weather only; no shadow maps, a handful of ALU per pixel.
  float standShade=0.0;
  if(false&&evening<=.5&&rain<.3&&(pitchsurface>.5||playerskin>.5)){  // 2027: off - read as a coloured band
    vec3 wp=frag_world_position;
    // Near (-y, camera-side) stand, like the PC renderer's shadow across the near half.
    float rise=(48.0+wp.y)*.677+wp.z;            // height of the sun ray above the roof line
    float along=abs(wp.x+(48.0+wp.y)*.40);       // the ray drifts along x before the roof
    standShade=smoothstep(27.5,24.5,rise)*(1.0-smoothstep(58.0,66.0,along))*step(-48.0,wp.y);
    light*=1.0-.30*standShade;
  }
  vec3 color = base.rgb * (light + emission) + vec3(spec * gloss * facing8);
  if(playerskin>.5)color=base.rgb*playerLit+playerShine;
  if(standShade>0.0)color*=mix(vec3(1.0),vec3(.94,.97,1.05),standShade);  // cool sky fill in shade
  // Rain: the clouds take the sun (the wet turf itself: ufgWetTurf at the end).
  if(rain>0.0){
    float overcast=smoothstep(0.0,.55,rain);
    color*=evening>.5?vec3(1.0-.08*overcast):mix(vec3(1.0),vec3(.84,.88,.92),overcast);
  }
  // LED boards are self-lit: keep them bright regardless of the stand shading.
  if(adboard>.5)color=mix(color,base.rgb*(adboard>1.5?1.32:1.18)*(evening>.5?1.12:1.0),adboard>1.5?.85:.75);
  if(adboard>1.5&&evening>.5){
    // 2027.51 at night the screens are the light source, not a lit picture: full self-lit
    // colour, lifted so the adverts glow against the dark stadium.
    color=base.rgb*1.55+base.rgb*base.rgb*.35;
  }
  if(adboard>1.5&&frag_world_position.z>5.0){
    // 2027.51 a row of lamps along the top of the ribbon screen (the lip of the upper tier):
    // warm-white units every 0.8 m in a dark housing, lit at night, with a glow spilling down
    // over the top of the screen.
    float v=frag_texcoord.t;
    float along2=abs(frag_world_position.y)>44.0?frag_world_position.x:frag_world_position.y;
    float strip=smoothstep(.76,.78,v);
    float c=abs(fract(along2/1.0)-.5)*1.0;
    float aaC=max(fwidth(along2)*1.2,.01);
    float lampDot=(1.0-smoothstep(.17,.17+aaC,c))*smoothstep(.80,.83,v)*(1.0-smoothstep(.95,.98,v));
    vec3 housing=vec3(.035,.037,.045);
    vec3 lit=evening>.5?vec3(1.0,.95,.86)*2.6:vec3(.55,.55,.52);
    // far away the units merge into one bright line instead of vanishing between pixels
    float far=smoothstep(.04,.12,fwidth(along2));
    lampDot=mix(lampDot,.55*smoothstep(.80,.83,v)*(1.0-smoothstep(.95,.98,v)),far);
    color=mix(color,mix(housing,lit,lampDot),strip);
    if(evening>.5)color+=vec3(1.0,.93,.80)*.22*(1.0-smoothstep(.0,.40,abs(.85-v)))*(1.0-strip);
  }
  // 2027.28: the LED boards light the turf in front of them (a soft cool spill, ~2 m).
  if(pitchsurface>.5){
    float toBoards=min(40.0-abs(frag_world_position.y),59.0-abs(frag_world_position.x));
    float spill=exp(-max(toBoards,0.0)/1.8)*step(-1.0,toBoards);
    color+=vec3(.55,.72,1.0)*spill*(.045+.015*sin(crowdparams.y*.9+frag_world_position.x*.1));
  }
  // 2027.22: no camera flashes in the stands (the white pops read as glitches).
  if(evening>.5)color*=vec3(1.04,1.0,.92);
  if(playerskin>.5){
    vec3 viewDirection=-frag_position.xyz/max(length(frag_position.xyz),.001);
    vec3 viewNormal=normalize(mat3(viewMatrix)*normal);
    float rim=1.0-max(dot(viewNormal,viewDirection),0.0);rim*=rim;rim*=rim;
    color+=base.rgb*.035*rim*max(normal.z*.5+.5,0.0);  // 2027.48 (was .055)
  }
  if(pitchsurface<.5&&playerskin<.5&&crowdparams.x<.5&&adboard<.5){
    // 2027.22: stadium structure (walls, roof, stairs): muted paint - the green band under the
    // roof read as cartoon - and under floodlights the roof no longer outshines the pitch.
    float sl=dot(color,vec3(.2126,.7152,.0722));
    color=mix(vec3(sl),color,.62);
    if(evening>.5&&frag_world_position.z>9.0)color*=.78;
    // 2027.50: the thin roof trusses and mast legs are self-lit white in the model: under the
    // night sky they are unlit steel, capped at a dark grey.
    if(evening>.5&&frag_world_position.z>15.0)color=min(color,vec3(.042,.047,.062));  // 2027.54 (.12): thin white trusses flickered
    if(evening>.5){
      // 2027.48 floodlights: a row of lamp units along the front edge of every roof (its
      // underside rises to z~31 over the touchline) and the lamp racks on the masts above the
      // roofs (z>33, the faces turned to the pitch) shine white, with a soft halo around the
      // roof lamps. Emissive only - no extra lights or passes.
      vec3 wp=frag_world_position;
      bool sideStand=abs(wp.y)*1.35>abs(wp.x);
      float across=sideStand?wp.x:wp.y;
      vec2 outward=sideStand?vec2(0.0,sign(wp.y)):vec2(sign(wp.x),0.0);
      float facesPitch=dot(normal.xy,-outward);
      // 2027.54: only the front edge - the purlins behind it face the pitch as well and drew
      // broken white lines over the dark roof.
      if(wp.z>26.0&&abs(normal.z)<.65&&facesPitch>.55&&(sideStand?abs(wp.y)-50.0:abs(wp.x)-70.0)<1.2){
        // the roof's leading edge (a facing turned to the pitch): lamp units every 2.8 m
        float cell=abs(fract(across/2.8+.5)-.5)*2.8;
        float aaL=max(fwidth(across)*1.5,.03);
        float unit=1.0-smoothstep(.55,.55+aaL,cell);
        color=mix(color*.35,vec3(1.0,.98,.94)*1.4,unit);
        color+=vec3(.22,.24,.30)*(1.0-unit)*(1.0-smoothstep(.55,1.4,cell));
      }
      // 2027.50: masts and rack frames above the roofs are dark steel against the night sky
      // (a multiplier kept them white: the material is self-lit), and the front of each rack
      // is a grid of lamps, 6 x 2 per rack, the brightest thing in the frame.
      if(wp.z>32.0)color=vec3(.030,.034,.044)+color*.04;
      if(abs(abs(wp.y)-50.0)<.12&&wp.z>37.55&&wp.z<39.05){
        float u=fract((wp.x+51.0)/2.0),w=fract((wp.z-37.6)/.725);
        float lamp=(1.0-smoothstep(.30,.42,abs(u-.5)))*(1.0-smoothstep(.28,.42,abs(w-.5)));
        color=mix(vec3(.05,.055,.07),vec3(1.0,.99,.96)*1.6,lamp);
      }
    }
  }
  if(concrete||crowdparams.x>.5){
    // Local stadium treatment, not a full-screen grade over players / pitch.
    float topFill=max(normal.z,0.0)*.045;
    color*=vec3(1.0+topFill,1.0+topFill*.63,1.0+topFill*.23);
    // Bounded filmic shoulder; keeps dark concrete dark and highlights soft.
    color=color*(1.0+.12*color)/(1.0+.24*color);
    color*=.92; // 2027.17: the stadium sits a little darker than the pitch and players
    float rows=smoothstep(45.0,76.0,abs(frag_world_position.y));
    color=mix(color,vec3(.24,.235,.22),rows*.035);
  }
  // The near pitch should retain its native albedo, without a blue fog overlay.
  // Distant stadium materials keep their existing atmospheric depth.
  float fog=0.0;
  if(pitchsurface<=.5&&playerskin<=.5)fog=clamp(length(frag_position.xyz)*.0004,0.0,.06);  // 2027.33: less milk
  if(pitchsurface>0.5)fog=smoothstep(28.0,120.0,length(frag_position.xyz))*.03;  // 2027.33 (was .07)
  // 2026.21.6: haze tinted towards the new sky horizon so distant stands sit in the same air.
  if(evening>.5&&pitchsurface<.5&&playerskin<.5&&adboard<.5&&goalnet<.5&&frag_world_position.z<32.0
      &&(crowdparams.x>.5||abs(frag_world_position.x)>57.0||abs(frag_world_position.y)>38.5)){  // not the goals
    // 2027.54 night colours of the stadium: concrete, seats and paint lose their daylight hue
    // (the dark green wall under the roof) and take the blue of the night; people keep theirs,
    // with a firmer contrast between the lit and the dark.
    float nl=dot(color,vec3(.2126,.7152,.0722));
    bool people=crowdparams.x>.5;
    color=mix(vec3(nl),color,people?.95:.22)*(people?vec3(.86,.93,1.16):vec3(.50,.66,1.14));
    color*=people?.72+1.5*nl/(nl+.10):
      1.0-.52*(1.0-smoothstep(.9,2.2,frag_world_position.z));  // the walkway behind the boards
  }
  color = mix(color, evening>.5?vec3(0.010,0.018,0.052):vec3(0.50, 0.57, 0.64), fog);
  if(evening>.5){
    // 2027.50 night air. Cheap everywhere: a light cool haze growing with distance. The full
    // floodlight in-scatter (ufgNightAir, 16 lamp points) only where the racks' halo falls on
    // geometry - the roofs, masts and the top of the stands (z>18), a small part of the frame;
    // the sky pass (mobile_sky.cpp) draws the rest of the halo and the lit veil.
    vec3 rel=frag_position.xyz*mat3(viewMatrix);
    float len=length(rel);
    float a=.45+.35*smoothstep(20.0,140.0,len);
    if(frag_world_position.z>18.0)
      a=dot(ufgNightAir(frag_world_position-rel,rel/max(len,.001),len),vec3(.333));
    float halo=max(a-.9,0.0);
    color+=vec3(.80,.88,1.0)*.10*halo*halo+vec3(.05,.11,.30)*.016*a;  // halo + light cool haze
  }
  // 2027 broadcast grade. (1) Highlight shoulder: values above .80 roll off smoothly instead
  // of clipping, so a white kit in the sun keeps its folds (1.0 -> .91, 1.3 -> .98).
  // (2) Players and turf get +8% saturation and a slight S-curve for depth; the stands,
  // sky and boards keep their tuned look.
  vec3 over=max(color-.80,0.0);
  color-=over-over/(1.0+over*4.5);
  if(playerskin>.5||pitchsurface>.5){
    float l=dot(color,vec3(.2126,.7152,.0722));
    // Players +8% saturation; the turf slightly less saturated and warmer, like the PC
    // renderer's natural grass (the boosted turf read as neon green on the phone).
    color=max(mix(vec3(l),color,playerskin>.5?1.08:.90),0.0);
    // 2027.22: a deeper, natural green like eFootball's pitch (sRGB ~92,130,59 -> ~68,100,47):
    // the bright turf read as a cartoon.
    // (linear light: x0.55 here is ~x0.76 in sRGB).
    // 2027.33: measured against the owner's reference frame (light lanes sRGB ~70,136,82, dark
    // ~48,117,71): the grass keeps some blue - ours was a yellow-green ~45,113,33. Pull 32%
    // towards luminance first, then the deep cool green.
    // Chalk lines (no green dominance) keep the old neutral multiplier so they stay white.
    if(pitchsurface>.5){
      float grass=smoothstep(.004,.03,color.g-max(color.r,color.b))*(1.0-smoothstep(.30,.55,l));
      // 2027.36: the owner's latest reference (sunlit match frame) is a warm, sunlit grass green
      // with almost no blue - light lanes sRGB ~88,140,50, dark ~59,109,26; the 2027.33 cool
      // green (~61,126,76) read as artificial teal next to it.
      color=mix(vec3(l)*vec3(.57,.56,.53),max(mix(vec3(l),color,.70),0.0)*vec3(.68,.77,.22),grass);
    }
    color=mix(color,color*color*(3.0-2.0*color),.24);  // 2027.33: firmer contrast (was .12)
  }
  // 2027.28 film grade against the "cartoon" look: (1) split toning - shadows a touch cool,
  // highlights a touch warm, like a broadcast camera in daylight; (2) pure, fully saturated
  // colours (kits, seats, boards) pulled 6% towards their luminance; (3) a broadcast-lens
  // vignette, ~7% darker at the frame edges (from the view-space angle, no extra pass).
  {
    float l=dot(color,vec3(.2126,.7152,.0722));
    color*=mix(vec3(.975,.99,1.035),vec3(1.03,1.0,.965),smoothstep(.04,.45,l));
    float sat=max(color.r,max(color.g,color.b))-min(color.r,min(color.g,color.b));
    if(adboard<.5)color=mix(color,vec3(l),.06*smoothstep(.25,.6,sat));
    vec3 v=normalize(frag_position.xyz);
    color*=mix(.93,1.0,smoothstep(.80,.97,-v.z));
  }
  if(evening>.5&&pitchsurface>.5)
    color=ufgNightTurf(color*1.5,frag_world_position,-normalize(frag_position.xyz*mat3(viewMatrix)),
      smoothstep(.20,.42,1.0-max(color.r,color.b)/max(color.g,.001)));
  if(rain>0.0&&pitchsurface>.5)
    color=ufgWetTurf(color,frag_world_position,-normalize(frag_position.xyz*mat3(viewMatrix)),detailLight,
      smoothstep(.12,.30,1.0-max(color.r,color.b)/max(color.g,.001)),ufgTurfMap(frag_world_position.xy));
  color = clamp(color, 0.0, 1.0);
#ifdef UFG_LINEAR_OUTPUT
  // Maximum measured error <0.000970 (under one 8-bit output level).
  vec3 s1=sqrt(color),s2=sqrt(s1),s3=sqrt(s2);
  vec3 srgb=0.662002687*s1+0.684122060*s2-0.323583601*s3-0.022541147*color;
  color=mix(srgb,color*12.92,lessThanEqual(color,vec3(0.0031308)));
#endif
  stdout = vec4(color, base.a);
}
