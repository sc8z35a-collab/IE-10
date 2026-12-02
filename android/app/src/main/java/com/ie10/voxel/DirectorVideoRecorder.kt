package com.ie10.voxel

import android.content.ContentValues
import android.content.Context
import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaFormat
import android.media.MediaMuxer
import android.net.Uri
import android.os.Environment
import android.os.ParcelFileDescriptor
import android.provider.MediaStore
import android.util.Log
import android.view.Surface
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread

/**
 * Hardware-accelerated 60fps H.264 + 48kHz Stereo AAC MP4 Director Video Recorder.
 * Vulkan blits directly into MediaCodec's InputSurface (zero CPU readback), while
 * NativeSynthAudio streams synchronized stereo PCM into the AAC encoder, muxed to Movies/IE-10/.
 */
class DirectorVideoRecorder(private val context: Context) {

  private val running = AtomicBoolean(false)
  private val muxLock = Any()

  private var videoCodec: MediaCodec? = null
  private var audioCodec: MediaCodec? = null
  private var inputSurface: Surface? = null
  private var muxer: MediaMuxer? = null
  private var pfd: ParcelFileDescriptor? = null
  private var mediaUri: Uri? = null

  private var videoTrackIndex = -1
  private var audioTrackIndex = -1
  private var muxerStarted = false
  private var startTimeMs = 0L

  private var videoThread: Thread? = null
  private var audioThread: Thread? = null

  val isRecording: Boolean
    get() = running.get()

  val elapsedSeconds: Int
    get() = if (running.get()) ((System.currentTimeMillis() - startTimeMs) / 1000L).toInt() else 0

