param([Parameter(Mandatory=$true)][string]$Root,[Parameter(Mandatory=$true)][string]$HeadersRoot)
$ErrorActionPreference='Stop'
function Edit([string]$Relative,[string]$Before,[string]$After) {
    $path=Join-Path $Root $Relative;$source=[IO.File]::ReadAllText($path)
    if($source.Contains($After)){return}
    if(!$source.Contains($Before)){throw "Instrumentation anchor missing: $Relative"}
    [IO.File]::WriteAllText($path,$source.Replace($Before,$After),[Text.UTF8Encoding]::new($false))
}
$src='upstream\League-Soccer-master\src\'
foreach($relative in @('mobile_metrics.hpp','systems\graphics\rendering\mobile_gpu_metrics.hpp')){
    $target=Join-Path $Root ($src+$relative);$source=Join-Path $HeadersRoot ($src+$relative)
    if([IO.Path]::GetFullPath($source) -ne [IO.Path]::GetFullPath($target)){Copy-Item -LiteralPath $source -Destination $target -Force}
}
foreach($relative in @('onthepitch\player\humanoid\humanoidbase.cpp','systems\graphics\objects\graphics_geometry.cpp','systems\graphics\resources\vertexbuffer.cpp','systems\graphics\rendering\r3d_messages.cpp','systems\graphics\rendering\opengl_renderer3d.cpp','systems\audio\rendering\sdl_audio_renderer.cpp')){
    $path=Join-Path $Root ($src+$relative);$source=[IO.File]::ReadAllText($path)
    if(!$source.Contains('#include "mobile_metrics.hpp"')){[IO.File]::WriteAllText($path,"#include `"mobile_metrics.hpp`"`n"+$source,[Text.UTF8Encoding]::new($false))}
}
Edit ($src+'onthepitch\player\humanoid\humanoidbase.cpp') 'void HumanoidBase::UpdateFullbodyModel(bool updateSrc) {' "void HumanoidBase::UpdateFullbodyModel(bool updateSrc) {`n  ufg::metrics::Scope metric(ufg::metrics::Skin);"
Edit ($src+'systems\graphics\objects\graphics_geometry.cpp') 'bool updateMaterials) {' "bool updateMaterials) {`n  ufg::metrics::Scope metric(ufg::metrics::Mesh);"
Edit ($src+'systems\graphics\resources\vertexbuffer.cpp') '  this->renderer3D = renderer3D;' "  ufg::metrics::Scope metric(ufg::metrics::Upload);`n  this->renderer3D = renderer3D;"
Edit ($src+'systems\graphics\rendering\opengl_renderer3d.cpp') 'void OpenGLRenderer3D::SwapBuffers() {' "void OpenGLRenderer3D::SwapBuffers() {`n  ufg::metrics::Scope metric(ufg::metrics::Swap);"
Edit ($src+'systems\graphics\rendering\opengl_renderer3d.cpp') '  SDL_GL_SwapWindow(window);' "  SDL_GL_SwapWindow(window);`n  ufg::metrics::Report();"
Edit ($src+'systems\graphics\rendering\r3d_messages.cpp') '#include "r3d_messages.hpp"' "#include `"r3d_messages.hpp`"`n#include `"mobile_gpu_metrics.hpp`""
Edit ($src+'systems\graphics\rendering\r3d_messages.cpp') '  Renderer3D* renderer = static_cast<Renderer3D*>(caller);' "  Renderer3D* renderer = static_cast<Renderer3D*>(caller);`n  ufg::metrics::Scope metric(ufg::metrics::Draw);`n#ifdef __ANDROID__`n  static ufg::metrics::GpuTimer gpuTimer;ufg::metrics::GpuScope gpuMetric(gpuTimer);`n#endif"
Edit ($src+'systems\audio\rendering\sdl_audio_renderer.cpp') '  auto* renderer = static_cast<SDLAudioRenderer*>(userdata);' "  ufg::metrics::Scope metric(ufg::metrics::Audio);`n  auto* renderer = static_cast<SDLAudioRenderer*>(userdata);"
Edit 'project\app\src\main\java\org\libsdl\app\UFGActivity.java' 'if(phoneTest())nativeSetenv("UFG_PROFILE_RENDER","1");' 'if(phoneTest())nativeSetenv("UFG_METRICS","1");'
Write-Output 'PASS: identical opt-in CPU scopes/asynchronous GPU timers installed; no glFinish profiling enabled.'
