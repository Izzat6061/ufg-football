// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_metrics.hpp"
#include "r3d_messages.hpp"
#include "mobile_gpu_metrics.hpp"
#ifdef __ANDROID__
#include "mobile_runtime.hpp"
#include "mobile_shadows.hpp"
#include "mobile_sky.hpp"
#include "mobile_atmosphere.hpp"
#include "mobile_studio.hpp"
#include "base/log.hpp"
#endif

#include "../resources/texture.hpp"

namespace blunted {

bool R3DM_SortVertexBufferQueueEntries(const VertexBufferQueueEntry& vb1,
                                       const VertexBufferQueueEntry& vb2) {
  return vb1.vertexBuffer->GetResource()->GetID() < vb2.vertexBuffer->GetResource()->GetID();
}

bool Renderer3DMessage_RenderView::Execute(void* caller) {
#ifdef __ANDROID__
  if(ufg::mobileOpaqueMenu.load()){buffer.visibleGeometry.clear();buffer.visibleLights.clear();buffer.skyboxes.clear();return true;}
  // 2027.39: frozen frame under the paused-match menus (the swap is skipped as well).
  if(ufg::mobileFreezeFrame.load()&&ufg::mobileFrozenFrames.load()>=3){buffer.visibleGeometry.clear();buffer.visibleLights.clear();buffer.skyboxes.clear();return true;}
#endif
  Renderer3D* renderer = static_cast<Renderer3D*>(caller);
  ufg::metrics::Scope metric(ufg::metrics::Draw);
#ifdef __ANDROID__
  static ufg::metrics::GpuTimer gpuTimer;ufg::metrics::GpuScope gpuMetric(gpuTimer);
#endif
#ifdef __ANDROID__
  static bool profiled=false;
  static const bool profileEnabled=SDL_getenv("UFG_PROFILE_RENDER")!=nullptr;
  const bool profile=profileEnabled&&!profiled&&ufg::worldFrames.load()>12;
  using Finish=void(*)();
  static Finish finish=reinterpret_cast<Finish>(SDL_GL_GetProcAddress("glFinish"));
  if(profile&&finish)finish();
  Uint32 marker=SDL_GetTicks();
  auto mark=[&](const char* phase){if(profile&&finish){finish();Uint32 now=SDL_GetTicks();Log(e_Notice,"MobileProfile",phase,std::to_string(now-marker)+" ms");marker=now;}};
#endif

#ifndef __ANDROID__
  renderer->ClearBuffer(Vector3(0, 0, 0), false, true);
#endif
  // Android clears its actual colour/depth target below. A preliminary back-
  // buffer clear only adds a full-screen store on tile-based mobile GPUs.
  View& view = renderer->GetView(viewID);

  renderer->SetFOV(buffer.cameraFOV);
  Matrix4 projectionMatrix = renderer->CreatePerspectiveMatrix(
      view.width / (view.height * 1.0f), buffer.cameraNearCap, buffer.cameraFarCap);
  Matrix4 viewMatrix = buffer.cameraMatrix;
#if UFG_STUDIO_BUILD
  // PC only: this frame of the trailer is shot in the film studio (project/jni/mobile_studio.cpp)
  const bool studio = ufg::studio::Begin(projectionMatrix, viewMatrix, buffer.cameraNearCap, buffer.cameraFarCap);
#endif

  // not sorting actually seems to be fastest atm. (the sorting being slower than the performance
  // win by reducing state changes)
  // std::sort(buffer.visibleGeometry.begin(), buffer.visibleGeometry.end(),
  // R3DM_SortVertexBufferQueueEntries); printf("%i entries\n", buffer.visibleGeometry.size());
  // buffer.visibleGeometry.sort(SortVertexBufferQueueEntries);

  int width;
  int height;
  int bpp;
  renderer->GetContextSize(width, height, bpp);
  // opengl window starts lower left, so invert y
  // printf("%i %i %i %i\n", view.x, height - view.y, view.width, view.height);
  renderer->SetViewport(view.x, height - (view.y + view.height), view.width, view.height);

  renderer->SetFOV(buffer.cameraFOV);

  float depthParamNear = buffer.cameraFarCap / (buffer.cameraFarCap - buffer.cameraNearCap);
  float depthParamFar =
      (buffer.cameraFarCap * buffer.cameraNearCap) / (buffer.cameraNearCap - buffer.cameraFarCap);

  std::vector<e_TargetAttachment> targets;

#ifdef __ANDROID__
  if(view.gBufferID==0) {
  // 2027.37: the original League Soccer turf is shaded with the original lighting/ambient/
  // postprocess formulas; hand them the same inputs the desktop passes use.
  for(const auto& light:buffer.visibleLights){
    if(light.type!=0)continue;
    ufg::origSunX.store(light.position.coords[0]);ufg::origSunY.store(light.position.coords[1]);
    ufg::origSunZ.store(light.position.coords[2]);ufg::origSunR.store(light.color.coords[0]);
    ufg::origSunG.store(light.color.coords[1]);ufg::origSunB.store(light.color.coords[2]);
    ufg::origSunRadius.store(light.radius);break;
  }
  ufg::origFogScale.store(0.8f - NormalizedClamp(buffer.cameraFOV, 20, 100) * 0.6f);
  ufg::origViewW.store(float(view.width));ufg::origViewH.store(float(view.height));
  renderer->BindFrameBuffer(0);
  renderer->SetRenderTargets({e_TargetAttachment_Back});
  renderer->UseShader("mobile");
  renderer->SetMatrix("projectionMatrix", projectionMatrix);
  renderer->SetMatrix("viewMatrix", viewMatrix);
  renderer->SetCullingMode(e_CullingMode_Back);
  renderer->SetBlendingMode(e_BlendingMode_Off);
  renderer->SetDepthTesting(true);
  renderer->SetDepthFunction(e_DepthFunction_Less);
  renderer->SetDepthMask(true);
  // Natural daytime sky (linear; shown through the sRGB output) instead of slate grey.
#ifdef __ANDROID__
  if (ufg::eveningMatch.load())
    renderer->ClearBuffer(Vector3(0.006, 0.010, 0.032), true, true);  // night sky
  else
#endif
  renderer->ClearBuffer(Vector3(0.19, 0.38, 0.68), true, true);
  ufg::TickStands();
#if UFG_STUDIO_BUILD
  if (studio)
    ufg::studio::Open();
#endif
  renderer->RenderVertexBuffer(buffer.visibleGeometry, e_RenderMode_Full);
  if (!buffer.visibleGeometry.empty()) ufg::worldFrames.fetch_add(1);
  renderer->UseShader("");
  renderer->SetTextureUnit(0);
#if UFG_STUDIO_BUILD
  if (studio)
    ufg::studio::Light([](void* r) { static_cast<Renderer3D*>(r)->RenderMobilePlanarShadows(); }, renderer);
#endif
  ufg::DrawMobileCloth(projectionMatrix, viewMatrix, ufg::eveningMatch.load(),
                       ufg::standsSeconds.load(), ufg::crowdTimeSeconds.load());
  ufg::DrawMobileSky(projectionMatrix, viewMatrix, ufg::eveningMatch.load(),
                     ufg::standsSeconds.load());
#if UFG_STUDIO_BUILD
  if (studio) {
    ufg::DrawMobileFloodlights(projectionMatrix, viewMatrix, ufg::eveningMatch.load(), ufg::standsSeconds.load());
    ufg::studio::End();
    buffer.visibleGeometry.clear(); buffer.visibleLights.clear(); buffer.skyboxes.clear();
    return true;
  }
#endif
  ufg::DrawMobilePlayerShadows(buffer.visibleGeometry,projectionMatrix,viewMatrix);
  ufg::DrawMobilePressureMarks(buffer.visibleGeometry,projectionMatrix,viewMatrix);
  renderer->RenderMobilePlanarShadows();  // 2027.34: after the contact blobs, before guides
  ufg::DrawMobileFloodlights(projectionMatrix, viewMatrix, ufg::eveningMatch.load(),
                             ufg::standsSeconds.load());
  ufg::DrawMobilePassLine(projectionMatrix,viewMatrix);
  ufg::DrawMobileRain(ufg::rainIntensity.load(), ufg::standsSeconds.load());
  ufg::DrawMobileDip(ufg::SoftCutDip());
  renderer->SetViewport(0, 0, width, height);
  buffer.visibleGeometry.clear(); buffer.visibleLights.clear(); buffer.skyboxes.clear();
  if(profile){mark("forward");profiled=true;}
  return true;
  }
#endif
  // render skybox

  if (buffer.skyboxes.size() > 0) {  // todo: use shader?
    Matrix4 skyboxMatrix = viewMatrix;
    skyboxMatrix.SetTranslation(Vector3(0, 0, 0));
    // XX renderer->SetMatrixMode(e_MatrixMode_ModelView);
    // XX renderer->LoadMatrix(skyboxMatrix);

    renderer->UseShader("");

    // renderer->SetMatrix("viewMatrix", buffer.cameraMatrix);

    targets.push_back(e_TargetAttachment_Back);
    renderer->SetRenderTargets(targets);
    targets.clear();

    // renderer->ClearBuffer(Vector3(0, 0, 0), true, true);
    renderer->SetCullingMode(e_CullingMode_Back);
    renderer->SetBlendingMode(e_BlendingMode_Off);
    renderer->SetDepthFunction(e_DepthFunction_Less);
    renderer->SetDepthTesting(false);
    renderer->SetDepthMask(false);
    renderer->RenderVertexBuffer(buffer.skyboxes, e_RenderMode_Diffuse);
    renderer->SetDepthMask(true);
    renderer->SetDepthTesting(true);
  }

  // render vertexbuffers

  // pre z phase

  // disabled: geometry phase is already doing this, right?
  // enabled again: the geometry phase writes to the gbuffer, this writes to the accumbuffer that
  // the lighting uses disabled again: seems to work without z-phase, even with ambient phase on z
  // equal. i guess the depth buffer is kept indepedently of the bound frame buffer. disabled again:
  // alpha pass (lame transparency) won't work with this

  bool zphase = false;
  if (zphase) {
    // XXrenderer->SetMatrixMode(e_MatrixMode_ModelView);

    renderer->SetMatrix("projectionMatrix", projectionMatrix);
    renderer->SetMatrix("viewMatrix", viewMatrix);

    renderer->UseShader("zphase");

    renderer->BindFrameBuffer(view.gBufferID);

    targets.push_back(e_TargetAttachment_None);
    renderer->SetRenderTargets(targets);
    targets.clear();

    renderer->SetCullingMode(e_CullingMode_Back);
    renderer->SetBlendingMode(e_BlendingMode_Off);
    renderer->SetDepthFunction(e_DepthFunction_Less);
    renderer->SetDepthTesting(true);
    renderer->SetDepthMask(true);
    renderer->ClearBuffer(Vector3(0, 0, 0), true, false);
    renderer->RenderVertexBuffer(buffer.visibleGeometry, e_RenderMode_GeometryOnly);
  }

  // geometry phase

  renderer->UseShader("simple");

  renderer->BindFrameBuffer(view.gBufferID);

  // framebuffer starts at lower left 0,0
  renderer->SetViewport(0, 0, view.renderWidth, view.renderHeight);

  renderer->SetMatrix("projectionMatrix", projectionMatrix);
  renderer->SetMatrix("viewMatrix", viewMatrix);

  // work-around ati bug: clearing z with color buffers attached could be slow
  // http://www.infinity-universe.com/Infinity/index.php?option=com_content&task=view&id=105&Itemid=27
  // targets.push_back(e_TargetAttachment_Depth);

  targets.push_back(e_TargetAttachment_Color0);
  targets.push_back(e_TargetAttachment_Color1);
  targets.push_back(e_TargetAttachment_Color2);
  renderer->SetRenderTargets(targets);
  targets.clear();

  renderer->SetCullingMode(e_CullingMode_Back);
  renderer->SetBlendingMode(e_BlendingMode_Off);
  renderer->SetDepthTesting(true);

  if (zphase) {
    renderer->SetDepthFunction(e_DepthFunction_Equal);     // changed from less
    renderer->SetDepthMask(false);                         // changed
    renderer->ClearBuffer(Vector3(0, 0, 0), false, true);  // changed
  } else {
    renderer->SetDepthFunction(e_DepthFunction_Less);
    renderer->SetDepthMask(true);
    renderer->ClearBuffer(Vector3(0, 0, 0), true, true);
  }

  renderer->RenderVertexBuffer(buffer.visibleGeometry, e_RenderMode_Full);

  // lighting phase
#ifdef __ANDROID__
  mark("geometry");
#endif

  // output goes to accumulation buffer
  renderer->BindFrameBuffer(view.accumBufferID);
  targets.push_back(e_TargetAttachment_Color0);
  targets.push_back(e_TargetAttachment_Color1);
  renderer->SetRenderTargets(targets);
  targets.clear();

  // blend the remaining
  renderer->SetTextureUnit(1);
  renderer->BindTexture(view.gBuffer_NormalTexID);
  renderer->SetTextureUnit(2);
  renderer->BindTexture(view.gBuffer_DepthTexID);
  renderer->SetTextureUnit(3);
  renderer->BindTexture(view.gBuffer_AuxTexID);
  renderer->SetTextureUnit(0);
  renderer->BindTexture(view.gBuffer_AlbedoTexID);

  // renderer->ClearBuffer(Vector3(0, 0, 0), false, true);

  // ambient
  renderer->UseShader("ambient");

  renderer->SetUniformFloat("ambient", "contextWidth", (float)view.renderWidth);
  renderer->SetUniformFloat("ambient", "contextHeight", (float)view.renderHeight);
  renderer->SetUniformFloat("ambient", "contextX", (float)0);
  renderer->SetUniformFloat("ambient", "contextY", (float)0);
  renderer->SetUniformFloat2("ambient", "cameraClip", depthParamNear, depthParamFar);
  Matrix4 inverseProjectionViewMatrix = (projectionMatrix * viewMatrix).GetInverse();
  renderer->SetUniformMatrix4("ambient", "inverseProjectionMatrix",
                              projectionMatrix.GetInverse());
  renderer->SetUniformMatrix4("ambient", "projectionMatrix", projectionMatrix);
  renderer->SetUniformMatrix4("ambient", "viewMatrix", viewMatrix);

  renderer->SetDepthTesting(false);
  renderer->SetDepthMask(false);

  renderer->RenderOverlay2D();

  // lights
#ifdef __ANDROID__
  mark("ambient");
#endif
  // renderer->SetMatrixMode(e_MatrixMode_ModelView);

  renderer->UseShader("lighting");

  renderer->SetBlendingMode(e_BlendingMode_On);
  renderer->SetBlendingFunction(e_BlendingFunction_One, e_BlendingFunction_One);

  renderer->SetUniformFloat("lighting", "contextWidth", (float)view.renderWidth);
  renderer->SetUniformFloat("lighting", "contextHeight", (float)view.renderHeight);
  renderer->SetUniformFloat("lighting", "contextX", (float)0);
  renderer->SetUniformFloat("lighting", "contextY", (float)0);
  renderer->SetUniformMatrix4("lighting", "inverseProjectionViewMatrix",
                              inverseProjectionViewMatrix);
  renderer->SetUniformMatrix4("lighting", "projectionMatrix", projectionMatrix);
  renderer->SetUniformMatrix4("lighting", "viewMatrix", viewMatrix);

  // renderer->SetUniformFloat2("lighting", "cameraClip", depthParamNear, depthParamFar);

  renderer->SetDepthTesting(false);
  renderer->SetDepthMask(false);

  // Lighting only adds radiance. The second target previously received +0
  // for every light, forcing needless read/modify/write bandwidth on mobile.
  renderer->SetRenderTargets({e_TargetAttachment_Color0});
  renderer->RenderLights(buffer.visibleLights, projectionMatrix, viewMatrix);
#ifdef __ANDROID__
  mark("lights");
#endif

  renderer->SetBlendingMode(e_BlendingMode_Off);
  renderer->SetDepthMask(true);
  renderer->SetCullingMode(e_CullingMode_Off);

  renderer->SetTextureUnit(1);
  renderer->BindTexture(0);
  renderer->SetTextureUnit(2);
  renderer->BindTexture(0);
  renderer->SetTextureUnit(3);
  renderer->BindTexture(0);
  renderer->SetTextureUnit(0);
  renderer->BindTexture(0);

#ifdef __ANDROID__
  renderer->UseShader("");
  renderer->SetRenderTargets({e_TargetAttachment_Color0});
  ufg::DrawMobilePressureMarks(buffer.visibleGeometry,projectionMatrix,viewMatrix,view.gBuffer_DepthTexID);
  ufg::DrawMobilePassLine(projectionMatrix,viewMatrix);
  ufg::DrawMobileRain(ufg::rainIntensity.load(), ufg::crowdTimeSeconds.load());
  ufg::DrawMobileDip(ufg::SoftCutDip());
  renderer->SetCullingMode(e_CullingMode_Off); // The following fullscreen HDR pass is two-sided.
#endif
  // render accumulation buffer with some nice postprocessing effects

  renderer->BindFrameBuffer(0);

  targets.push_back(e_TargetAttachment_Back);
  renderer->SetRenderTargets(targets);
  targets.clear();

  renderer->UseShader("postprocess");

  // renderer->SetUniformFloat("postprocess", "brightness",
  // (float)renderer->HDRGetOverallBrightness());

  renderer->SetUniformFloat("postprocess", "contextWidth", (float)view.width);
  renderer->SetUniformFloat("postprocess", "contextHeight", (float)view.height);
  renderer->SetUniformFloat("postprocess", "contextX", (float)view.x);
  renderer->SetUniformFloat("postprocess", "contextY", (float)(height - (view.y + view.height)));
  renderer->SetUniformFloat2("postprocess", "cameraClip", depthParamNear, depthParamFar);
  renderer->SetUniformFloat("postprocess", "fogScale",
                            0.8f - NormalizedClamp(buffer.cameraFOV, 20, 100) * 0.6f);

  renderer->SetViewport(view.x, height - (view.y + view.height), view.width, view.height);

  renderer->SetTextureUnit(2);
  renderer->BindTexture(view.gBuffer_DepthTexID);
  renderer->SetTextureUnit(1);
  renderer->BindTexture(view.accumBuffer_ModifierTexID);
  renderer->SetTextureUnit(0);
  renderer->BindTexture(view.accumBuffer_AccumTexID);

  renderer->SetDepthTesting(false);
  renderer->SetDepthMask(false);

  renderer->SetFramebufferGammaCorrection(true);
  renderer->RenderOverlay2D();
  renderer->SetFramebufferGammaCorrection(false);
#ifdef __ANDROID__
  mark("postprocess");if(profile)profiled=true;
#endif

  renderer->SetTextureUnit(2);
  renderer->BindTexture(0);
  renderer->SetTextureUnit(1);
  renderer->BindTexture(0);
  renderer->SetTextureUnit(0);
  renderer->BindTexture(0);

  // too slow
  // renderer->HDRCaptureOverallBrightness();

  // back to the context viewport
  renderer->UseShader("");

  targets.push_back(e_TargetAttachment_Back);
  renderer->SetRenderTargets(targets);
  targets.clear();

  renderer->SetViewport(0, 0, width, height);

#ifdef __ANDROID__
  if(!buffer.visibleGeometry.empty())ufg::worldFrames.fetch_add(1);
#endif
  buffer.visibleGeometry.clear();
  buffer.visibleLights.clear();
  buffer.skyboxes.clear();

  return true;
}

bool Renderer3DMessage_RenderShadowMap::Execute(void* caller) {
  Renderer3D* renderer = static_cast<Renderer3D*>(caller);
  ufg::metrics::Scope metric(ufg::metrics::Draw);
#ifdef __ANDROID__
  static ufg::metrics::GpuTimer gpuTimer;ufg::metrics::GpuScope gpuMetric(gpuTimer);
#endif

  // SORTING update: because we pass a const reference, we need to sort vertexbuffers in
  // graphics_light (or wherever we invoke this)

  // disabled because it's slower to sort (vector) than to switch vertexbuffers
  // std::sort(map.visibleGeometry.begin(), map.visibleGeometry.end(),
  // R3DM_SortVertexBufferQueueEntries); std::sort(map.visibleGeometry.begin(),
  // map.visibleGeometry.end(), SortVertexBufferQueueEntries);

  // sorting a list however might be ok. needs to be tested in a situation with lots of different
  // id's
  // map.visibleGeometry.sort(R3DM_SortVertexBufferQueueEntries);

  renderer->UseShader("zphase");

  // renderer->SetOrtho(-30, 30, -30, 30, 90, 110);
  // renderer->SetFOV(40);
  // renderer->SetPerspective(1.0, 90.0, 110.0);

  renderer->BindFrameBuffer(map.frameBufferID);

  int shadowW, shadowH;
  map.texture->GetResource()->GetSize(shadowW, shadowH);
  renderer->SetViewport(0, 0, shadowW, shadowH);

  renderer->ClearBuffer(Vector3(0, 0, 0), true, false);

  renderer->SetMatrix("projectionMatrix", map.lightProjectionMatrix);
  renderer->SetMatrix("viewMatrix", map.lightViewMatrix);

  std::vector<e_TargetAttachment> targets;
  targets.push_back(e_TargetAttachment_None);
  renderer->SetRenderTargets(targets);
  targets.clear();

  renderer->SetCullingMode(e_CullingMode_Front);
  renderer->SetBlendingMode(e_BlendingMode_Off);
  renderer->SetDepthFunction(e_DepthFunction_Less);
  renderer->SetDepthTesting(true);
  renderer->SetDepthMask(true);

  renderer->RenderVertexBuffer(map.visibleGeometry, e_RenderMode_GeometryOnly);

  renderer->BindFrameBuffer(0);
  renderer->UseShader("");

  targets.push_back(e_TargetAttachment_Back);
  renderer->SetRenderTargets(targets);
  targets.clear();

  // restore context viewport
  int width, height, bpp;
  renderer->GetContextSize(width, height, bpp);
  renderer->SetViewport(0, 0, width, height);
  // renderer->SetPerspective(width / (height * 1.0));

  renderer->SetCullingMode(e_CullingMode_Back);

  return true;
}

bool Renderer3DMessage_CreateFrameBuffer::Execute(void* caller) {
  Renderer3D* renderer = static_cast<Renderer3D*>(caller);
  ufg::metrics::Scope metric(ufg::metrics::Draw);
#ifdef __ANDROID__
  static ufg::metrics::GpuTimer gpuTimer;ufg::metrics::GpuScope gpuMetric(gpuTimer);
#endif

  frameBufferID = renderer->CreateFrameBuffer();
  renderer->BindFrameBuffer(frameBufferID);

  // texture buffers
  if (target1 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target1, texID1);
  if (target2 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target2, texID2);
  if (target3 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target3, texID3);
  if (target4 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target4, texID4);
  if (target5 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target5, texID5);

  // all draw buffers must specify attachment points that have images attached. so to be sure,
  // select none
  std::vector<e_TargetAttachment> targets;
  targets.push_back(e_TargetAttachment_None);
  renderer->SetRenderTargets(targets);
  targets.clear();

  if (!renderer->CheckFrameBufferStatus())
    Log(e_FatalError, "Renderer3DMessage_CreateFrameBuffer", "Execute",
        "Could not create framebuffer");

  renderer->BindFrameBuffer(0);

  targets.push_back(e_TargetAttachment_Back);
  renderer->SetRenderTargets(targets);
  targets.clear();

  return true;
}

bool Renderer3DMessage_DeleteFrameBuffer::Execute(void* caller) {
  Renderer3D* renderer = static_cast<Renderer3D*>(caller);
  ufg::metrics::Scope metric(ufg::metrics::Draw);
#ifdef __ANDROID__
  static ufg::metrics::GpuTimer gpuTimer;ufg::metrics::GpuScope gpuMetric(gpuTimer);
#endif

  renderer->BindFrameBuffer(frameBufferID);
  if (target1 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target1, 0);
  if (target2 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target2, 0);
  if (target3 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target3, 0);
  if (target4 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target4, 0);
  if (target5 != e_TargetAttachment_None)
    renderer->SetFrameBufferTexture2D(target5, 0);
  renderer->DeleteFrameBuffer(frameBufferID);

  return true;
}

}  // namespace blunted
