precision highp float;
varying vec2 screen;
uniform vec3 eye;
uniform mat4 inverseVP;
uniform float clock,light,distanceZ;
float line(float x,float width){return exp(-x*x/width);}
void main(){
 vec4 farPoint=inverseVP*vec4(screen,1.,1.);vec3 ray=normalize(farPoint.xyz/farPoint.w-eye);
 vec3 color=mix(vec3(.001,.002,.006),vec3(.0015,.0035,.006),smoothstep(-.7,.5,screen.y));
 // Architectural side lights, central overhead haze and restrained particles.
 float haze=exp(-pow(screen.x*1.7,2.)-pow((screen.y-.25)*1.9,2.));
 color+=vec3(.003,.005,.009)*haze*light;
 float shafts=line(abs(screen.x)-(.52+.12*screen.y),.00004)*smoothstep(-.3,.8,screen.y);
 color+=shafts*vec3(.11,.14,.16)*light;
 if(ray.y<-.005){
  float t=-eye.y/ray.y;vec3 p=eye+ray*t;
  float radial=length(vec2(p.x,p.z-distanceZ));
  float pool=exp(-radial*radial*.30)*light;
  float ring=line(length(vec2(p.x*.83,p.z)) -1.45,.0003);
  float inner=line(length(vec2(p.x*.83,p.z))-1.39,.00012);
  float shadow=1.-.85*exp(-pow(p.x/.34,2.)-pow((p.z-distanceZ)/.38,2.));
  float grain=sin(p.x*210.)*sin(p.z*190.)*.001;
  vec3 floorColor=(vec3(.002,.003,.005)+pool*vec3(.012,.017,.024))*shadow;
  floorColor+=(ring*.20+inner*.04)*vec3(.62,.43,.20)*light;
  floorColor+=grain*pool;
  color=mix(color,floorColor,exp(-t*.035));
 }
 float vignette=1.-.38*pow(length(screen*.75),1.5);color*=vignette;
 gl_FragColor=vec4(pow(max(color,vec3(0.)),vec3(1./2.2)),1.);
}
