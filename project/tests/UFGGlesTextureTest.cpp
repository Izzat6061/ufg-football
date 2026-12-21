#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <initializer_list>
#define SDL_MAIN_HANDLED
#include "base/texture_upload_surface.hpp"
GLuint shader(GLenum type, const char* text) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &text, 0);
  glCompileShader(s);
  GLint ok;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[4096];
    glGetShaderInfoLog(s, sizeof(log), 0, log);
    printf("shader: %s\n", log);
    exit(2);
  }
  return s;
}
GLuint program(const char* fragment) {
  const char* v =
      "#version 300 es\nvoid main(){vec2 p[3]=vec2[3](vec2(-1,-1),vec2(3,-1),vec2(-1,3));gl_Position=vec4(p[gl_VertexID],0,1);}";
  GLuint p = glCreateProgram();
  glAttachShader(p, shader(GL_VERTEX_SHADER, v));
  glAttachShader(p, shader(GL_FRAGMENT_SHADER, fragment));
  glLinkProgram(p);
  glUseProgram(p);
  return p;
}
int main() {
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  EGLint major, minor;
  if (!eglInitialize(d, &major, &minor)) {
    printf("EGL init failed %x\n", eglGetError());
    return 2;
  }
  EGLint attr[] = {EGL_RENDERABLE_TYPE,
                   EGL_OPENGL_ES3_BIT,
                   EGL_SURFACE_TYPE,
                   EGL_PBUFFER_BIT,
                   EGL_RED_SIZE,
                   8,
                   EGL_GREEN_SIZE,
                   8,
                   EGL_BLUE_SIZE,
                   8,
                   EGL_ALPHA_SIZE,
                   8,
                   EGL_NONE};
  EGLConfig conf;
  EGLint count;
  eglChooseConfig(d, attr, &conf, 1, &count);
  EGLint dim[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
  EGLSurface surf = eglCreatePbufferSurface(d, conf, dim);
  EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  EGLContext ctx = eglCreateContext(d, conf, EGL_NO_CONTEXT, ca);
  if (!eglMakeCurrent(d, surf, surf, ctx)) {
    printf("context failed %x\n", eglGetError());
    return 2;
  }
  printf("GPU %s / %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
  const char* frag =
      "#version 300 es\nprecision highp float;uniform sampler2D base;out vec4 color;void main(){color=texture(base,vec2(.5));}";
  GLuint p = program(frag), vao;
  glGenVertexArrays(1, &vao);
  glBindVertexArray(vao);
  glViewport(0, 0, 16, 16);
  for (int format : {GL_RGB8, GL_SRGB8, GL_RGBA8, GL_SRGB8_ALPHA8}) {
    GLuint t;
    glGenTextures(1, &t);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    GLenum base = format == GL_RGB8 || format == GL_SRGB8 ? GL_RGB : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, format, 4, 4, 0, base, GL_UNSIGNED_BYTE, 0);
    auto createError = glGetError();
    unsigned char pixels[64];
    for (int i = 0; i < 16; i++) {
      pixels[4 * i] = 40;
      pixels[4 * i + 1] = 170;
      pixels[4 * i + 2] = 70;
      pixels[4 * i + 3] = 255;
    }
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, 4, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    auto uploadError = glGetError();
    glDrawArrays(GL_TRIANGLES, 0, 3);
    auto drawError = glGetError();
    unsigned char pix[4];
    glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pix);
    glGenerateMipmap(GL_TEXTURE_2D);
    auto mipError = glGetError();
    printf("texture %x create=%u RGBA_upload=%u mipmap=%u draw=%u pixel=%u,%u,%u,%u\n", format,
           createError, uploadError, mipError, drawError, pix[0], pix[1], pix[2], pix[3]);
    glDeleteTextures(1, &t);
  }
  for (int format : {GL_RGB8, GL_SRGB8, GL_RGBA8, GL_SRGB8_ALPHA8}) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    bool rgb = format == GL_RGB8 || format == GL_SRGB8;
    GLenum base = rgb ? GL_RGB : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, format, 5, 3, 0, base, GL_UNSIGNED_BYTE, nullptr);
    SDL_Surface* image = SDL_CreateRGBSurfaceWithFormat(0, 5, 3, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_FillRect(image, nullptr, SDL_MapRGBA(image->format, 40, 170, 70, 255));
    {
      blunted::TextureUploadSurface upload(image, rgb);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 5, 3, base, GL_UNSIGNED_BYTE, upload.image->pixels);
    }
    GLenum error = glGetError();
    glDrawArrays(GL_TRIANGLES, 0, 3);
    unsigned char pix[4];
    glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pix);
    printf("FIXED format=%x upload_error=%u pixel=%u,%u,%u,%u\n", format, error, pix[0], pix[1],
           pix[2], pix[3]);
    if (error || pix[1] < 50 || pix[1] < pix[0] * 2) {
      printf("FAIL fixed SDL texture upload\n");
      return 3;
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    printf("LEGACY MIPMAP format=%x error=%u\n", format, glGetError());
    SDL_FreeSurface(image);
    glDeleteTextures(1, &t);
  }
  for (int requested : {GL_RGB8, GL_SRGB8}) {
    int format = requested == GL_RGB8 ? GL_RGBA8 : GL_SRGB8_ALPHA8;
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, format, 5, 3, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    SDL_Surface* image = SDL_CreateRGBSurfaceWithFormat(0, 5, 3, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_FillRect(image, nullptr, SDL_MapRGBA(image->format, 40, 170, 70, 255));
    {
      blunted::TextureUploadSurface upload(image, false);
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 5, 3, GL_RGBA, GL_UNSIGNED_BYTE,
                      upload.image->pixels);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    auto error = glGetError();
    glDrawArrays(GL_TRIANGLES, 0, 3);
    unsigned char pix[4];
    glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pix);
    printf("MIPMAP FIX requested=%x allocated=%x error=%u pixel=%u,%u,%u,%u\n", requested, format,
           error, pix[0], pix[1], pix[2], pix[3]);
    if (error || pix[1] < 50) {
      printf("FAIL mipmapped material texture\n");
      return 4;
    }
    SDL_FreeSurface(image);
    glDeleteTextures(1, &t);
  }
  const char* fs =
      "#version 300 es\nprecision highp float;precision highp sampler2DShadow;uniform sampler2DShadow shadow;uniform bool has_shadow;out vec4 color;void main(){float a=has_shadow?texture(shadow,vec3(.5)):1.;color=vec4(0,a,0,1);}";
  GLuint sp = program(fs);
  glUniform1i(glGetUniformLocation(sp, "shadow"), 7);
  glUniform1i(glGetUniformLocation(sp, "has_shadow"), 0);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  printf("unbound inactive shadow draw=%u\n", glGetError());
  printf("extensions %s\n", glGetString(GL_EXTENSIONS));
  eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  eglDestroyContext(d, ctx);
  eglDestroySurface(d, surf);
  eglTerminate(d);
  return 0;
}
