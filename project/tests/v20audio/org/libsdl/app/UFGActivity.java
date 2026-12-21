// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
public final class UFGActivity extends android.content.Context {
  public final android.media.AudioManager audio = new android.media.AudioManager();
  public final android.content.res.AssetManager assets = new android.content.res.AssetManager();
  public Object getSystemService(String name) {
    return audio;
  }
  public android.content.res.AssetManager getAssets() {
    return assets;
  }
}
