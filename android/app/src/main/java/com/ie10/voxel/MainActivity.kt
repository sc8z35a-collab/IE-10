package com.ie10.voxel

import android.app.Activity
import android.content.pm.ActivityInfo
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.TextUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import java.util.Locale
import kotlin.math.abs

class MainActivity : Activity(), SurfaceHolder.Callback {

  private lateinit var metaEp2: StoryMeta
  private lateinit var metaEp1: StoryMeta
  private var currentEpisode = 2
  private val meta: StoryMeta get() = if (currentEpisode == 2) metaEp2 else metaEp1

  private lateinit var recorder: DirectorVideoRecorder
  private lateinit var surfaceView: SurfaceView

  // Overlays & HUD Widgets
  private lateinit var titleOverlay: LinearLayout
  private lateinit var titleEyebrow: TextView
  private lateinit var titleHeading: TextView
  private lateinit var titleSubheading: TextView
  private lateinit var titleEp2Btn: TextView
  private lateinit var titleEp1Btn: TextView
  private lateinit var titleStartBtn: TextView
  private lateinit var titleGpuBadge: TextView
  private lateinit var endOverlay: LinearLayout
  private lateinit var endSwitchEpBtn: TextView
  private lateinit var hudContainer: FrameLayout
  private lateinit var topBar: LinearLayout
  private lateinit var bottomDock: LinearLayout

  private lateinit var topEpSwitchBtn: TextView
  private lateinit var actCodeBadge: TextView
  private lateinit var actTitleText: TextView
  private lateinit var timecodeText: TextView
  private lateinit var telemetryText: TextView
  private lateinit var recButton: TextView

  private lateinit var actBannerCard: LinearLayout
  private lateinit var actBannerCode: TextView
  private lateinit var actBannerTitle: TextView
  private lateinit var actBannerSub: TextView

  private lateinit var eyeCatchCard: LinearLayout
  private lateinit var eyeCatchFaction: TextView
  private lateinit var eyeCatchName: TextView
  private lateinit var eyeCatchStand: TextView
  private lateinit var eyeCatchAbility: TextView

  private lateinit var subtitleBox: LinearLayout
  private lateinit var subtitleSpeaker: TextView
  private lateinit var subtitleBody: TextView

  private lateinit var playPauseBtn: TextView
  private lateinit var muteBtn: TextView
  private lateinit var seekBar: SeekBar
  private lateinit var stageJumpRow: LinearLayout
  private lateinit var camRow: LinearLayout

  private val speedButtons = mutableListOf<Pair<Float, TextView>>()
  private val camButtons = mutableListOf<Pair<Pair<Int, Int>, TextView>>() // (mode, charIdx) -> btn
  private val actJumpButtons = mutableListOf<Pair<Int, TextView>>()

  private val uiHandler = Handler(Looper.getMainLooper())
  private var startedStory = false
  private var hudVisible = true
  private var muted = false
  private var currentSpeed = 1.0f
  private var currentCamMode = 0
  private var currentStandIdx = -1
  private var lastShownActIdx = -1
  private var actBannerHideAtMs = 0L
  private var userSeeking = false

  // Touch Gesture Tracking
  private lateinit var scaleDetector: ScaleGestureDetector
  private var lastTouchX = 0f
  private var lastTouchY = 0f
  private var touchDownX = 0f
  private var touchDownY = 0f
  private var touchMoved = false
  private var isPinching = false

  private val uiTick = object : Runnable {
    override fun run() {
      updateHud()
      uiHandler.postDelayed(this, 66L) // ~15Hz UI sync (zero impact on Vulkan render thread)
    }
  }

  override fun onCreate(savedInstanceState: Bundle?) {
    super.onCreate(savedInstanceState)
    requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
    window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    window.attributes = window.attributes.apply {
      layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
      preferredRefreshRate = 120f
    }

    metaEp2 = StoryMeta.load(this, "story_meta_ep2.json")
    metaEp1 = StoryMeta.load(this, "story_meta.json")
    currentEpisode = 2
    NativeEngine.setEpisode(2)

    recorder = DirectorVideoRecorder(this)
    scaleDetector = ScaleGestureDetector(this, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
      override fun onScaleBegin(detector: ScaleGestureDetector): Boolean {
        isPinching = true
        return true
      }
      override fun onScale(detector: ScaleGestureDetector): Boolean {
        NativeEngine.onTouchPinch(detector.scaleFactor)
        return true
      }
      override fun onScaleEnd(detector: ScaleGestureDetector) {
        isPinching = false
      }
    })

