#version 150
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
uniform sampler2D map_albedo;
uniform sampler2D map_normal;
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
uniform mat4 viewMatrix;
uniform sampler2D map_pitchdetail;
// x: reciprocal source-photo linear luminance, y: 80x physical-field tiling.
// Zero x keeps the tested base path if detail upload is unavailable.
uniform vec2 pitchdetailparams;
uniform float crowddetailcolumns;
uniform vec3 crowdhomeprimary,crowdhomesecondary,crowdawayprimary,crowdawaysecondary;
in vec4 frag_position;
in vec3 frag_normal;
in vec3 frag_texcoord;
in vec3 frag_tangent;
in vec3 frag_bitangent;
in vec3 frag_world_position;
flat in uint frag_crowd_seed;
flat in vec2 frag_crowd_shirt_band;
in float frag_local_height;
out vec4 stdout;
int supporterVariant(int id,int row){
  uint rowSeed=uint(row+8192)*747796405u;rowSeed^=rowSeed>>16;
  int step=(rowSeed&1u)==0u?1:2;
  return ((id*step+int(rowSeed%3u))%3+3)%3;
}
vec3 supporterCloth(vec3 original,float mask,float worldX,uint seed){
  // Warm skin/hair is never club-tinted; preserve the source face/hand pixels.
  bool skin=original.r>original.g*1.07&&original.r>original.b*1.15;
  float luma=dot(original,vec3(0.2126,0.7152,0.0722));
  float cloth=mask*(skin?0.0:1.0)*smoothstep(0.018,0.045,luma)*(1.0-smoothstep(0.88,1.0,luma));
  vec3 primary=worldX<0.0?crowdhomeprimary:crowdawayprimary;
  vec3 secondary=worldX<0.0?crowdhomesecondary:crowdawaysecondary;
  vec3 team=(seed%5u==0u)?secondary:primary;
  // Four of ten stable person seeds wear club colours, not the whole stand.
  if(seed%10u>=4u)return original;
  float teamLuma=dot(team,vec3(.2126,.7152,.0722));
  team=mix(vec3(teamLuma),team,.84);
  float fabric=(0.58+0.42*clamp(luma/0.55,0.0,1.0))*(0.82+float((seed>>20)&7u)*0.025);
  return mix(original,max(team,vec3(0.012))*fabric,cloth*0.92);
}
void main() {
  vec2 sampleUV = frag_texcoord.st;
  vec4 base;
  if (crowdparams.x > 0.5 && crowdparams.x < 1.5) {
    // Native 3D supporters replace these two front-row slots, not overlay
    // another billboard person. Other rows retain their low-cost atlas.
    bool detailRow = abs(frag_world_position.y - 44.8) < 0.05 ||
                     abs(frag_world_position.y - 45.6) < 0.05;
    // Mask whole seats, never a world-space vertical slice through a body.
    float seat=frag_texcoord.x*6.0;
    vec2 panelGradient=abs(dFdx(frag_world_position.xy))+abs(dFdy(frag_world_position.xy));
    float row=floor((panelGradient.x>panelGradient.y?frag_world_position.y:frag_world_position.x)*1.25);
    vec4 composite=vec4(0.0);
    // Three overlapping portrait footprints keep raised arms intact at seat
    // boundaries, while each complete person retains one deterministic pose.
    for(int offset=-1;offset<=1;offset++){
      float id=floor(seat)+float(offset);
      float portraitU=(seat-id-0.5)*0.5172+0.5;
      if(portraitU<0.0||portraitU>1.0)continue;
      float seatWorldX=frag_world_position.x+((id+0.5)/6.0-frag_texcoord.x)*4.0;
      float detailColumn=(abs(seatWorldX)-19.0)/(4.0/3.0)+(crowddetailcolumns-1.0)*0.5;
      float nearestColumn=floor(detailColumn+0.5);
      bool nativeSeat=nearestColumn>=0.0&&nearestColumn<crowddetailcolumns&&abs(detailColumn-nearestColumn)<0.12;
      if(crowddetailcolumns>0.5&&detailRow&&nativeSeat)continue;
      uint seed=uint(int(id)+32768)^uint(int(row)+8192)*2654435761u;
      seed^=seed>>16;seed*=2146121005u;seed^=seed>>15;seed*=2221713035u;seed^=seed>>16;
      // Three-person cyclic permutations per row: horizontal neighbours can
      // never be the same donor, while rows use a stable randomized rotation.
      float variant=float(supporterVariant(int(id),int(row)));
      // Interleave the donor's textured Ch41 woman between detailed Lewis
      // meshes in portrait rows, rather than four adjacent identical men.
      if(crowddetailcolumns>0.5&&detailRow&&abs(abs(seatWorldX)-19.0)<2.8&&!nativeSeat)variant=1.0;
      float phase=float((seed>>8)&255u)*0.03125;
      float speed=0.82+float((seed>>17)&7u)*0.045;
      float frame=mod(floor(crowdparams.y*5.2*speed+phase),8.0);
      float action=(seed&8u)==0u?0.0:2.0;
      if(crowdenergy>0.5&&seed%5u!=0u)action+=1.0;
      vec2 uv=vec2(((variant*8.0+frame)*170.0+2.0+portraitU*165.0)/4096.0,
        (action+clamp(fract(frag_texcoord.y),0.5/256.0,1.0-0.5/256.0))/4.0);
      vec4 person=texture2D(map_albedo,uv);
      float portraitV=clamp(fract(frag_texcoord.y),0.0,1.0);
      float shirtTop=action<1.5?0.38:0.20;
      float shirtBottom=action<1.5?0.68:0.59;
      float shirt=smoothstep(shirtTop,shirtTop+0.035,portraitV)*(1.0-smoothstep(shirtBottom-0.035,shirtBottom,portraitV));
      person.rgb=supporterCloth(person.rgb,shirt,seatWorldX,seed);
      composite.rgb=person.rgb*person.a+composite.rgb*(1.0-person.a);
      composite.a=person.a+composite.a*(1.0-person.a);
    }
    base=vec4(composite.rgb/max(composite.a,0.0001),composite.a);
  }else base=texture(map_albedo,sampleUV,playerskin>0.5?-0.4:0.0);
  if(crowdparams.x>1.5){
    // The detailed donor wears a neutral grey shirt. The luminance/skin guard
    // leaves its dark hair, eyes and warm skin untouched, with no extra map.
    float shirt=smoothstep(frag_crowd_shirt_band.x,frag_crowd_shirt_band.x+0.06,frag_local_height)*
      (1.0-smoothstep(frag_crowd_shirt_band.y-0.06,frag_crowd_shirt_band.y,frag_local_height));
    base.rgb=supporterCloth(base.rgb,shirt,frag_world_position.x,frag_crowd_seed);
  }
  if (base.a < 0.12) discard;
  bool concrete=frag_texcoord.z < -100.0 && crowdparams.x<.5 && pitchsurface<.5;
  if(concrete)base.rgb*=.62; // -38% linear diffuse on tagged concrete only.
  float turfMask=0.0,detailHeight=1.0,detailFade=0.0,detailLight=1.0;
  if(pitchsurface>0.5&&pitchdetailparams.x>0.0){
    float low=min(base.r,min(base.g,base.b)),chroma=max(base.r,max(base.g,base.b))-low;
    float chalk=smoothstep(0.25,0.50,low)*(1.0-smoothstep(0.03,0.08,chroma));
    turfMask=(1.0-chalk)*smoothstep(0.001,0.012,base.g-max(base.r,base.b));
    vec2 detailUV=frag_world_position.xy/vec2(105.0,68.0)*pitchdetailparams.y;
    vec3 photo=texture(map_pitchdetail,detailUV).rgb;
    detailHeight=clamp(dot(photo,vec3(.2126,.7152,.0722))*pitchdetailparams.x,0.0,2.0);
    float footprint=max(fwidth(detailUV).x,fwidth(detailUV).y);
    detailFade=1.0-smoothstep(.055,.16,footprint);
    detailLight=1.0+0.14*(detailHeight-1.0)*detailFade*turfMask;
    // Photo colour grading only; never mix in an invented green RGB swatch.
    float luma=dot(base.rgb,vec3(.2126,.7152,.0722));
    vec3 graded=max((vec3(luma)+(base.rgb-vec3(luma))*1.06)*vec3(.985,1.012,1.035),vec3(0.0));
    base.rgb=mix(base.rgb,graded,turfMask);
    // Contrast the existing achromatic chalk mask, with a pixel-footprint AA
    // transition. No new or displaced field lines / extra line geometry.
    float aa=max(fwidth(low),.025);
    float line=smoothstep(.22-aa,.22+aa,low)*(1.0-smoothstep(.03,.08,chroma));
    base.rgb=mix(base.rgb,vec3(max(low,.65)),line*.35);
  }
  vec3 normal = normalize(frag_normal);
  if (crowdparams.x > 1.5) {
    normal = normalize(cross(dFdx(frag_world_position), dFdy(frag_world_position)));
    if (!gl_FrontFacing) normal = -normal;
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
    // 2 mm relief is expressed in world metres and fades before aliasing.
    vec2 dx=dFdx(frag_world_position.xy),dy=dFdy(frag_world_position.xy);
    float determinant=dx.x*dy.y-dx.y*dy.x;
    vec2 slope=vec2(dFdx(detailHeight)*dy.y-dFdy(detailHeight)*dx.y,
                   dFdy(detailHeight)*dx.x-dFdx(detailHeight)*dy.x)/max(abs(determinant),.000001)*sign(determinant);
    normal=normalize(normal+vec3(clamp(-slope*.002,vec2(-.09),vec2(.09))*detailFade*turfMask,0.0));
  }
  // Raise the shaded-side fill slightly while keeping sunlit whites at 1.0.
  float light = 0.76 + 0.24 * max(dot(normal, normalize(vec3(-0.35, 0.25, 0.9))), 0.0);
  // Original face/cloth normals and albedo, no whitening or painted details.
  if(playerskin>0.5)light=0.60+0.40*max(dot(normal,normalize(vec3(-0.35,0.25,0.9))),0.0);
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
  if(pitchsurface>0.5){
    // Neutral directional response of 5.5 m mower lanes, not painted stripes
    // or an RGB overlay. Soft borders avoid a tiled/carpet appearance.
    float lane=(frag_world_position.x+52.5)/5.5;
    float phase=fract(lane);
    float edge=smoothstep(0.0,0.08,min(phase,1.0-phase));
    float direction=mod(floor(lane),2.0)<1.0?1.0:-1.0;
    float smallest=min(base.r,min(base.g,base.b));
    float chroma=max(base.r,max(base.g,base.b))-smallest;
    float chalk=smoothstep(0.25,0.50,smallest)*(1.0-smoothstep(0.03,0.08,chroma));
    float mowing=pitchdetailparams.x>0.0?.1652:.14; // +18% contrast over V17.
    light*=1.0+mowing*direction*edge*(1.0-chalk);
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
  vec3 color = base.rgb * (light + emission) + vec3(spec * gloss * facing8);
  if(playerskin>.5){
    vec3 viewDirection=-frag_position.xyz/max(length(frag_position.xyz),.001);
    vec3 viewNormal=normalize(mat3(viewMatrix)*normal);
    float rim=1.0-max(dot(viewNormal,viewDirection),0.0);rim*=rim;rim*=rim;
    color+=base.rgb*.055*rim*max(normal.z*.5+.5,0.0);
  }
  if(concrete||crowdparams.x>.5){
    // Local stadium treatment, not a full-screen grade over players / pitch.
    float topFill=max(normal.z,0.0)*.045;
    color*=vec3(1.0+topFill,1.0+topFill*.63,1.0+topFill*.23);
    // Bounded filmic shoulder; keeps dark concrete dark and highlights soft.
    color=color*(1.0+.12*color)/(1.0+.24*color);
    float rows=smoothstep(45.0,76.0,abs(frag_world_position.y));
    color=mix(color,vec3(.24,.235,.22),rows*.035);
  }
  // The near pitch should retain its native albedo, without a blue fog overlay.
  // Distant stadium materials keep their existing atmospheric depth.
  float fog = clamp(length(frag_position.xyz) * 0.00065, 0.0, 0.16);
  if (pitchsurface > 0.5 || playerskin > 0.5) fog = 0.0;
  color = mix(color, vec3(0.30, 0.39, 0.46), fog);
  color = clamp(color, 0.0, 1.0);
#ifdef UFG_LINEAR_OUTPUT
  color = mix(1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055,
              color * 12.92, lessThanEqual(color, vec3(0.0031308)));
#endif
  stdout = vec4(color, base.a);
}
