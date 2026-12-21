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
uniform float crowdenergy;
uniform sampler2D map_normal;
uniform float playerskin;
uniform vec3 skinColumns[52];
// 2027.34 planar sun shadow: the "mobile_shadow" variant (a constant 1.0 there) flattens the
// skinned player onto the turf along the sun, so the shadow follows legs, arms and pose.
uniform float planarshadow;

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
uniform float crowddetailcolumns;
out float frag_local_height;
// 2027.6 keeper gloves: x = hand vertex, y = cuff (0) to fingertips (1).
out vec2 frag_glove;

void main(void) {
  mat4 worldMatrix=modelMatrix;
  if(crowdparams.x>1.5&&crowdinstancecount>0){
    int k=gl_InstanceID*4;
    worldMatrix=mat4(vec4(crowdInstanceColumns[k],0),vec4(crowdInstanceColumns[k+1],0),
      vec4(crowdInstanceColumns[k+2],0),vec4(crowdInstanceColumns[k+3],1));
  }
  vec4 animatedPosition = position;
  frag_crowd_seed=0u;frag_crowd_shirt_band=vec2(0.0);frag_crowd_atlas=vec3(0.0);
  vec3 animatedNormal = normal;
  frag_glove=vec2(0.0);
  if(playerskin > 0.5){
    // Albedo-only donor parts carry original weights in otherwise-unused
    // tangent streams. Same affine linear blend as the CPU implementation.
    vec3 p=vec3(0.0),n=vec3(0.0);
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
    }
    animatedPosition=vec4(p,1.0);animatedNormal=normalize(n);
  }
  if (crowdparams.x > 1.5) {
    // Donor Lewis VAT resampled to 64 poses and spatially reduced to 22452
    // shared vertices. Index travels in the existing third UV component.
    int index = int(texcoord.z + 0.5) - 1;
    uint hash=uint(int(floor(worldMatrix[3].x*100.0))+32768)^uint(int(floor(worldMatrix[3].y*100.0))+32768)*2654435761u;
    hash^=hash>>16;hash*=2146121005u;hash^=hash>>15;hash*=2221713035u;hash^=hash>>16;
    float seed=float((hash>>8)&65535u)/65535.0;
    float clip=(hash&8u)==0u?0.0:2.0;
    if(crowdenergy>0.5&&hash%5u!=0u)clip+=1.0;
    frag_crowd_seed=hash;
    frag_crowd_shirt_band=clip<1.5?vec2(0.42,1.02):vec2(0.88,1.52);
    float duration = clip < 0.5 ? 4.333333 : (clip > 2.5 ? 2.916667 : 1.25);
    float frame=mod((crowdparams.y*(0.78+float(hash&7u)*0.045)+seed*duration)/duration*16.0,16.0);
    int rows = textureSize(map_normal, 0).y / 64;
    int a = int(clip) * 16 + int(floor(frame));
    int b = int(clip) * 16 + (int(floor(frame)) + 1) % 16;
    vec3 pa = texelFetch(map_normal, ivec2(index % 1024, a * rows + index / 1024), 0).rgb;
    vec3 pb = texelFetch(map_normal, ivec2(index % 1024, b * rows + index / 1024), 0).rgb;
    vec3 posed = vec3(-0.5687944, -0.006990298, -0.32418105) + mix(pa, pb, fract(frame)) * vec3(1.0522664, 2.0074198, 0.99607646);
    animatedPosition = vec4(posed.x, -posed.z, posed.y, 1.0);
  }
  mat4 modelViewMatrix = viewMatrix * worldMatrix;
  vec4 worldPosition = worldMatrix * animatedPosition;
  if (crowdparams.x > .5 && crowdparams.x < 1.5) {
    // Each whole person has its own card. Rotate around its seat, not the
    // centre of a 12m row: end stands retain silhouettes from every angle.
    const float portraitWidth = (4.0/6.0)/.5172;
    vec3 sourceNormal = mat3(worldMatrix) * normal;
    vec2 sourceRight = vec2(-sourceNormal.y, sourceNormal.x);
    vec3 center = worldPosition.xyz;
    center.xy -= sourceRight * ((texcoord.x-.5)*portraitWidth);
    center.z -= (1.0-texcoord.y)*2.2;
    vec2 cameraRight = vec2(viewMatrix[0][0], viewMatrix[1][0]);
    cameraRight /= max(length(cameraRight), .001);
    worldPosition.xy = center.xy + cameraRight*((texcoord.x-.5)*portraitWidth);
    uint row = uint(int(round(center.x*10.0))+32768) ^
        uint(int(round(center.y*10.0))+32768)*2654435761u;
    row ^= row>>16; row*=2146121005u; row^=row>>15;
    frag_crowd_seed=row;
    // Constant over the entire portrait, independent of viewing derivatives.
    frag_crowd_shirt_band = vec2(center.x, center.y);
    // Entirely constant over a portrait: calculate once at its vertices,
    // instead of repeating hashes, floor/mod and slot selection at each pixel.
    bool detailRow=abs(center.y-44.8)<.05||abs(center.y-45.6)<.05;
    float column=(abs(center.x)-19.0)/(4.0/3.0)+(crowddetailcolumns-1.0)*.5;
    float nearest=floor(column+.5);
    float replaced=crowddetailcolumns>.5&&detailRow&&nearest>=0.0&&nearest<crowddetailcolumns&&abs(column-nearest)<.12?1.0:0.0;
    int seatRow=int(round((abs(center.x)>60.0?center.x:center.y)*1.25));
    uint rowSeed=uint(seatRow+8192)*747796405u;rowSeed^=rowSeed>>16;
    int step=(rowSeed&1u)==0u?1:2;
    int id=int(round(texcoord.z));
    float variant=float(((id*step+int(rowSeed%3u))%3+3)%3);
    if(crowddetailcolumns>.5&&detailRow&&abs(abs(center.x)-19.0)<2.8)variant=1.0;
    float phase=float((row>>8)&255u)*.03125,speed=.82+float((row>>17)&7u)*.045;
    float frame=mod(floor(crowdparams.y*5.2*speed+phase),8.0);
    // 2026.21: everyone sits by default (row 0 seated, row 1 seated clapping,
    // re-rolled every 6 s per fan); fans stand up (row 2) as excitement passes
    // their personal threshold and raise their arms (row 3) on goals.
    float segment=floor(crowdparams.y/6.0+float((row>>12)&15u));
    float clapRoll=fract(sin(segment*12.9898+float(row&1023u)*.731)*43758.5453);
    // 2026.21.5: more fans clap at any time (40%), fans stand up earlier, and every card
    // moves as a whole: seated fans sway, clappers bounce, standing fans step, and on goals
    // they jump. The 8-frame atlas alone was invisible from the broadcast distance.
    float action=clapRoll<.72?1.0:0.0;
    float standAt=.18+.55*float((row>>4)&255u)/255.0;
    if(crowdenergy>standAt)action=1.0;
    if(crowdenergy>.88&&row%4u!=0u)action=2.0;
    frag_crowd_atlas=vec3((variant*8.0+frame)*170.0+2.0,action,replaced);
    float t=crowdparams.y*speed,bob;
    // Natural grounded applause & sway instead of robotic whole-card jumping.
    if(action>2.5)bob=abs(sin(t*3.6+phase*6.28))*.065;
    else if(action>1.5)bob=abs(sin(t*2.4+phase*6.28))*.024;
    else if(action>.5)bob=sin(t*3.2+phase*6.28)*.012;
    else bob=sin(t*.85+phase*6.28)*.007;
    worldPosition.z+=bob;
    worldPosition.xy+=cameraRight*(sin(t*.55+phase*4.1)*.018*texcoord.y);
  }
  if(goalnet>.5){
    float behind=abs(worldPosition.x)-52.5;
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
          float rest=clamp(abs(netimpact.x)-52.5,0.0,1.6)*0.42*exp(-d2/0.55);
          float push=(netimpactparams.x*(1.05*mainWave*pocket+0.32*mainWave*ringEnv+tremor)+rest)*anchor;
          worldPosition.x+=sign(worldPosition.x)*push;
          // Side netting whips outward laterally; roof net lifts/billows vertically.
          worldPosition.y+=sideMask*sign(worldPosition.y)*push*0.58;
          worldPosition.z+=roofMask*push*0.42-0.22*push*pocket;
        }
      }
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
  // R*S*n is incorrect for non-uniform hero proportions. The known diagonal
  // S lets us use R*S*(n/S^2), exactly the inverse transpose, without an inverse.
  if(playerskin>.5) animatedNormal/=vec3(1.13*1.13,1.13*1.13,1.20*1.20);
	frag_normal = normalMatrix * animatedNormal;
	frag_tangent = normalMatrix * tangent;
	frag_bitangent = normalMatrix * bitangent;
  frag_texcoord = texcoord;
  frag_world_position = worldPosition.xyz;
  frag_local_height=animatedPosition.z;

  gl_Position = projectionMatrix * frag_position;
}
