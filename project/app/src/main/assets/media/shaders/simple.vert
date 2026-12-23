#version 150
// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.

/* matrix spaces primer :

  http://stackoverflow.com/questions/8207420/desktop-glsl-without-ftransform

    A model matrix transforms an object from object coordinates to world coordinates.
    A view matrix transforms the world coordinates to eye coordinates.
    A projection matrix converts eye coordinates to clip coordinates.

  Based on standard naming conventions, the mvpMatrix is projection * view * model, in that order.
  There is no other matrices that you need to multiply by.

  Projection is your projection matrix (either ortho or perspective),
  view is the camera transform matrix (NOT the modelview), and
  model is the position, scale, and rotation of your object.
*/

#pragma optimize(on)

uniform mat4 modelMatrix;
uniform int crowdinstancecount;
uniform vec3 crowdInstanceColumns[64];
uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
uniform vec2 crowdparams;
// Goal net billow (2026.21.3): material flag, ball position in the net,
// (strength 0..1, start time on the crowdparams.y clock).
uniform float goalnet;
uniform vec3 netimpact;
uniform vec2 netimpactparams;
// 2027.56 the woodwork: 1 for its material; (side, strength, start) of the last knock.
uniform float goalframe;
uniform vec3 frameshake;
uniform float crowdenergy,crowdjoyside;
// highp: the pictures of the supporters hold 16-bit positions; with the default (lowp) precision
// a driver may compute with half floats and the figure collapses.
uniform highp sampler2D map_normal;
uniform float playerskin;
uniform vec3 skinColumns[52];
// 2027.34 planar sun shadow: the "mobile_shadow" variant (a constant 1.0 there) flattens the
// skinned player onto the turf along the sun, so the shadow follows legs, arms and pose.
uniform float planarshadow;
uniform float depthonly;     // 2027.59: 1 in the "mobile_depth" variant (a player's own shadow map)
uniform vec3 shadowcenter;   // the middle of the box round the player, world

in vec4 position;
in vec3 normal;
in vec3 texcoord;
in vec3 tangent;
in vec3 bitangent;

// view space
out vec4 frag_position;
out vec3 frag_normal;
out vec3 frag_texcoord;
out vec3 frag_tangent;
out vec3 frag_bitangent;
out vec3 frag_world_position;
flat out uint frag_crowd_seed;
flat out vec2 frag_crowd_shirt_band;
flat out vec3 frag_crowd_atlas;
flat out vec4 frag_crowd_cells;
flat out vec3 frag_crowd_cloth;
uniform float crowddetailcolumns;
uniform vec3 crowdhomeprimary,crowdhomesecondary,crowdawayprimary,crowdawaysecondary;
out float frag_local_height;
// 2027.6 keeper gloves: x = hand vertex, y = cuff (0) to fingertips (1).
out vec2 frag_glove;
out vec4 frag_bind;  // 2027.59 the place on the clothes: x and z in the bind pose; y: seen from the back? w: depth

