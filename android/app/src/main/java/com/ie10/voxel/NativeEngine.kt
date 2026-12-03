package com.ie10.voxel

import android.view.Surface

object NativeEngine {
  init {
    System.loadLibrary("ie10_vulkan")
  }

  @JvmStatic external fun onSurfaceCreated(surface: Surface)
  @JvmStatic external fun onSurfaceChanged(surface: Surface, width: Int, height: Int)
  @JvmStatic external fun onSurfaceDestroyed()

  @JvmStatic external fun setEpisode(episode: Int)
  @JvmStatic external fun getEpisode(): Int

  @JvmStatic external fun setPlaying(playing: Boolean)
  @JvmStatic external fun isPlaying(): Boolean
  @JvmStatic external fun seekTo(seconds: Float)
  @JvmStatic external fun getTimelineSec(): Float
  @JvmStatic external fun setPlaybackSpeed(speed: Float)
  @JvmStatic external fun setMuted(muted: Boolean)

  /** mode: 0 = Cinematic, 1 = Stand/FighterCam (charIndex 0..9 in Ep1, 0..10 in Ep2), 2 = Free Orbit */
  @JvmStatic external fun setCameraMode(mode: Int, charIndex: Int)
  @JvmStatic external fun onTouchDrag(dxNorm: Float, dyNorm: Float)
  @JvmStatic external fun onTouchPinch(scaleFactor: Float)

  @JvmStatic external fun attachRecordingSurface(surface: Surface, width: Int, height: Int): Boolean
  @JvmStatic external fun detachRecordingSurface()
  @JvmStatic external fun popAudioPcm(dst: ShortArray): Int

  @JvmStatic external fun getTelemetrySummary(): String
}
