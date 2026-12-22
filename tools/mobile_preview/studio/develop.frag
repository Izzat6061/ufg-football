// The finished frame: bloom, the shoulder of the film, the grade, the grain.
in vec2 uv;
out vec4 colour;
uniform sampler2D map_sum,map_bloom,map_lamps;
uniform vec2 size;
uniform float seconds,frame;
float hash(vec3 p){p=fract(p*.1031);p+=dot(p,p.zyx+31.32);return fract((p.x+p.y)*p.z);}
vec3 film(vec3 x){return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.0,1.0);}
vec3 frameAt(vec2 p){vec4 c=texture(map_sum,p);return c.rgb/max(c.a,1e-5);}
void main(){
  vec2 q=uv*2.0-1.0;
  float edge=dot(q*vec2(1.0,.42),q*vec2(1.0,.42));
  vec2 split=q*edge*.00055;                               // the glass splits colours at the edges
  vec3 c=vec3(frameAt(uv+split).r,frameAt(uv).g,frameAt(uv-split).b);
  {
    vec2 e=1.0/size;
    vec3 round_=(frameAt(uv+vec2(e.x,0.0))+frameAt(uv-vec2(e.x,0.0))+frameAt(uv+vec2(0.0,e.y))+frameAt(uv-vec2(0.0,e.y)))*.25;
    vec3 lift=(c-round_)*.55;
    c=max(c+clamp(lift,-.10-.0*c,vec3(.10)),c*.6);
  }
  c+=texture(map_bloom,uv).rgb*.038;
  // lamps draw a thin line through the lens
  vec3 line=vec3(0.0);
  for(int i=-12;i<=12;i++){
    float x=float(i)/12.0;
    line+=max(texture(map_lamps,uv+vec2(x*.16,0.0)).rgb-1.6,0.0)*exp(-x*x*3.2);
  }
  c+=line/25.0*vec3(.30,.50,1.0)*.16;
  c*=mix(1.0,.70,smoothstep(.22,1.35,edge+q.y*q.y*.28));
  c=film(c*.74);
  // the grade: cool and deep shadows, warm lights, skin and grass keep their colour
  float l=dot(c,vec3(.2126,.7152,.0722));
  c=mix(vec3(l),c,1.10);
  c*=mix(vec3(.90,.98,1.12),vec3(1.045,1.0,.945),smoothstep(.015,.40,l));
  c=pow(max(c,0.0),vec3(1.0/2.2));
  c=mix(c,c*c*(3.0-2.0*c),.34);
  float g=hash(vec3(gl_FragCoord.xy,mod(frame,97.0)))+hash(vec3(gl_FragCoord.yx+31.0,mod(frame,89.0)))-1.0;
  c+=g*.011*(1.0-.6*l);
  colour=vec4(clamp(c,0.0,1.0),1.0);
}