// 2027.55 the stands. Everybody is on their feet and looks at the pitch. The fan clubs have their
// own sectors - behind "their" goal and two blocks of the far stand, home on the left (-1), away
// on the right (1) - where everyone wears the shirt of the team and claps, raises the arms and
// hops to one beat; the rest of the ground (0) lives its own life. The same sectors are used by
// the flags (mobile_atmosphere.cpp, FanSector in mobilecrowd.hpp).
int fanSector(vec3 p){
  if(p.z>8.5)return 0;
  if(abs(p.x)>62.0&&abs(p.y)<27.0)return p.x<0.0?-1:1;
  if(p.y>44.0&&abs(p.x)>8.0&&abs(p.x)<34.0)return p.x<0.0?-1:1;
  return 0;
}
float fanRandom(float a,float b){return fract(sin(a*12.9898+b*78.233)*43758.5453);}
// 2027.57.2 a goal: nobody is as quick as his neighbour (energy .81 to .99), and only those whose team
// has scored are happy. crowdjoyside: -1 the home team, 1 the away team, 0 everybody.
float fanMood(uint h){return smoothstep(0.0,1.0,(crowdenergy-.81-.11*float((h>>9)&127u)/127.0)/.07);}
int fanSide(float x){return x*crowdjoyside<0.0?-1:1;}
// 0 stands still, 1 applause, 2 both arms up. slot: number of the time slice of this fan.
// mood: 0 the match goes on, 1 his team has scored, -1 the others have.
int fanPick(float person,int sector,float slot,int mood){
  float r=fanRandom(person,slot),energy=min(crowdenergy,.80);
  if(mood>0)return r<.86?2:1;
  if(mood<0)return r<.80?0:1;
  if(sector!=0){
    float song=mod(slot,3.0);  // clapping, clapping, arms up
    return song<1.5?(r<.80?1:2):(r<.82?2:1);
  }
  if(r>.94-.45*energy*energy)return 2;
  return r<.40-.42*energy?0:1;
}
// x: what he does now, y: what he did before, z: 0..1 how far the change is
vec3 fanAct(uint h,int sector,int mood){
  float person=float((h>>2)&1023u),t=crowdparams.y;
  float len=sector!=0?8.0:4.6+float((h>>3)&7u)*.55;
  float s=(t+(sector!=0?float(sector+1)*3.1+float(h&15u)*.02:float((h>>12)&255u)/255.0*len))/len;
  float slot=floor(s);
  return vec3(float(fanPick(person,sector,slot,mood)),float(fanPick(person,sector,slot-1.0,mood)),
      smoothstep(0.0,.45,(s-slot)*len));
}
// one clap (or one sway with raised arms) per unit
float fanBeat(uint h,int sector,float x){
  if(sector!=0)return crowdparams.y*1.45+float((h>>5)&15u)*.007+abs(x)*.004;
  return crowdparams.y*(1.05+float((h>>17)&7u)*.07)+float((h>>8)&255u)/255.0;
}
vec3 fanShirt(uint h,int sector,float x){
  vec3 primary=x<0.0?crowdhomeprimary:crowdawayprimary,secondary=x<0.0?crowdhomesecondary:crowdawaysecondary;
  uint r=(h>>7)%100u;
  vec3 c;
  if(sector!=0)c=r<86u?primary:secondary;
  else if(r<60u)c=r<38u?primary:secondary;
  else{
    const vec3 plain[8]=vec3[8](vec3(.74),vec3(.030),vec3(.035,.055,.13),vec3(.22),vec3(.52,.44,.33),
        vec3(.16,.23,.36),vec3(.42,.07,.06),vec3(.08,.16,.09));
    c=plain[int((h>>20)&7u)];
  }
  float l=dot(c,vec3(.2126,.7152,.0722));
  c=max(mix(vec3(l),c,.86),vec3(.010));
  return c*(.90+float((h>>25)&7u)*.028);
}
// 2027.57 the second colour of what a fan wears: scarf, sleeves, stripes (mobile.frag, fanDress).
vec3 fanAccent(uint h,int sector,float x){
  vec3 primary=x<0.0?crowdhomeprimary:crowdawayprimary,secondary=x<0.0?crowdhomesecondary:crowdawaysecondary;
  vec3 c=sector!=0&&(h>>7)%100u>=86u?primary:secondary;
  return max(c,vec3(.012));
}
// 2027.57.2 the 3D supporters move like the people who were recorded (tools/crowd/fan_motion.py): a
// skeleton of 15 bones, 100 poses a second, in the picture that used to hold 64 poses of the skin.
// fan clips: begin (written by make_supporters.py)
//    0 watch
//    1 nerves
//    2 applause
//    3 chant
//    4 polite
//    5 overhead
//    6 sway
//    7 up
//    8 up2
//    9 come_on
//   10 fist
//   11 hello
//   12 joy
//   13 joy2
//   14 pole
const int fanClipStart[15]=int[15](0,560,1100,1460,1730,2170,2470,2595,2785,2935,3230,3480,3680,3920,4075);
const int fanClipLength[15]=int[15](560,540,360,270,440,300,125,190,150,295,250,200,240,155,480);
const int fanKindFirst[5]=int[5](0,2,6,12,14);
const int fanKindCount[5]=int[5](2,4,6,2,1);
// fan clips: end
// Which clip: another one from slice to slice; `what`: 0 watch, 1 applaud, 2 arms up, 3 joy.
int fanClip(uint h,int what,float slot){
  uint r=h^uint(int(slot)+4096)*2654435761u;r^=r>>15;r*=2246822519u;r^=r>>13;
  return fanKindFirst[what]+int(r%uint(fanKindCount[what]));
}
// Texel column and row of the two poses a fan is between now, and how far he is on the way to the
// second one: 100 poses a second do not fit into 60 frames without a tremble. Nobody is as quick as
// his neighbour.
float fanPose(int clip,uint h,int sector,out ivec2 one,out ivec2 two){
  float rate=.93+float((h>>18)&15u)*.0095,late=float((h>>4)&255u)/255.0*float(fanClipLength[clip])*.01;
  if(sector!=0&&clip==fanKindFirst[1]+1){rate=1.0;late=float((h>>4)&15u)*.008;}  // the block claps as one
  float at=mod((crowdparams.y*rate+late)*100.0,float(fanClipLength[clip]));
  int i=int(at),a=fanClipStart[clip]+i%fanClipLength[clip],b=fanClipStart[clip]+(i+1)%fanClipLength[clip];
  one=ivec2((a%16)*60,32+a/16);two=ivec2((b%16)*60,32+b/16);
  return fract(at);
}
// Rotation and shift of a bone in a pose: 16 bits a number, high bytes and low bytes.
void fanJoint(ivec2 at,out highp vec4 q,out highp vec3 t){
  highp vec3 a=texelFetch(map_normal,at,0).rgb,b=texelFetch(map_normal,at+ivec2(1,0),0).rgb,
             c=texelFetch(map_normal,at+ivec2(2,0),0).rgb,d=texelFetch(map_normal,at+ivec2(3,0),0).rgb;
  highp vec3 u=(a*.99610895+b*.00389105)*2.0-1.0;
  q=vec4(u,sqrt(max(0.0,1.0-dot(u,u))));
  t=((c*.99610895+d*.00389105)-.5)*8.0;
}
// Adds what a bone does to a point and a normal of the standing body.
void fanBone(ivec2 one,ivec2 two,float way,int bone,float w,vec3 p,vec3 n,inout vec3 outP,inout vec3 outN){
  highp vec4 q,r;highp vec3 t,s;
  fanJoint(one+ivec2(bone*4,0),q,t);
  fanJoint(two+ivec2(bone*4,0),r,s);
  q=normalize(mix(q,dot(q,r)<0.0?-r:r,way));t=mix(t,s,way);
  outP+=w*(p+2.0*cross(q.xyz,cross(q.xyz,p)+q.w*p)+t);
  outN+=w*(n+2.0*cross(q.xyz,cross(q.xyz,n)+q.w*n));
}
void main(void) {
  mat4 worldMatrix=modelMatrix;
  if(crowdparams.x>1.5&&crowdinstancecount>0){
    int k=gl_InstanceID*4;
    worldMatrix=mat4(vec4(crowdInstanceColumns[k],0),vec4(crowdInstanceColumns[k+1],0),
      vec4(crowdInstanceColumns[k+2],0),vec4(crowdInstanceColumns[k+3],1));
  }
  vec4 animatedPosition = position;
  frag_crowd_seed=0u;frag_crowd_shirt_band=vec2(0.0);frag_crowd_atlas=vec3(0.0);
  frag_crowd_cells=vec4(0.0);frag_crowd_cloth=vec3(0.0);
  vec3 animatedNormal = normal;
  frag_glove=vec2(0.0);
  frag_bind=vec4(position.x,normal.y,position.z,position.y);
  vec3 skinX=vec3(1.0,0.0,0.0),skinZ=vec3(0.0,0.0,1.0);
  if(playerskin > 0.5){
    // Albedo-only donor parts carry original weights in otherwise-unused
    // tangent streams. Same affine linear blend as the CPU implementation.
    vec3 p=vec3(0.0),n=vec3(0.0);
    skinX=vec3(0.0);skinZ=vec3(0.0);
    for(int b=0;b<3;b++){
      float w=bitangent[b];
      if(w<=0.0)continue;
      if(w>1.5){
        // Keeper hand: the weight carries 2*(1+q) on top (mobile_skinning.cpp).
        float q=floor(w*.5);
        w-=2.0*q;
        frag_glove=vec2(1.0,(q-1.0)/7.0);
      }
      int j=int(tangent[b]+0.5)*4;
      mat3 r=mat3(skinColumns[j],skinColumns[j+1],skinColumns[j+2]);
      p+=(r*position.xyz+skinColumns[j+3])*w;
      n+=(r*normal)*w;
      skinX+=r[0]*w;skinZ+=r[2]*w;
    }
    animatedPosition=vec4(p,1.0);animatedNormal=normalize(n);
  }
  if (crowdparams.x > 1.5) {
    // The vertex number travels in UV.z: the first rows of the picture hold its bones and weights.
    int index=int(texcoord.z+0.5)-1;
    vec3 at=worldMatrix[3].xyz;
    uint hash=uint(int(floor(at.x*100.0))+32768)^uint(int(floor(at.y*100.0))+32768)*2654435761u;
    hash^=hash>>16;hash*=2146121005u;hash^=hash>>15;hash*=2221713035u;hash^=hash>>16;
    int sector=fanSector(at);
    bool bearer=abs(at.y)<43.0||(abs(at.y-46.0)<.2&&abs(abs(abs(at.x)-14.0)-1.667)<.2);
    int after=fanSide(at.x);
    float mood=fanMood(hash);
    vec3 act=fanAct(hash,sector,0),late=fanAct(hash,sector,after);
    frag_crowd_seed=hash;
    frag_crowd_cloth=fanShirt(hash,at.y<43.0?1:sector,at.x);
    ivec2 own=ivec2((index%512)*2,index/512);
    vec3 bones=texelFetch(map_normal,own,0).rgb*255.0+.5,weights=texelFetch(map_normal,own+ivec2(1,0),0).rgb;
    weights/=max(weights.x+weights.y+weights.z,1e-3);
    float person=float((hash>>2)&1023u),span=sector!=0?8.0:4.6+float((hash>>3)&7u)*.55;
    float slot=floor((crowdparams.y+(sector!=0?float(sector+1)*3.1+float(hash&15u)*.02:float((hash>>12)&255u)/255.0*span))/span);
    vec3 posed=vec3(0.0),turned=vec3(0.0);
    for(int k=0;k<4;k++){  // now, before; the same in the mood after a goal
      vec3 doing=k<2?act:late;
      bool now=(k&1)==0;
      float weight=(now?doing.z:1.0-doing.z)*(k<2?1.0-mood:mood);
      if(bearer)weight=k==0?1.0:0.0;
      if(weight<.001)continue;
      int what=int((now?doing.x:doing.y)+.5);
      if(what==2&&k>1)what=3;
      int clip=bearer?fanKindFirst[4]:fanClip(hash,what,slot-float(k&1));
      if(what==0&&k>1&&!bearer)clip=fanKindFirst[0]+1;  // the others have scored
      ivec2 one,two;
      float way=fanPose(clip,hash,sector,one,two);
      for(int b=0;b<3;b++)
        if(weights[b]>.004)fanBone(one,two,way,int(bones[b]),weight*weights[b],position.xyz,normal,posed,turned);
    }
    animatedNormal=normalize(turned);
    animatedPosition=vec4(posed,1.0);
  }
  mat4 modelViewMatrix = viewMatrix * worldMatrix;
  vec4 worldPosition = worldMatrix * animatedPosition;
  if (crowdparams.x > .5 && crowdparams.x < 1.5) {
    // One card per person, turned to the camera round his own axis. He stands in the middle of his
    // step, in front of his seat, and looks at the pitch: the picture is chosen by the angle he
    // is seen from (front, 40, 80 and 155 degrees; mirrored for the other side).
    vec3 center=worldPosition.xyz;
    vec3 sourceNormal=mat3(worldMatrix)*normal;
    center.xy-=vec2(-sourceNormal.y,sourceNormal.x)*((texcoord.x-.5)*((4.0/6.0)/.5172));
    center.z-=(1.0-texcoord.y)*2.2;
    vec2 seat=center.xy;
    uint hash=uint(int(round(seat.x*10.0))+32768)^uint(int(round(seat.y*10.0))+32768)*2654435761u;
    hash^=hash>>16;hash*=2146121005u;hash^=hash>>15;hash*=2221713035u;hash^=hash>>16;
    int sector=fanSector(center);
    vec2 ahead=sourceNormal.xy*(dot(sourceNormal.xy,seat)>0.0?-1.0:1.0);
    vec2 along=vec2(-ahead.y,ahead.x);
    float r1=float((hash>>4)&63u)/63.0,r2=float((hash>>10)&63u)/63.0;
    center.xy+=-ahead*(.40+.10*(r2-.5))+along*(.12*(r1-.5));
    center.z-=.249;  // the floor of the step
    vec3 eye=-(transpose(mat3(viewMatrix))*viewMatrix[3].xyz);
    vec2 back=normalize(eye.xy-center.xy+vec2(1e-4,0.0)),right=vec2(-back.y,back.x);
    vec2 look=normalize(ahead+.45*normalize(-center.xy)+along*(.30*(r2-.5)));
    float angle=degrees(acos(clamp(dot(look,back),-1.0,1.0)))+8.0*(r1-.5);
    int turn=angle<20.0?0:(angle<60.0?1:(angle<118.0?2:3));
    float mirrored=dot(look,right)<0.0?1.0:0.0;
    vec3 act=fanAct(hash,sector,0);
    float mood=fanMood(hash);
    bool turning=mood>.001&&mood<.999;
    if(mood>.001){
      vec3 late=fanAct(hash,sector,fanSide(center.x));
      act=turning?vec3(late.x,act.x,mood):late;
    }
    float beat=fanBeat(hash,sector,center.x);
    float frame=fract(beat*(act.x>1.5?.8:1.0))*8.0;
    uint kind=(hash>>14)%100u;
    int who=kind<27u?0:(kind<54u?1:(kind<72u?2:(kind<87u?3:4)));
    if(turn==3&&who>2)who-=3;  // the two people taken from a photograph have no back
    vec4 cells=vec4(0.0);
    for(int k=0;k<2;k++){
      bool now=k==0||act.z>.999;
      float what=now?act.x:act.y;
      int block,column=int(turning?fract(beat*(what>1.5?.8:1.0))*8.0:frame);
      if(k==1&&act.z>.999)column=(column+1)%8;
      if(who<3){
        if(what<.5){block=turn*8+6;column=who*2+int((hash>>22)&1u);}
        else block=turn*8+who*2+(what>1.5?1:0);
      }else{
        block=(who-3)*16+(what>1.5?15:7);
        if(what<.5)column=2;
      }
      vec2 cell=vec2(float((block%4)*8+column),float(block/4));
      if(k==0)cells.xy=cell;else cells.zw=cell;
    }
    frag_crowd_cells=cells;
    frag_crowd_cloth=fanShirt(hash,sector,center.x);
    frag_crowd_seed=hash;
    frag_crowd_shirt_band=center.xy;
    // the mix of the two pictures: the next frame of the move, or the old and the new move
    float blend=act.z>.999?fract(frame):1.0-act.z;
    // the first rows of the two blocks have real 3D people (match.cpp)
    // crowddetailcolumns: seats wide + 100 * (rows - 2)
    float seats=mod(crowddetailcolumns,100.0),deep=2.0+floor(crowddetailcolumns/100.0);
    float replaced=seats>.5&&seat.y>44.0&&seat.y<44.4+deep*.8&&abs(abs(seat.x)-14.0)<seats*.3334?1.0:0.0;
    frag_crowd_atlas=vec3(blend,mirrored,replaced);
    float tall=.93+.12*r1,bob=.006*sin(crowdparams.y*1.3+r2*40.0);
    if(act.x>1.5)bob+=abs(sin(beat*3.14159265))*(mood>.001?.15:(sector!=0?.05:.02))*act.z;
    float sway=.018*sin(crowdparams.y*(.7+.3*r1)+r2*40.0)*(1.0-texcoord.y);
    worldPosition.xy=center.xy+right*((texcoord.x-.5)*1.2*tall+sway);
    worldPosition.z=center.z-.04+bob+(1.0-texcoord.y)*2.4*tall;
  }
  if(goalnet>.5){
    // 2027.56: the goal line is at 55 m (it said 52.5, the whole net moved off its posts).
    float behind=abs(worldPosition.x)-55.05;
    float anchor=smoothstep(0.02,0.50,behind);
    if(anchor>0.001){
      // Always-alive subtle stadium breeze rippling the loose braided netting.
      float tNet=crowdparams.y;
      float sideMask=smoothstep(2.6,3.6,abs(worldPosition.y));
      float roofMask=smoothstep(1.85,2.40,worldPosition.z);
      float breeze=sin(tNet*1.65+worldPosition.y*1.4+worldPosition.z*1.9)
                  +0.45*cos(tNet*2.8-worldPosition.y*2.3+worldPosition.x*0.9);
      worldPosition.x+=sign(worldPosition.x)*0.028*breeze*anchor;
      worldPosition.y+=0.016*breeze*anchor*sideMask*sign(worldPosition.y);
      worldPosition.z+=0.014*cos(tNet*1.9+worldPosition.y*2.1)*anchor*roofMask;

      // Elastic pocket bulge + traveling radial shockwave when the ball hits the net.
      if(netimpactparams.x>0.0){
        float age=tNet-netimpactparams.y;
        if(age>=0.0&&age<4.8&&worldPosition.x*netimpact.x>0.0){
          vec2 deltaYZ=worldPosition.yz-netimpact.yz;
          float d2=dot(deltaYZ,deltaYZ);
          float dist=sqrt(d2+0.001);
          float pocket=exp(-d2/1.45);
          float ringEnv=exp(-d2/5.6);
          // Deep initial punch + outward traveling wave ring + damped elastic whip-back.
          float mainWave=exp(-age*1.85)*(0.66*cos(age*14.5-dist*2.8)+0.34);
          float tremor=exp(-age*3.2)*0.18*sin(age*26.0-dist*5.2)*ringEnv;
          float rest=clamp(abs(netimpact.x)-55.3,0.0,1.6)*0.26*netimpactparams.x*exp(-d2/0.55)*(1.0-smoothstep(1.2,4.6,age));
          float push=(netimpactparams.x*(0.62*mainWave*pocket+0.24*mainWave*ringEnv+tremor)+rest)*anchor;
          worldPosition.x+=sign(worldPosition.x)*push;
          // Side netting whips outward laterally; roof net lifts/billows vertically.
          worldPosition.y+=sideMask*sign(worldPosition.y)*push*0.58;
          worldPosition.z+=roofMask*push*0.42-0.22*push*pocket;
        }
      }
    }
  }
  if(goalframe>.5&&frameshake.y>0.0&&worldPosition.x*frameshake.x>54.0&&worldPosition.x*frameshake.x<58.5
     &&abs(worldPosition.y)<4.0&&worldPosition.z<2.8){
    // 2027.56 the posts stand in the ground, the bar rings: 9 Hz, gone in a second.
    float age=crowdparams.y-frameshake.z;
    if(age>=0.0&&age<1.6){
      float ring=frameshake.y*exp(-age*3.1)*worldPosition.z/2.5;
      worldPosition.x+=frameshake.x*ring*.085*sin(age*57.0);
      worldPosition.y+=ring*.030*sin(age*71.0+.6);
      worldPosition.z+=ring*.022*sin(age*83.0)*(1.0-abs(worldPosition.y)/4.2);
    }
  }
  if(planarshadow>.5){
    // Same sun as mobile.frag (UFG_SUN): ~47 degrees high, from behind the far left stand.
    const vec3 sun=vec3(-.5505,.4004,.7307);
    float h=max(worldPosition.z,0.0);
    worldPosition.xy-=sun.xy/sun.z*h;
    worldPosition.z=.016;
  }
  frag_position = viewMatrix * worldPosition;

  mat3 normalMatrix = mat3(worldMatrix);
	frag_normal = normalMatrix * animatedNormal;
	frag_tangent = normalMatrix * tangent;
	frag_bitangent = normalMatrix * bitangent;
  if(playerskin>.5){  // across and up the clothes, as they hang now
    frag_tangent=normalMatrix*skinX;frag_bitangent=normalMatrix*skinZ;
  }
  frag_texcoord = texcoord;
  if(crowdparams.x>.5){
    // no normal map on people: these two carry the place on the body (standing) and the accent
    vec3 at=worldMatrix[3].xyz;
    bool near=crowdparams.x>1.5;
    frag_tangent=near?position.xyz:vec3(0.0);
    frag_bitangent=near?fanAccent(frag_crowd_seed,at.y<43.0?1:fanSector(at),at.x)
                       :fanAccent(frag_crowd_seed,fanSector(vec3(frag_crowd_shirt_band,worldPosition.z)),frag_crowd_shirt_band.x);
  }
  frag_world_position = worldPosition.xyz;
  frag_local_height=animatedPosition.z;

  gl_Position = projectionMatrix * frag_position;
  if(depthonly>.5){  // seen from the sun, one box of 2.7 m a player (mobile.frag, ufgSelfShadow)
    vec3 at=(worldPosition.xyz-shadowcenter)/1.35;
    gl_Position=vec4(dot(at,vec3(-.58822,-.80873,0.0)),dot(at,vec3(.59094,-.42981,.68073)),
                     -dot(at,vec3(-.5505,.4004,.7307)),1.0);
  }
}
