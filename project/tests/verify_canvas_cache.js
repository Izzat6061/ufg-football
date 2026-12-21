// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Execute the exact production draw/destroy functions with a counted GL fixture.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),out=path.join(root,'project/verification/host');
const source=fs.readFileSync(path.join(root,'project/jni/mobile_canvas.cpp'),'utf8');
function method(signature){const a=source.indexOf(signature);if(a<0)throw Error(signature);let depth=0,start=source.indexOf('{',a);for(let p=start;p<source.length;p++){if(source[p]==='{')depth++;if(source[p]==='}'&&!--depth)return source.slice(a,p+1);}throw Error('Unclosed method');}
const draw=method('void DrawControlCanvas('),destroy=method('void DestroyControlCanvas(');
if(/glGet|glIsEnabled/.test(draw))throw Error('Draw contains a state query');
const fixture=String.raw`
#undef NDEBUG
#include "mobile_canvas.hpp"
#include <array>
#include <atomic>
#include <map>
#include <cassert>
#include <cstdio>
using GLuint=unsigned;using GLint=int;
enum {GL_TEXTURE0=100,GL_TEXTURE_2D,GL_ARRAY_BUFFER,GL_STREAM_DRAW,GL_FRAMEBUFFER,GL_DEPTH_TEST,GL_SCISSOR_TEST,GL_CULL_FACE,GL_BLEND,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_FLOAT,GL_FALSE,GL_TRIANGLES,GL_UNPACK_ALIGNMENT,GL_UNPACK_ROW_LENGTH,GL_TRUE,GL_LESS};
int uploads=0,allocations=0,draws=0,active=0,bound=0,buffer=0,currentVao=0,currentProgram=0,framebuffer=0,alignment=0,row=0,depthMask=0,depthFunc=0;
std::map<int,bool> enabled;std::vector<float> gpu;
void glActiveTexture(int x){active=x;}void glBindTexture(int,int x){bound=x;}void glBindBuffer(int,int x){buffer=x;}
void glBufferData(int,size_t,const void*,int){allocations++;}void glBufferSubData(int,int,size_t size,const void* p){uploads++;gpu.assign((float*)p,(float*)p+size/sizeof(float));}
void glBindFramebuffer(int,int x){framebuffer=x;}void glViewport(int,int,int,int){}
void glDisable(int x){enabled[x]=false;}void glEnable(int x){enabled[x]=true;}void glBlendFunc(int,int){}
void glUseProgram(int x){currentProgram=x;}void glUniform2f(int,float,float){}void glBindVertexArray(int x){currentVao=x;}
void glEnableVertexAttribArray(int){}void glVertexAttribPointer(int,int,int,int,int,const void*){}
void glUniform1i(int,int){}void glDrawArrays(int,int,int){assert(currentProgram&&currentVao&&buffer);draws++;}
void glPixelStorei(int key,int value){(key==GL_UNPACK_ALIGNMENT?alignment:row)=value;}
void glDepthMask(int x){depthMask=x;}void glDepthFunc(int x){depthFunc=x;}
void glDeleteTextures(int,const GLuint*){}void glDeleteBuffers(int,const GLuint*){}void glDeleteVertexArrays(int,const GLuint*){}void glDeleteProgram(int){}
namespace ufg {
std::atomic<bool> mobilePlaying{true};std::atomic<int> worldFrames{3};
GLuint program=1,vbo=2,vao=3,atlas=4;GLint viewportUniform=5,textureUniform=6;
struct Label{int w=0,h=0,y=0;};std::map<std::string,Label> labels{{"test",{40,64,1}}};int fontAscent=64;
constexpr int atlasWidth=512,atlasHeight=1024,capacity=49152;
std::vector<float> upload;std::uint64_t lastUploadedGeneration=~std::uint64_t(0);int geometric=0,totalVertices=0;
bool Init(){program=1;vbo=2;vao=3;atlas=4;labels["test"]={40,64,1};return true;}
// DRAW_FUNCTION
// DESTROY_FUNCTION
}
void state(){assert(active==GL_TEXTURE0&&bound==0&&buffer==0&&currentVao==0&&currentProgram==0&&framebuffer==0);assert(alignment==4&&row==0&&depthMask==GL_TRUE&&depthFunc==GL_LESS);assert(!enabled[GL_BLEND]&&!enabled[GL_SCISSOR_TEST]&&enabled[GL_DEPTH_TEST]&&enabled[GL_CULL_FACE]);}
int main(){using namespace ufg;controlCanvas.width=1280;controlCanvas.height=720;controlCanvas.generation=1;controlCanvas.vertices={10,20,1,1,1,1,20,20,1,1,1,1,10,30,1,1,1,1};controlCanvas.labels={"test"};controlCanvas.texts={50,60,32,1,1,1,1};
 DrawControlCanvas(1280,720);state();assert(uploads==1&&allocations==1&&draws==2&&gpu.size()==72);auto original=gpu;
 for(int i=0;i<1000;i++){DrawControlCanvas(1280,720);state();}assert(uploads==1&&allocations==1&&draws==2002&&gpu==original);
 controlCanvas.vertices[0]=25;controlCanvas.generation++;DrawControlCanvas(1280,720);state();assert(uploads==2&&gpu[0]==25);
 mobilePlaying=false;int oldDraws=draws;DrawControlCanvas(1280,720);assert(oldDraws==draws);
 mobilePlaying=true;DestroyControlCanvas();DrawControlCanvas(1280,720);state();assert(uploads==3&&program&&lastUploadedGeneration==2);
 controlCanvas.vertices.resize(36000,0.f);controlCanvas.labels={"test","test","test","test"};controlCanvas.texts.resize(28,1.f);controlCanvas.generation++;DrawControlCanvas(1280,720);state();assert(uploads==4&&gpu.size()==48192&&gpu.size()<=capacity);
 DrawControlCanvas(1280,720);state();assert(uploads==4&&lastUploadedGeneration==3);
 puts("PASS production canvas: 1000 unchanged frames = zero rebuild/upload; generation/context change upload once; maximum36000-float input +4 labels =48192/49152 GPU floats; 2 draws/frame; explicit GL end state; hidden input skipped.");
}
`.replace('// DRAW_FUNCTION',draw).replace('// DESTROY_FUNCTION',destroy);
fs.mkdirSync(out,{recursive:true});const file=path.join(out,'canvas_cache.cpp'),exe=path.join(out,'canvas_cache.exe');fs.writeFileSync(file,fixture);
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Iproject/jni',file,'-o',exe],{cwd:root,stdio:'inherit'});
cp.execFileSync(exe,[],{cwd:root,stdio:'inherit'});
