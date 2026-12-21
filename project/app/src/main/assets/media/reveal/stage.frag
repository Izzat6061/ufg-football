precision highp float;
uniform sampler2D albedo;
uniform float light,mirror;
uniform vec3 eye;
varying vec3 world,n;
varying vec2 tex;
void main(){
 vec4 base=texture2D(albedo,tex);if(base.a<.12)discard;
 vec3 color=pow(base.rgb,vec3(2.2));
 vec3 N=normalize(n),V=normalize(eye-world);
 float key=max(0.,dot(N,normalize(vec3(-2.3,3.5,4.5)-world)));
 float fill=max(0.,dot(N,normalize(vec3(2.,2.,2.)-world)));
 float rim=pow(1.-max(0.,dot(N,V)),3.)*max(0.,dot(N,normalize(vec3(1.,1.,-2.))));
 vec3 lit=color*(.16+key*1.12+fill*.30)+rim*vec3(.16,.36,.48)*.48;
 float spec=pow(max(0.,dot(reflect(-normalize(vec3(-2.,4.,4.)-world),N),V)),32.);
 lit+=spec*.035;lit*=light;
 color=pow(max(vec3(0.),lit/(vec3(1.)+lit*.22)),vec3(1./2.2));
 float alpha=base.a;
 if(mirror>.5){alpha*=.13*exp(world.y*3.5);color*=.65;}
 gl_FragColor=vec4(color,alpha);
}