    setContentView(buildRootLayout())
    applyImmersiveFullscreen()
  }

  override fun onResume() {
    super.onResume()
    applyImmersiveFullscreen()
    uiHandler.post(uiTick)
  }

  override fun onPause() {
    super.onPause()
    uiHandler.removeCallbacks(uiTick)
    if (recorder.isRecording) {
      recorder.stop()
      refreshRecButton()
    }
    NativeEngine.setPlaying(false)
  }

  override fun onWindowFocusChanged(hasFocus: Boolean) {
    super.onWindowFocusChanged(hasFocus)
    if (hasFocus) applyImmersiveFullscreen()
  }

  private fun applyImmersiveFullscreen() {
    window.setDecorFitsSystemWindows(false)
    window.insetsController?.let { ctrl ->
      ctrl.hide(WindowInsets.Type.statusBars() or WindowInsets.Type.navigationBars())
      ctrl.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
    }
  }

  // SurfaceHolder.Callback -> Native Vulkan 1.3 Engine
  override fun surfaceCreated(holder: SurfaceHolder) {
    NativeEngine.onSurfaceCreated(holder.surface)
  }

  override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
    NativeEngine.onSurfaceChanged(holder.surface, width, height)
  }

  override fun surfaceDestroyed(holder: SurfaceHolder) {
    if (recorder.isRecording) {
      recorder.stop()
    }
    NativeEngine.onSurfaceDestroyed()
  }

  private fun dp(v: Int): Int = TypedValue.applyDimension(
    TypedValue.COMPLEX_UNIT_DIP, v.toFloat(), resources.displayMetrics
  ).toInt()

  private fun makePanelBg(fillColor: Int, strokeColor: Int, radiusDp: Int = 8, strokeDp: Int = 1): GradientDrawable {
    return GradientDrawable().apply {
      setColor(fillColor)
      cornerRadius = dp(radiusDp).toFloat()
      if (strokeDp > 0) setStroke(dp(strokeDp), strokeColor)
    }
  }

  private fun makeChip(label: String, onClick: () -> Unit): TextView {
    return TextView(this).apply {
      text = label
      setTextColor(COLOR_IVORY)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f)
      typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
      setPadding(dp(10), dp(5), dp(10), dp(5))
      background = makePanelBg(0xD8141418.toInt(), 0x44F4F1EA.toInt(), 5, 1)
      setOnClickListener { onClick() }
    }
  }

  private fun buildRootLayout(): View {
    val root = FrameLayout(this).apply {
      setBackgroundColor(COLOR_OBSIDIAN)
    }

    // 1. Fullscreen Native Vulkan 1.3 SurfaceView
    surfaceView = SurfaceView(this).apply {
      holder.addCallback(this@MainActivity)
      setOnTouchListener { _, ev -> handleSurfaceTouch(ev) }
    }
    root.addView(surfaceView, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT
    ))

    // 2. Interactive Cinema HUD Container (hidden on Title screen)
    hudContainer = FrameLayout(this).apply { visibility = View.GONE }
    root.addView(hudContainer, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT
    ))

    // Top Cinema Telemetry & Stage/Act Header Bar
    topBar = LinearLayout(this).apply {
      orientation = LinearLayout.HORIZONTAL
      gravity = Gravity.CENTER_VERTICAL
      setPadding(dp(14), dp(9), dp(14), dp(9))
      background = GradientDrawable(
        GradientDrawable.Orientation.TOP_BOTTOM,
        intArrayOf(0xD809090B.toInt(), 0x0009090B)
      )
    }

    topEpSwitchBtn = makeChip("EP2 ⇄ EP1") {
      val nextEp = if (currentEpisode == 2) 1 else 2
      selectEpisode(nextEp, autoStart = startedStory)
    }.apply {
      background = makePanelBg(0xCC1B2434.toInt(), COLOR_CYAN, 4, 1)
      setTextColor(COLOR_IVORY)
      setPadding(dp(8), dp(3), dp(8), dp(3))
    }
    topBar.addView(topEpSwitchBtn, LinearLayout.LayoutParams(
      LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT
    ).apply { marginEnd = dp(6) })

    actCodeBadge = TextView(this).apply {
      text = "ST 01"
      setTextColor(COLOR_OBSIDIAN)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f)
      typeface = Typeface.DEFAULT_BOLD
      setPadding(dp(8), dp(3), dp(8), dp(3))
      background = makePanelBg(COLOR_GOLD, COLOR_GOLD, 4, 0)
    }
    topBar.addView(actCodeBadge)

    actTitleText = TextView(this).apply {
      text = meta.acts.first().title
      setTextColor(COLOR_IVORY)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
      typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
      maxLines = 1
      ellipsize = TextUtils.TruncateAt.END
      setPadding(dp(8), 0, dp(8), 0)
    }
    topBar.addView(actTitleText, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))

    telemetryText = TextView(this).apply {
      text = "EP2 · VULKAN 1.3 · PBR 512 · SHAKE 0.0"
      setTextColor(0xCCF4F1EA.toInt())
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 9.2f)
      typeface = Typeface.MONOSPACE
      setPadding(dp(8), dp(4), dp(8), dp(4))
      background = makePanelBg(0xAA0C0C10.toInt(), 0x33D9A74A.toInt(), 4, 1)
    }
    topBar.addView(telemetryText)

    timecodeText = TextView(this).apply {
      text = "00:00 / 06:00"
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f)
      typeface = Typeface.MONOSPACE
      setPadding(dp(8), 0, dp(8), 0)
    }
    topBar.addView(timecodeText)

    recButton = makeChip("● 録画 MP4") { toggleRecording() }.apply {
      background = makePanelBg(0xCC281010.toInt(), COLOR_VERMILION, 5, 1)
      setTextColor(COLOR_IVORY)
    }
    topBar.addView(recButton)

    hudContainer.addView(topBar, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.TOP
    ))

    // Center-Top Stage / Act Transition Banner
    actBannerCard = LinearLayout(this).apply {
      orientation = LinearLayout.VERTICAL
      gravity = Gravity.CENTER_HORIZONTAL
      setPadding(dp(24), dp(12), dp(24), dp(12))
      background = makePanelBg(0xE009090B.toInt(), COLOR_GOLD, 6, 1)
      visibility = View.GONE
    }
    actBannerCode = TextView(this).apply {
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f)
      typeface = Typeface.MONOSPACE
      letterSpacing = 0.25f
    }
    actBannerTitle = TextView(this).apply {
      setTextColor(COLOR_IVORY)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 18f)
      typeface = Typeface.create("serif", Typeface.BOLD)
    }
    actBannerSub = TextView(this).apply {
      setTextColor(0xCCF4F1EA.toInt())
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f)
    }
    actBannerCard.addView(actBannerCode)
    actBannerCard.addView(actBannerTitle)
    actBannerCard.addView(actBannerSub)
    hudContainer.addView(actBannerCard, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.TOP or Gravity.CENTER_HORIZONTAL
    ).apply { topMargin = dp(58) })

    // Left-Side Fighter / Character Eye-Catch Card
    eyeCatchCard = LinearLayout(this).apply {
      orientation = LinearLayout.VERTICAL
      setPadding(dp(14), dp(10), dp(14), dp(10))
      background = makePanelBg(0xDF0B0B0F.toInt(), COLOR_GOLD, 6, 2)
      visibility = View.GONE
    }
    eyeCatchFaction = TextView(this).apply {
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 9.5f)
      typeface = Typeface.MONOSPACE
    }
    eyeCatchName = TextView(this).apply {
      setTextColor(COLOR_IVORY)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 17f)
      typeface = Typeface.create("serif", Typeface.BOLD)
    }
    eyeCatchStand = TextView(this).apply {
      setTextColor(COLOR_VERMILION)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
      typeface = Typeface.DEFAULT_BOLD
    }
    eyeCatchAbility = TextView(this).apply {
      setTextColor(0xDDF4F1EA.toInt())
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f)
      maxWidth = dp(280)
    }
    eyeCatchCard.addView(eyeCatchFaction)
    eyeCatchCard.addView(eyeCatchName)
    eyeCatchCard.addView(eyeCatchStand)
    eyeCatchCard.addView(eyeCatchAbility)
    hudContainer.addView(eyeCatchCard, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.START or Gravity.CENTER_VERTICAL
    ).apply { marginStart = dp(18) })

    // Japanese Cinema Subtitles Box (above Bottom Dock)
    subtitleBox = LinearLayout(this).apply {
      orientation = LinearLayout.VERTICAL
      gravity = Gravity.CENTER_HORIZONTAL
      setPadding(dp(18), dp(7), dp(18), dp(7))
      background = makePanelBg(0xC809090B.toInt(), 0x44D9A74A.toInt(), 6, 1)
      visibility = View.GONE
    }
    subtitleSpeaker = TextView(this).apply {
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f)
      typeface = Typeface.DEFAULT_BOLD
    }
    subtitleBody = TextView(this).apply {
      setTextColor(COLOR_IVORY)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 13.5f)
      gravity = Gravity.CENTER
      maxWidth = dp(640)
    }
    subtitleBox.addView(subtitleSpeaker)
    subtitleBox.addView(subtitleBody)
    root.addView(subtitleBox, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL
    ).apply { bottomMargin = dp(114) })

    // Bottom Cinema Director Dock (Scrub bar + Stage 01..12 / Act I..V + Speed + Fighter-Cam Dock)
    bottomDock = LinearLayout(this).apply {
      orientation = LinearLayout.VERTICAL
      setPadding(dp(14), dp(8), dp(14), dp(8))
      background = GradientDrawable(
        GradientDrawable.Orientation.BOTTOM_TOP,
        intArrayOf(0xEB09090B.toInt(), 0x9909090B.toInt(), 0x0009090B)
      )
    }

    // Row 1: Play/Pause + Scrub SeekBar + Scrollable Stage/Act Jump Chips + Mute + Hide HUD
    val row1 = LinearLayout(this).apply {
      orientation = LinearLayout.HORIZONTAL
      gravity = Gravity.CENTER_VERTICAL
    }
    playPauseBtn = makeChip("一時停止") {
      val next = !NativeEngine.isPlaying()
      NativeEngine.setPlaying(next)
      playPauseBtn.text = if (next) "一時停止" else "再生"
    }
    row1.addView(playPauseBtn)

    seekBar = SeekBar(this).apply {
      max = 3600 // 0.1s resolution across 360.0s
      setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
        override fun onProgressChanged(sb: SeekBar?, progress: Int, fromUser: Boolean) {
          if (fromUser) NativeEngine.seekTo(progress / 10f)
        }
        override fun onStartTrackingTouch(sb: SeekBar?) { userSeeking = true }
        override fun onStopTrackingTouch(sb: SeekBar?) { userSeeking = false }
      })
    }
    row1.addView(seekBar, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f).apply {
      marginStart = dp(8); marginEnd = dp(8)
    })

    val stageScroll = HorizontalScrollView(this).apply { isHorizontalScrollBarEnabled = false }
    stageJumpRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
    stageScroll.addView(stageJumpRow)
    row1.addView(stageScroll, LinearLayout.LayoutParams(dp(260), LinearLayout.LayoutParams.WRAP_CONTENT).apply {
      marginEnd = dp(4)
    })

    muteBtn = makeChip("音声ON") {
      muted = !muted
      NativeEngine.setMuted(muted)
      muteBtn.text = if (muted) "ミュート" else "音声ON"
    }
    row1.addView(muteBtn, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply {
      marginStart = dp(4); marginEnd = dp(4)
    })

    val hideHudBtn = makeChip("HUD非表示") { setHudVisible(false) }
    row1.addView(hideHudBtn)
    bottomDock.addView(row1)

    // Row 2: Speed Selector + Scrollable Fighter / Stand-Cam Dock
    val row2 = LinearLayout(this).apply {
      orientation = LinearLayout.HORIZONTAL
      gravity = Gravity.CENTER_VERTICAL
      setPadding(0, dp(6), 0, 0)
    }

    val btLabel = TextView(this).apply {
      text = "速度:"
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f)
      setPadding(0, 0, dp(6), 0)
    }
    row2.addView(btLabel)

    listOf(0.25f to "0.25x", 0.5f to "0.5x", 1.0f to "1.0x", 2.0f to "2.0x").forEach { (spd, lbl) ->
      val btn = makeChip(lbl) {
        currentSpeed = spd
        NativeEngine.setPlaybackSpeed(spd)
        refreshSpeedChips()
      }
      speedButtons.add(spd to btn)
      row2.addView(btn, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply {
        marginEnd = dp(4)
      })
    }

    val camScroll = HorizontalScrollView(this).apply { isHorizontalScrollBarEnabled = false }
    camRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
    camScroll.addView(camRow)
    row2.addView(camScroll, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f).apply {
      marginStart = dp(8)
    })
    bottomDock.addView(row2)

    hudContainer.addView(bottomDock, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM
    ))

    // 3. Cinema Title Screen Overlay (visible at launch over live Vulkan 1.3 3D stage)
    titleOverlay = LinearLayout(this).apply {
      orientation = LinearLayout.VERTICAL
      gravity = Gravity.CENTER
      setBackgroundColor(0x9909090B.toInt())
      setPadding(dp(28), dp(20), dp(28), dp(20))
    }

    // Episode Selector Toggle Row on Title Screen
    val epRow = LinearLayout(this).apply {
      orientation = LinearLayout.HORIZONTAL
      gravity = Gravity.CENTER
      setPadding(0, 0, 0, dp(10))
    }
    titleEp2Btn = makeChip("第二話：鋼鉄の断層（12ステージ・6連続戦闘）") {
      selectEpisode(2, autoStart = false)
    }.apply { setPadding(dp(14), dp(7), dp(14), dp(7)) }
    titleEp1Btn = makeChip("第一話：村奥の審判（ボクセル版）") {
      selectEpisode(1, autoStart = false)
    }.apply { setPadding(dp(14), dp(7), dp(14), dp(7)) }
    epRow.addView(titleEp2Btn, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply { marginEnd = dp(10) })
    epRow.addView(titleEp1Btn)
    titleOverlay.addView(epRow)

    titleEyebrow = TextView(this).apply {
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f)
      typeface = Typeface.MONOSPACE
      letterSpacing = 0.20f
    }
    titleOverlay.addView(titleEyebrow)

    titleHeading = TextView(this).apply {
      setTextColor(COLOR_IVORY)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 32f)
      typeface = Typeface.create("serif", Typeface.BOLD)
      setPadding(0, dp(5), 0, dp(4))
    }
    titleOverlay.addView(titleHeading)

    titleSubheading = TextView(this).apply {
      setTextColor(0xDDF4F1EA.toInt())
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 12.5f)
      gravity = Gravity.CENTER
      setPadding(0, 0, 0, dp(10))
    }
    titleOverlay.addView(titleSubheading)

    titleGpuBadge = TextView(this).apply {
      text = "INITIALIZING VULKAN 1.3 ENGINE..."
      setTextColor(0xCCF4F1EA.toInt())
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 9.8f)
      typeface = Typeface.MONOSPACE
      setPadding(dp(12), dp(5), dp(12), dp(5))
      background = makePanelBg(0xCC111116.toInt(), 0x55D9A74A.toInt(), 4, 1)
    }
    titleOverlay.addView(titleGpuBadge)

    titleStartBtn = TextView(this).apply {
      setTextColor(COLOR_OBSIDIAN)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
      typeface = Typeface.DEFAULT_BOLD
      setPadding(dp(28), dp(12), dp(28), dp(12))
      background = makePanelBg(COLOR_GOLD, COLOR_IVORY, 6, 1)
      setOnClickListener { startStoryPlayback() }
    }
    titleOverlay.addView(titleStartBtn, LinearLayout.LayoutParams(
      LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT
    ).apply { topMargin = dp(16) })
    root.addView(titleOverlay, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT
    ))

    // 4. End Screen Overlay (FIN · 06:00)
    endOverlay = LinearLayout(this).apply {
      orientation = LinearLayout.VERTICAL
      gravity = Gravity.CENTER
      setBackgroundColor(0xBB09090B.toInt())
      visibility = View.GONE
    }
    endOverlay.addView(TextView(this).apply {
      text = "FIN · 06:00"
      setTextColor(COLOR_GOLD)
      setTextSize(TypedValue.COMPLEX_UNIT_SP, 28f)
      typeface = Typeface.create("serif", Typeface.BOLD)
    })
    val endBtnRow = LinearLayout(this).apply {
      orientation = LinearLayout.HORIZONTAL
      setPadding(0, dp(16), 0, 0)
    }
    val replayBtn = makeChip("最初から再生") {
      endOverlay.visibility = View.GONE
      NativeEngine.seekTo(0f)
      NativeEngine.setCameraMode(0, -1)
      currentCamMode = 0; currentStandIdx = -1; refreshCamChips()
      NativeEngine.setPlaying(true)
      playPauseBtn.text = "一時停止"
    }.apply {
      background = makePanelBg(COLOR_GOLD, COLOR_GOLD, 6, 0)
      setTextColor(COLOR_OBSIDIAN)
      setPadding(dp(18), dp(10), dp(18), dp(10))
    }
    endSwitchEpBtn = makeChip("第一話を再生") {
      val nextEp = if (currentEpisode == 2) 1 else 2
      selectEpisode(nextEp, autoStart = true)
    }.apply {
      background = makePanelBg(0xCC1B2434.toInt(), COLOR_CYAN, 6, 1)
      setPadding(dp(18), dp(10), dp(18), dp(10))
    }
    val inspectBtn = makeChip("フリー360°で鑑賞") {
      endOverlay.visibility = View.GONE
      currentCamMode = 2; currentStandIdx = -1
      NativeEngine.setCameraMode(2, -1)
      refreshCamChips()
    }.apply { setPadding(dp(18), dp(10), dp(18), dp(10)) }
    endBtnRow.addView(replayBtn, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply { marginEnd = dp(10) })
    endBtnRow.addView(endSwitchEpBtn, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT).apply { marginEnd = dp(10) })
    endBtnRow.addView(inspectBtn)
    endOverlay.addView(endBtnRow)
    root.addView(endOverlay, FrameLayout.LayoutParams(
      FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT
    ))

    rebuildEpisodeDocks()
    refreshEpisodeVisuals()
    refreshSpeedChips()
    refreshCamChips()
    return root
  }

  private fun selectEpisode(ep: Int, autoStart: Boolean) {
    currentEpisode = if (ep == 1) 1 else 2
    currentCamMode = 0
    currentStandIdx = -1
    lastShownActIdx = -1
    endOverlay.visibility = View.GONE
    actBannerCard.visibility = View.GONE
    eyeCatchCard.visibility = View.GONE
    subtitleBox.visibility = View.GONE

    NativeEngine.setEpisode(currentEpisode)
    rebuildEpisodeDocks()
    refreshEpisodeVisuals()
    refreshCamChips()

    if (autoStart) {
      startStoryPlayback()
    } else {
      NativeEngine.setPlaying(false)
      playPauseBtn.text = "再生"
    }
  }

  private fun rebuildEpisodeDocks() {
    stageJumpRow.removeAllViews()
    actJumpButtons.clear()
    meta.acts.forEach { act ->
      val shortLbl = act.code.replace("ACT ", "").replace("ST ", "")
      val b = makeChip(shortLbl) {
        NativeEngine.seekTo(act.start + 0.25f)
        endOverlay.visibility = View.GONE
      }.apply {
        setPadding(dp(8), dp(4), dp(8), dp(4))
      }
      actJumpButtons.add(act.index to b)
      stageJumpRow.addView(b, LinearLayout.LayoutParams(
        LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT
      ).apply { marginEnd = dp(4) })
    }

    camRow.removeAllViews()
    camButtons.clear()
    fun addCamChip(label: String, mode: Int, charIdx: Int) {
      val btn = makeChip(label) {
        currentCamMode = mode
        currentStandIdx = charIdx
        NativeEngine.setCameraMode(mode, charIdx)
        refreshCamChips()
      }
      camButtons.add((mode to charIdx) to btn)
      camRow.addView(btn, LinearLayout.LayoutParams(
        LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT
      ).apply { marginStart = dp(4) })
    }
    addCamChip("シネマ(揺れ0)", 0, -1)
    addCamChip("フリー360°", 2, -1)
    meta.characters.forEach { ch ->
      addCamChip(ch.nameJa, 1, ch.index)
    }
  }

  private fun refreshEpisodeVisuals() {
    val isEp2 = (currentEpisode == 2)
    titleEp2Btn.background = makePanelBg(
      if (isEp2) COLOR_GOLD else 0xD8141418.toInt(),
      if (isEp2) COLOR_IVORY else 0x44F4F1EA.toInt(), 5, 1
    )
    titleEp2Btn.setTextColor(if (isEp2) COLOR_OBSIDIAN else COLOR_IVORY)

    titleEp1Btn.background = makePanelBg(
      if (!isEp2) COLOR_GOLD else 0xD8141418.toInt(),
      if (!isEp2) COLOR_IVORY else 0x44F4F1EA.toInt(), 5, 1
    )
    titleEp1Btn.setTextColor(if (!isEp2) COLOR_OBSIDIAN else COLOR_IVORY)

    if (isEp2) {
      titleEyebrow.text = "EPISODE 2 · VULKAN 1.3 PBR · 12 STAGES · 6 REAL-TIME BATTLES · ZERO SHAKE"
      titleHeading.text = "IE-10 第二話：鋼鉄の断層"
      titleSubheading.text = "12ステージ踏破・6連続リアルタイム非ターン戦闘・構造連鎖物理破壊・512px PBR（カメラ揺れ0.0）"
      titleStartBtn.text = "▶ 第二話を再生（6分間・横全画面）"
      topEpSwitchBtn.text = "EP2 ⇄ EP1"
      endSwitchEpBtn.text = "第一話を再生"
    } else {
      titleEyebrow.text = "EPISODE 1 · NATIVE VULKAN 1.3 · 6-MINUTE VOXEL CINEMATIC"
      titleHeading.text = "IE-10 第一話：村奥の審判"
      titleSubheading.text = "アソルト・メンション・西面・ぎーる乱掘・こにかん vs メメン＆四天王"
      titleStartBtn.text = "▶ 第一話を再生（6分間・横全画面）"
      topEpSwitchBtn.text = "EP1 ⇄ EP2"
      endSwitchEpBtn.text = "第二話を再生"
    }
    actCodeBadge.text = meta.acts.first().code
    actTitleText.text = meta.acts.first().title
  }

  private fun startStoryPlayback() {
    startedStory = true
    titleOverlay.visibility = View.GONE
    endOverlay.visibility = View.GONE
    hudContainer.visibility = View.VISIBLE
    hudVisible = true
    NativeEngine.seekTo(0f)
    NativeEngine.setPlaying(true)
    playPauseBtn.text = "一時停止"
    applyImmersiveFullscreen()
  }

  private fun setHudVisible(visible: Boolean) {
    hudVisible = visible
    topBar.visibility = if (visible) View.VISIBLE else View.GONE
    bottomDock.visibility = if (visible) View.VISIBLE else View.GONE
    val lp = subtitleBox.layoutParams as FrameLayout.LayoutParams
    lp.bottomMargin = dp(if (visible) 114 else 22)
    subtitleBox.layoutParams = lp
  }

  private fun handleSurfaceTouch(ev: MotionEvent): Boolean {
    if (!startedStory) return false
    scaleDetector.onTouchEvent(ev)
    when (ev.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        lastTouchX = ev.x; lastTouchY = ev.y
        touchDownX = ev.x; touchDownY = ev.y
        touchMoved = false
      }
      MotionEvent.ACTION_MOVE -> {
        if (!isPinching && ev.pointerCount == 1) {
          val dx = ev.x - lastTouchX
          val dy = ev.y - lastTouchY
          lastTouchX = ev.x; lastTouchY = ev.y
          if (abs(ev.x - touchDownX) > dp(8) || abs(ev.y - touchDownY) > dp(8)) {
            touchMoved = true
          }
          if (currentCamMode != 0) {
            val w = surfaceView.width.coerceAtLeast(1).toFloat()
            val h = surfaceView.height.coerceAtLeast(1).toFloat()
            NativeEngine.onTouchDrag(dx / w, dy / h)
          }
        }
      }
      MotionEvent.ACTION_UP -> {
        if (!touchMoved && !isPinching) {
          setHudVisible(!hudVisible)
        }
      }
    }
    return true
  }

  private fun toggleRecording() {
    if (recorder.isRecording) {
      val uri = recorder.stop()
      refreshRecButton()
      Toast.makeText(
        this,
        if (uri != null) "MP4録画を Movies/IE-10 へ保存しました" else "録画を終了しました",
        Toast.LENGTH_LONG
      ).show()
    } else {
      val res = recorder.start(1280, 592)
      refreshRecButton()
      res.onSuccess { path ->
        Toast.makeText(this, "60fps音声付き録画開始: $path", Toast.LENGTH_SHORT).show()
      }.onFailure { err ->
        Toast.makeText(this, "録画開始エラー: ${err.message}", Toast.LENGTH_LONG).show()
      }
    }
  }

  private fun refreshRecButton() {
    if (recorder.isRecording) {
      val s = recorder.elapsedSeconds
      recButton.text = String.format(Locale.US, "■ REC %02d:%02d", s / 60, s % 60)
      recButton.background = makePanelBg(COLOR_VERMILION, COLOR_IVORY, 5, 1)
    } else {
      recButton.text = "● 録画 MP4"
      recButton.background = makePanelBg(0xCC281010.toInt(), COLOR_VERMILION, 5, 1)
    }
  }

  private fun refreshSpeedChips() {
    speedButtons.forEach { (spd, btn) ->
      val active = abs(spd - currentSpeed) < 0.05f
      btn.background = makePanelBg(
        if (active) COLOR_GOLD else 0xD8141418.toInt(),
        if (active) COLOR_GOLD else 0x44F4F1EA.toInt(),
        5, 1
      )
      btn.setTextColor(if (active) COLOR_OBSIDIAN else COLOR_IVORY)
    }
  }

  private fun refreshCamChips() {
    camButtons.forEach { (pair, btn) ->
      val active = (pair.first == currentCamMode && pair.second == currentStandIdx)
      btn.background = makePanelBg(
        if (active) COLOR_VERMILION else 0xD8141418.toInt(),
        if (active) COLOR_GOLD else 0x44F4F1EA.toInt(),
        5, 1
      )
      btn.setTextColor(COLOR_IVORY)
    }
  }

  private fun refreshActJumpChips(activeIdx: Int) {
    actJumpButtons.forEach { (idx, btn) ->
      val active = (idx == activeIdx)
      btn.background = makePanelBg(
        if (active) COLOR_GOLD else 0xD8141418.toInt(),
        if (active) COLOR_IVORY else 0x44F4F1EA.toInt(),
        4, 1
      )
      btn.setTextColor(if (active) COLOR_OBSIDIAN else COLOR_IVORY)
    }
  }

  private fun updateHud() {
    val summary = NativeEngine.getTelemetrySummary()
    titleGpuBadge.text = summary
    telemetryText.text = summary
    if (!startedStory) return

    val t = NativeEngine.getTimelineSec()
    val mm = (t / 60f).toInt()
    val ss = (t % 60f).toInt()
    timecodeText.text = String.format(Locale.US, "%02d:%02d / 06:00", mm, ss)
    if (!userSeeking) seekBar.progress = (t * 10f).toInt().coerceIn(0, 3600)

    if (recorder.isRecording) refreshRecButton()

    // Active Stage / Act & Transition Banner
    val act = meta.activeAct(t)
    actCodeBadge.text = act.code
    actTitleText.text = act.title
    if (act.index != lastShownActIdx) {
      lastShownActIdx = act.index
      refreshActJumpChips(act.index)
      actBannerCode.text = act.code
      actBannerTitle.text = act.title
      actBannerSub.text = act.subtitle
      actBannerCard.visibility = View.VISIBLE
      actBannerHideAtMs = System.currentTimeMillis() + 3400L
    } else if (actBannerCard.visibility == View.VISIBLE && System.currentTimeMillis() > actBannerHideAtMs) {
      actBannerCard.visibility = View.GONE
    }

    // Active Eye-Catch Card
    val ec = meta.activeEyeCatch(t)
    if (ec != null) {
      eyeCatchFaction.text = ec.factionLabel
      eyeCatchName.text = "${ec.nameJa}  (${ec.nameEn})"
      eyeCatchStand.text = if (currentEpisode == 2) {
        "STYLE: ${ec.standNameJa} / ${ec.standNameEn}"
      } else {
        "STAND: ${ec.standNameJa} / ${ec.standNameEn}"
      }
      eyeCatchAbility.text = ec.standAbilityJa
      val strokeCol = try { Color.parseColor(ec.accentHex) } catch (_: Exception) { COLOR_GOLD }
      eyeCatchCard.background = makePanelBg(0xE209090B.toInt(), strokeCol, 6, 2)
      eyeCatchCard.visibility = View.VISIBLE
    } else {
      eyeCatchCard.visibility = View.GONE
    }

    // Active Japanese Subtitles
    val sub = meta.activeSubtitle(t)
    if (sub != null) {
      subtitleSpeaker.text = sub.speaker
      subtitleBody.text = sub.text
      subtitleBox.visibility = View.VISIBLE
    } else {
      subtitleBox.visibility = View.GONE
    }

    // End Screen at 06:00
    if (t >= meta.duration - 0.05f && !NativeEngine.isPlaying() && endOverlay.visibility != View.VISIBLE) {
      endOverlay.visibility = View.VISIBLE
      playPauseBtn.text = "再生"
    }
  }

  companion object {
    private const val COLOR_OBSIDIAN = 0xFF09090B.toInt()
    private const val COLOR_IVORY = 0xFFF4F1EA.toInt()
    private const val COLOR_GOLD = 0xFFD9A74A.toInt()
    private const val COLOR_VERMILION = 0xFFC93224.toInt()
    private const val COLOR_CYAN = 0xFF38D8F8.toInt()
  }
}
