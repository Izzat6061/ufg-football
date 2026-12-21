precision highp float;
varying vec2 screen;
uniform vec3 eye;
uniform mat4 inverseVP;
uniform vec4 actors;
float stripe(float d,float aa){return 1.-smoothstep(.055,.055+aa,abs(d));}
void main(){
 vec4 farPoint=inverseVP*vec4(screen,1.,1.);vec3 ray=normalize(farPoint.xyz/farPoint.w-eye);
 vec3 sky=mix(vec3(.59,.73,.78),vec3(.25,.48,.66),clamp(ray.y*1.8,0.,1.));
 if(ray.y>=-.0001){gl_FragColor=vec4(sky,1.);return;}
 float t=-eye.y/ray.y;vec3 p=eye+ray*t;float aa=max(.012,t*.0013);
 vec3 grass=mix(vec3(.095,.30,.14),vec3(.115,.345,.16),step(.5,fract((p.z+52.5)/10.5)));
 grass+=.004*sin(p.x*3.1)*sin(p.z*5.7)*exp(-t*.1);
 float onPitch=step(abs(p.x),34.)*step(abs(p.z),52.5);
 grass=mix(vec3(.08,.26,.12),grass,onPitch);
 float lines=max(stripe(abs(p.x)-34.,aa)*step(abs(p.z),52.6),stripe(abs(p.z)-52.5,aa)*step(abs(p.x),34.1));
 lines=max(lines,stripe(p.z,aa)*step(abs(p.x),34.));
 lines=max(lines,stripe(length(p.xz)-9.15,aa));lines=max(lines,1.-smoothstep(.1,.13,length(p.xz)));
 float end=52.5-abs(p.z);
 lines=max(lines,max(stripe(abs(p.x)-20.16,aa)*step(end,16.5),stripe(end-16.5,aa)*step(abs(p.x),20.16))*step(0.,end));
 lines=max(lines,max(stripe(abs(p.x)-9.16,aa)*step(end,5.5),stripe(end-5.5,aa)*step(abs(p.x),9.16))*step(0.,end));
 lines=max(lines,(1.-smoothstep(.1,.13,length(vec2(p.x,end-11.))))*step(0.,end));
 float arc=stripe(length(vec2(p.x,end-11.))-9.15,aa)*step(16.5,end)*step(end,21.);lines=max(lines,arc);
 grass=mix(grass,vec3(.82,.90,.80),lines);
 float shadow=exp(-dot((p.xz-actors.xy)*vec2(2.8,2.),(p.xz-actors.xy)*vec2(2.8,2.)))*.45;
 shadow+=exp(-dot((p.xz-actors.zw)*8.,(p.xz-actors.zw)*8.))*.35;grass*=1.-shadow;
 float fog=1.-exp(-t*.0035);gl_FragColor=vec4(mix(grass,sky,fog),1.);
}