  fun start(width: Int = 1280, height: Int = 592): Result<String> {
    if (running.get()) return Result.failure(IllegalStateException("Already recording"))
    val encW = (width / 16) * 16
    val encH = (height / 16) * 16

    return try {
      val stamp = SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(Date())
      val displayName = "IE10_DirectorCut_${stamp}.mp4"

      val values = ContentValues().apply {
        put(MediaStore.Video.Media.DISPLAY_NAME, displayName)
        put(MediaStore.Video.Media.MIME_TYPE, "video/mp4")
        put(MediaStore.Video.Media.RELATIVE_PATH, "${Environment.DIRECTORY_MOVIES}/IE-10")
        put(MediaStore.Video.Media.IS_PENDING, 1)
      }
      val uri = context.contentResolver.insert(MediaStore.Video.Media.EXTERNAL_CONTENT_URI, values)
        ?: return Result.failure(RuntimeException("MediaStore insert failed"))
      mediaUri = uri
      val fd = context.contentResolver.openFileDescriptor(uri, "rw")
        ?: return Result.failure(RuntimeException("Cannot open MP4 descriptor"))
      pfd = fd
      muxer = MediaMuxer(fd.fileDescriptor, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)

      // 1. Configure Hardware H.264 Video Encoder (Surface Input)
      val vFormat = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, encW, encH).apply {
        setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface)
        setInteger(MediaFormat.KEY_BIT_RATE, 14_000_000)
        setInteger(MediaFormat.KEY_FRAME_RATE, 60)
        setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 1)
      }
      val vc = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_VIDEO_AVC)
      vc.configure(vFormat, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
      val surf = vc.createInputSurface()
      vc.start()
      videoCodec = vc
      inputSurface = surf

      // 2. Configure 48kHz Stereo AAC-LC Audio Encoder
      val aFormat = MediaFormat.createAudioFormat(MediaFormat.MIMETYPE_AUDIO_AAC, 48000, 2).apply {
        setInteger(MediaFormat.KEY_AAC_PROFILE, MediaCodecInfo.CodecProfileLevel.AACObjectLC)
        setInteger(MediaFormat.KEY_BIT_RATE, 192_000)
        setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, 16384)
      }
      val ac = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_AUDIO_AAC)
      ac.configure(aFormat, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
      ac.start()
      audioCodec = ac

      // 3. Attach Vulkan Direct-Blit Swapchain to MediaCodec InputSurface
      if (!NativeEngine.attachRecordingSurface(surf, encW, encH)) {
        cleanupInternal(deletePending = true)
        return Result.failure(RuntimeException("Vulkan recording swapchain attach failed"))
      }

      videoTrackIndex = -1
      audioTrackIndex = -1
      muxerStarted = false
      startTimeMs = System.currentTimeMillis()
      running.set(true)

      videoThread = thread(name = "IE10-RecVideo") { drainVideoLoop() }
      audioThread = thread(name = "IE10-RecAudio") { encodeAndDrainAudioLoop() }
      Result.success("Movies/IE-10/$displayName")
    } catch (e: Exception) {
      Log.e(TAG, "Failed to start recording", e)
      cleanupInternal(deletePending = true)
      Result.failure(e)
    }
  }

  fun stop(): String? {
    if (!running.compareAndSet(true, false)) return null
    try {
      NativeEngine.detachRecordingSurface()
      videoCodec?.signalEndOfInputStream()
    } catch (e: Exception) {
      Log.w(TAG, "signalEndOfInputStream warning", e)
    }
    try { videoThread?.join(2500) } catch (_: InterruptedException) {}
    try { audioThread?.join(2500) } catch (_: InterruptedException) {}
    videoThread = null
    audioThread = null

    val savedUri = mediaUri
    cleanupInternal(deletePending = false)
    return savedUri?.toString()
  }

  private fun maybeStartMuxerLocked() {
    if (!muxerStarted && videoTrackIndex >= 0 && audioTrackIndex >= 0) {
      muxer?.start()
      muxerStarted = true
    }
  }

  private fun drainVideoLoop() {
    val vc = videoCodec ?: return
    val info = MediaCodec.BufferInfo()
    val startNs = System.nanoTime()
    while (true) {
      val idx = try {
        vc.dequeueOutputBuffer(info, 15_000)
      } catch (_: Exception) {
        break
      }
      if (idx == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
        synchronized(muxLock) {
          if (videoTrackIndex < 0) {
            videoTrackIndex = muxer?.addTrack(vc.outputFormat) ?: -1
            maybeStartMuxerLocked()
          }
        }
      } else if (idx >= 0) {
        val buf = vc.getOutputBuffer(idx)
        if (buf != null && info.size > 0 && (info.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG) == 0) {
          if (info.presentationTimeUs <= 0L) {
            info.presentationTimeUs = (System.nanoTime() - startNs) / 1000L
          }
          synchronized(muxLock) {
            if (muxerStarted && videoTrackIndex >= 0) {
              buf.position(info.offset)
              buf.limit(info.offset + info.size)
              muxer?.writeSampleData(videoTrackIndex, buf, info)
            }
          }
        }
        vc.releaseOutputBuffer(idx, false)
        if ((info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) break
      } else if (!running.get()) {
        // Wait briefly for EOS
        break
      }
    }
  }

  private fun encodeAndDrainAudioLoop() {
    val ac = audioCodec ?: return
    val pcmShorts = ShortArray(2048) // 1024 stereo frames
    val byteScratch = ByteArray(4096)
    val info = MediaCodec.BufferInfo()
    var totalAudioFrames = 0L
    var eosSent = false

    while (true) {
      if (!eosSent) {
        val inIdx = try { ac.dequeueInputBuffer(10_000) } catch (_: Exception) { -1 }
        if (inIdx >= 0) {
          val inBuf = ac.getInputBuffer(inIdx)
          if (!running.get()) {
            val ptsUs = (totalAudioFrames * 1_000_000L) / 48000L
            ac.queueInputBuffer(inIdx, 0, 0, ptsUs, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
            eosSent = true
          } else if (inBuf != null) {
            val popped = NativeEngine.popAudioPcm(pcmShorts)
            if (popped > 0) {
              val byteCount = popped * 2
              ByteBuffer.wrap(byteScratch, 0, byteCount).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().put(pcmShorts, 0, popped)
              inBuf.clear()
              inBuf.put(byteScratch, 0, byteCount)
              val ptsUs = (totalAudioFrames * 1_000_000L) / 48000L
              ac.queueInputBuffer(inIdx, 0, byteCount, ptsUs, 0)
              totalAudioFrames += (popped / 2).toLong()
            } else {
              ac.queueInputBuffer(inIdx, 0, 0, (totalAudioFrames * 1_000_000L) / 48000L, 0)
              Thread.sleep(6)
            }
          }
        }
      }

      val outIdx = try { ac.dequeueOutputBuffer(info, 5_000) } catch (_: Exception) { break }
      if (outIdx == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
        synchronized(muxLock) {
          if (audioTrackIndex < 0) {
            audioTrackIndex = muxer?.addTrack(ac.outputFormat) ?: -1
            maybeStartMuxerLocked()
          }
        }
      } else if (outIdx >= 0) {
        val outBuf = ac.getOutputBuffer(outIdx)
        if (outBuf != null && info.size > 0 && (info.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG) == 0) {
          synchronized(muxLock) {
            if (muxerStarted && audioTrackIndex >= 0) {
              outBuf.position(info.offset)
              outBuf.limit(info.offset + info.size)
              muxer?.writeSampleData(audioTrackIndex, outBuf, info)
            }
          }
        }
        ac.releaseOutputBuffer(outIdx, false)
        if ((info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) break
      } else if (eosSent) {
        break
      }
    }
  }

  private fun cleanupInternal(deletePending: Boolean) {
    try { videoCodec?.stop() } catch (_: Exception) {}
    try { videoCodec?.release() } catch (_: Exception) {}
    videoCodec = null

    try { audioCodec?.stop() } catch (_: Exception) {}
    try { audioCodec?.release() } catch (_: Exception) {}
    audioCodec = null

    try { inputSurface?.release() } catch (_: Exception) {}
    inputSurface = null

    synchronized(muxLock) {
      if (muxerStarted) {
        try { muxer?.stop() } catch (_: Exception) {}
      }
      try { muxer?.release() } catch (_: Exception) {}
      muxer = null
      muxerStarted = false
    }

    try { pfd?.close() } catch (_: Exception) {}
    pfd = null

    val uri = mediaUri
    mediaUri = null
    if (uri != null) {
      if (deletePending) {
        try { context.contentResolver.delete(uri, null, null) } catch (_: Exception) {}
      } else {
        val done = ContentValues().apply { put(MediaStore.Video.Media.IS_PENDING, 0) }
        try { context.contentResolver.update(uri, done, null, null) } catch (_: Exception) {}
      }
    }
  }

  companion object {
    private const val TAG = "IE10Recorder"
  }
}
