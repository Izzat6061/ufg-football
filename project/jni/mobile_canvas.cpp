// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_canvas.hpp"
#include "mobile_runtime.hpp"
#include <GLES3/gl3.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <algorithm>
#include <array>
#include <map>
namespace ufg {
namespace {
GLuint program = 0, vbo = 0, vao = 0, atlas = 0;
GLint viewportUniform = -1, textureUniform = -1;
struct Label {
  int w = 0, h = 0, y = 0;
};
std::map<std::string, Label> labels;
int fontAscent = 64;
constexpr int atlasWidth = 512, atlasHeight = 2048, capacity = 196608;  // matches UFGGameCanvas (24k vertices)
// 2027.30: the largest accepted frame (geometry expanded to 8 floats + 6 vertices per label) fits.
static_assert(MaxControlFloats / 6 * 8 + MaxControlTexts / 7 * 6 * 8 <= capacity,
              "control canvas budget must fit the VBO");
std::vector<float> upload;
std::uint64_t lastUploadedGeneration = ~std::uint64_t(0);
int geometric = 0, totalVertices = 0;
GLuint Shader(GLenum kind, const char* source) {
  GLuint s = glCreateShader(kind);
  glShaderSource(s, 1, &source, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Control canvas shader failed");
    glDeleteShader(s);
    return 0;
  }
  return s;
}
bool Init() {
  const char* vs =
      "#version 300 es\nlayout(location=0)in vec2 p;layout(location=1)in vec4 c;layout(location=2)in vec2 uv;uniform vec2 viewport;out vec4 color;out vec2 tex;void main(){gl_Position=vec4(p.x/viewport.x*2.-1.,1.-p.y/viewport.y*2.,0.,1.);color=c;tex=uv;}";
  const char* fs =
      "#version 300 es\nprecision mediump float;in vec4 color;in vec2 tex;uniform sampler2D image;uniform int textured;out vec4 outColor;void main(){outColor=color;if(textured==1)outColor*=texture(image,tex);}";
  GLuint a = Shader(GL_VERTEX_SHADER, vs), b = Shader(GL_FRAGMENT_SHADER, fs);
  if (!a || !b) {
    if (a)
      glDeleteShader(a);
    if (b)
      glDeleteShader(b);
    return false;
  }
  TTF_Font* font = TTF_OpenFont("media/fonts/ubuntu/Ubuntu-B.ttf", 64);
  SDL_Surface* sheet =
      SDL_CreateRGBSurfaceWithFormat(0, atlasWidth, atlasHeight, 32, SDL_PIXELFORMAT_RGBA32);
  if (!font || !sheet) {
    if (font)
      TTF_CloseFont(font);
    if (sheet)
      SDL_FreeSurface(sheet);
    glDeleteShader(a);
    glDeleteShader(b);
    return false;
  }
  SDL_FillRect(sheet, nullptr, 0);
  fontAscent = TTF_FontAscent(font);
  int y = 1;
  // Build every possible button label before kickoff, never on first press.
  // 2026.21.8: eFootball defence captions (two-line ones are split by UFGControlScene).
  for (const char* text : {"Пас", "Удар", "Вразрез", "Рывок", "Подкат", "Навес", "Вынос",
                           "Курсор", "Сопрово-", "ждать", "Рывок и", "прессинг", "Смена",
                           "Опека", "Прессинг"}) {
    SDL_Surface* glyph = TTF_RenderUTF8_Blended(font, text, SDL_Color{255, 255, 255, 255});
    if (!glyph || glyph->w > atlasWidth - 2 || y + glyph->h >= atlasHeight) {
      if (glyph)
        SDL_FreeSurface(glyph);
      SDL_FreeSurface(sheet);
      TTF_CloseFont(font);
      glDeleteShader(a);
      glDeleteShader(b);
      labels.clear();
      return false;
    }
    SDL_SetSurfaceBlendMode(glyph, SDL_BLENDMODE_NONE);
    SDL_Rect target{1, y, glyph->w, glyph->h};
    SDL_BlitSurface(glyph, nullptr, sheet, &target);
    labels.emplace(text, Label{glyph->w, glyph->h, y});
    y += glyph->h + 2;
    SDL_FreeSurface(glyph);
  }
  TTF_CloseFont(font);
  program = glCreateProgram();
  glAttachShader(program, a);
  glAttachShader(program, b);
  glLinkProgram(program);
  glDeleteShader(a);
  glDeleteShader(b);
  GLint ok = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &ok);
  if (!ok) {
    glDeleteProgram(program);
    program = 0;
    SDL_FreeSurface(sheet);
    labels.clear();
    return false;
  }
  viewportUniform = glGetUniformLocation(program, "viewport");
  textureUniform = glGetUniformLocation(program, "textured");
  glUseProgram(program);
  glUniform1i(glGetUniformLocation(program, "image"), 0);
  glGenTextures(1, &atlas);
  glBindTexture(GL_TEXTURE_2D, atlas);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, sheet->pitch / 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, atlasWidth, atlasHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               sheet->pixels);
  SDL_FreeSurface(sheet);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenBuffers(1, &vbo);
  glGenVertexArrays(1, &vao);
  upload.reserve(capacity);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, capacity * sizeof(float), nullptr, GL_STREAM_DRAW);
  return true;
}
}
void DrawControlCanvas(int width, int height) {
  // Intro rendering warms shader, font atlas and buffer while input is hidden.
  const bool playing = mobilePlaying.load();
  if (!playing && (program || worldFrames.load() < 2))
    return;
  static ControlCanvas frame;
  if (playing) {
    std::lock_guard<std::mutex> lock(canvasMutex);
    if (frame.generation != controlCanvas.generation)
      frame = controlCanvas;
  }
  if (playing && (frame.vertices.empty() || frame.width <= 0 || frame.height <= 0))
    return;
  // End-of-frame pass: explicit state, with no synchronous state queries.
  glActiveTexture(GL_TEXTURE0);
  const bool ready = program || Init();
  if (ready && playing) {
    if (frame.generation != lastUploadedGeneration) {
      upload.clear();
      for (size_t i = 0; i + 5 < frame.vertices.size(); i += 6) {
        upload.insert(upload.end(), frame.vertices.begin() + i, frame.vertices.begin() + i + 6);
        upload.push_back(0);
        upload.push_back(0);
      }
      geometric = int(upload.size() / 8);
      for (size_t i = 0; i < frame.labels.size() && i * 7 + 6 < frame.texts.size(); ++i) {
        auto found = labels.find(frame.labels[i]);
        if (found == labels.end())
          continue;
        const auto& label = found->second;
        const float* t = &frame.texts[i * 7];
        float scale = t[2] / 64.f, x = t[0], y = t[1] - fontAscent * scale, w = label.w * scale,
              h = label.h * scale;
        const float u0 = 1.f / atlasWidth, u1 = (1.f + label.w) / atlasWidth,
                    v0 = float(label.y) / atlasHeight, v1 = float(label.y + label.h) / atlasHeight;
        for (const auto& p : std::array<std::array<float, 4>, 6>{{{x, y, u0, v0},
                                                                  {x + w, y, u1, v0},
                                                                  {x, y + h, u0, v1},
                                                                  {x + w, y, u1, v0},
                                                                  {x + w, y + h, u1, v1},
                                                                  {x, y + h, u0, v1}}}) {
          upload.push_back(p[0]);
          upload.push_back(p[1]);
          upload.insert(upload.end(), t + 3, t + 7);
          upload.push_back(p[2]);
          upload.push_back(p[3]);
        }
      }
      totalVertices = int(upload.size() / 8);
      if (upload.size() <= capacity) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, capacity * sizeof(float), nullptr, GL_STREAM_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, upload.size() * sizeof(float), upload.data());
        lastUploadedGeneration = frame.generation;
      } else
        totalVertices = 0;
    }
    if (totalVertices > 0) {
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glViewport(0, 0, width, height);
      glDisable(GL_DEPTH_TEST);
      glDisable(GL_SCISSOR_TEST);
      glDisable(GL_CULL_FACE);
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      glUseProgram(program);
      glUniform2f(viewportUniform, frame.width, frame.height);
      glBindVertexArray(vao);
      glBindBuffer(GL_ARRAY_BUFFER, vbo);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);
      glEnableVertexAttribArray(1);
      glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                            (void*)(2 * sizeof(float)));
      glEnableVertexAttribArray(2);
      glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                            (void*)(6 * sizeof(float)));
      glUniform1i(textureUniform, 0);
      glDrawArrays(GL_TRIANGLES, 0, geometric);
      glBindTexture(GL_TEXTURE_2D, atlas);
      glUniform1i(textureUniform, 1);
      glDrawArrays(GL_TRIANGLES, geometric, totalVertices - geometric);
    }
  }
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glUseProgram(0);
  glViewport(0, 0, width, height);
  glDisable(GL_BLEND);
  glDisable(GL_SCISSOR_TEST);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LESS);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
}
void DestroyControlCanvas() {
  lastUploadedGeneration = ~std::uint64_t(0);
  geometric = totalVertices = 0;
  labels.clear();
  if (atlas)
    glDeleteTextures(1, &atlas);
  if (vbo)
    glDeleteBuffers(1, &vbo);
  if (vao)
    glDeleteVertexArrays(1, &vao);
  if (program)
    glDeleteProgram(program);
  vbo = vao = program = atlas = 0;
  upload.clear();
}
}
