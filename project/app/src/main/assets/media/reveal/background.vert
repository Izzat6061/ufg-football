attribute vec2 position;
varying vec2 screen;
void main(){screen=position;gl_Position=vec4(position,.999,1.);}
