import type { VfxEvent } from '../story/StoryTypes';

/**
 * 100% self-contained procedural Web Audio API cinematic score & combat SE synthesizer.
 * Supports real-time Bullet-Time modulation (Q4:A): dynamically sweeps a master Biquad
 * low-pass filter, pitches oscillators down into resonant slow-motion harmonics, and
 * injects a deep time-dilation sub-bass heartbeat pulse at 0.25x–0.5x speeds.
 */
export class SynthAudioEngine {
  private ctx: AudioContext | null = null;
  private masterGain: GainNode | null = null;
  private bulletFilter: BiquadFilterNode | null = null;
  private muted = false;
  private active = false;
  private timeScale = 1.0;
  private lastStepIndex = -1;
  private lastSlowPulseMs = 0;
  private triggeredEvents = new Set<string>();
  private lastT = 0;

  public isMuted(): boolean {
    return this.muted;
  }

  public getTimeScale(): number {
    return this.timeScale;
  }

  public unlock(): void {
    if (!this.ctx) {
      const AudioCtx =
        window.AudioContext ||
        (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      if (!AudioCtx) return;
      this.ctx = new AudioCtx();
      this.bulletFilter = this.ctx.createBiquadFilter();
      this.bulletFilter.type = 'lowpass';
      this.bulletFilter.frequency.value = 18000;
      this.bulletFilter.Q.value = 1.1;

      this.masterGain = this.ctx.createGain();
      this.masterGain.gain.value = this.muted ? 0 : 0.42;

      this.bulletFilter.connect(this.masterGain);
      this.masterGain.connect(this.ctx.destination);
      this.applyTimeScaleFilter();
    }
    if (this.ctx.state === 'suspended') {
      void this.ctx.resume();
    }
    this.active = true;
  }

  public setTimeScale(scale: number): void {
    this.timeScale = Math.max(0.25, Math.min(2.0, scale));
    this.applyTimeScaleFilter();
  }

  private applyTimeScaleFilter(): void {
    if (!this.ctx || !this.bulletFilter) return;
    const now = this.ctx.currentTime;
    // Deep cinematic underwater/time-dilation low-pass sweep during slow-motion!
    const targetCutoff =
      this.timeScale <= 0.3
        ? 620
        : this.timeScale <= 0.6
          ? 2100
          : 18000;
    const targetQ = this.timeScale <= 0.3 ? 3.2 : this.timeScale <= 0.6 ? 1.8 : 0.9;
    this.bulletFilter.frequency.setTargetAtTime(targetCutoff, now, 0.08);
    this.bulletFilter.Q.setTargetAtTime(targetQ, now, 0.08);
  }

  private getPitchScale(): number {
    if (this.timeScale <= 0.3) return 0.58;
    if (this.timeScale <= 0.6) return 0.78;
    if (this.timeScale >= 1.8) return 1.14;
    return 1.0;
  }

  public setMuted(mute: boolean): void {
    this.muted = mute;
    if (this.masterGain && this.ctx) {
      this.masterGain.gain.setTargetAtTime(mute ? 0 : 0.42, this.ctx.currentTime, 0.04);
    }
  }

  public setPlaying(playing: boolean): void {
    this.active = playing;
    if (this.ctx) {
      if (playing && this.ctx.state === 'suspended') {
        void this.ctx.resume();
      } else if (!playing && this.ctx.state === 'running') {
        void this.ctx.suspend();
      }
    }
  }

  public onSeek(t: number): void {
    this.lastStepIndex = Math.floor(t * 4) - 1;
    this.lastT = t;
    this.triggeredEvents.clear();
  }

  public update(t: number, events: readonly VfxEvent[]): void {
    if (!this.active || this.muted || !this.ctx || !this.bulletFilter || this.ctx.state !== 'running') {
      return;
    }

    if (Math.abs(t - this.lastT) > 1.5) {
      this.onSeek(t);
    }
    this.lastT = t;

    // Bullet-Time sub-bass heartbeat pulse when slowed to 0.25x - 0.5x
    if (this.timeScale <= 0.55) {
      const nowMs = performance.now();
      const intervalMs = this.timeScale <= 0.3 ? 850 : 620;
      if (nowMs - this.lastSlowPulseMs > intervalMs) {
        this.lastSlowPulseMs = nowMs;
        this.playTone(54, 0.32, 'sine', 0.26, 0, 32, true);
      }
    }

    // 1. Sequenced dynamic soundtrack synced to timeline time (naturally slows with bullet-time!)
    const stepIndex = Math.floor(t * 4);
    if (stepIndex > this.lastStepIndex) {
      this.lastStepIndex = stepIndex;
      this.playMusicStep(stepIndex, t);
    }

    // 2. Trigger synchronized Stand VFX Sound Effects
    for (let i = 0; i < events.length; i++) {
      const ev = events[i]!;
      if (t >= ev.t && t < ev.t + 0.35 && !this.triggeredEvents.has(ev.id)) {
        this.triggeredEvents.add(ev.id);
        this.playVfxSound(ev);
      }
    }
  }

  private playTone(
    freq: number,
    duration: number,
    type: OscillatorType,
    gainVal: number,
    detune = 0,
    freqEnd?: number,
    rawPitch = false,
  ): void {
    if (!this.ctx || !this.bulletFilter) return;
    const now = this.ctx.currentTime;
    const pitch = rawPitch ? 1.0 : this.getPitchScale();
    const durScale = rawPitch ? 1.0 : Math.min(2.4, 1 / Math.max(0.4, this.timeScale));
    const scaledDur = duration * durScale;

    const osc = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(Math.max(24, freq * pitch), now);
    if (freqEnd !== undefined) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(24, freqEnd * pitch), now + scaledDur);
    }
    osc.detune.value = detune;

    g.gain.setValueAtTime(0.0001, now);
    g.gain.linearRampToValueAtTime(gainVal, now + 0.015);
    g.gain.exponentialRampToValueAtTime(0.0001, now + scaledDur);

    osc.connect(g);
    g.connect(this.bulletFilter);
    osc.start(now);
    osc.stop(now + scaledDur + 0.03);
  }

  private playNoiseBurst(duration: number, gainVal: number, highpassHz = 600): void {
    if (!this.ctx || !this.bulletFilter) return;
    const now = this.ctx.currentTime;
    const durScale = Math.min(2.2, 1 / Math.max(0.45, this.timeScale));
    const scaledDur = duration * durScale;
    const bufLen = Math.max(1, Math.floor(this.ctx.sampleRate * scaledDur));
    const buffer = this.ctx.createBuffer(1, bufLen, this.ctx.sampleRate);
    const data = buffer.getChannelData(0);
    for (let i = 0; i < bufLen; i++) {
      data[i] = (Math.random() * 2 - 1) * Math.exp(-i / (bufLen * 0.4));
    }

    const src = this.ctx.createBufferSource();
    src.buffer = buffer;

    const filter = this.ctx.createBiquadFilter();
    filter.type = 'bandpass';
    filter.frequency.value = highpassHz * this.getPitchScale();

    const g = this.ctx.createGain();
    g.gain.setValueAtTime(gainVal, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + scaledDur);

    src.connect(filter);
    filter.connect(g);
    g.connect(this.bulletFilter);
    src.start(now);
  }

  private playMusicStep(step: number, t: number): void {
    const barStep = step % 16;
    const bar = Math.floor(step / 16);

    if (t >= 342) {
      const dawnNotes = [293.66, 369.99, 440.0, 554.37, 587.33, 659.25];
      if (barStep === 0 || barStep === 8) {
        this.playTone(146.83, 1.9, 'sine', 0.14);
        this.playTone(220.0, 1.8, 'triangle', 0.09);
      }
      if (barStep % 4 === 0) {
        const note = dawnNotes[(bar + barStep / 4) % dawnNotes.length]!;
        this.playTone(note, 1.1, 'sine', 0.08);
      }
      return;
    }

    if (t >= 210 && t < 310) {
      const bassRoot = bar % 4 === 3 ? 69.3 : bar % 2 === 0 ? 73.42 : 77.78;
      if (barStep % 4 === 0) {
        this.playTone(bassRoot, 0.55, 'sawtooth', 0.18, -6);
        this.playTone(bassRoot * 0.5, 0.45, 'sine', 0.24, 0, bassRoot * 0.35);
      }
      if (barStep === 0 || barStep === 6 || barStep === 10) {
        this.playTone(115, 0.22, 'sine', 0.25, 0, 42);
        this.playNoiseBurst(0.12, 0.08, 350);
      }
      if (barStep % 2 === 0 && t > 228) {
        const arp = [293.66, 311.13, 415.3, 440.0, 587.33];
        this.playTone(arp[(step + bar) % arp.length]!, 0.18, 'square', 0.055);
      }
      return;
    }

    if (t >= 310) {
      const prog = [146.83, 174.61, 196.0, 220.0];
      const root = prog[bar % prog.length]!;
      if (barStep % 2 === 0) {
        this.playTone(root * 0.5, 0.22, 'sawtooth', 0.16);
      }
      if (barStep % 4 === 0) {
        this.playTone(125, 0.16, 'sine', 0.24, 0, 48);
      }
      if (barStep % 4 === 2) {
        this.playNoiseBurst(0.1, 0.11, 1400);
      }
      const leadScale = [587.33, 659.25, 698.46, 880.0, 1046.5, 1174.66];
      const lead = leadScale[(step + bar * 2) % leadScale.length]!;
      this.playTone(lead, 0.2, 'sawtooth', 0.075, 4);
      return;
    }

    const isAct3Heroic = t >= 130;
    const scale = isAct3Heroic
      ? [293.66, 329.63, 440.0, 493.88, 587.33, 659.25]
      : [293.66, 311.13, 392.0, 440.0, 523.25, 587.33];

    if (barStep === 0 || barStep === 8) {
      this.playTone(isAct3Heroic ? 146.83 : 110.0, 0.65, 'triangle', 0.15);
    }
    if (t > 14 && barStep % 4 === 0) {
      this.playTone(105, 0.16, 'sine', 0.18, 0, 46);
    }
    if (t > 60 && barStep % 4 === 2) {
      this.playNoiseBurst(0.08, 0.075, 1600);
    }
    if (barStep % 2 === 0) {
      const note = scale[(step * 3 + bar) % scale.length]!;
      this.playTone(note, 0.19, 'triangle', 0.075, 3);
    }
  }

  private playVfxSound(ev: VfxEvent): void {
    switch (ev.type) {
      case 'standAuraBurst':
      case 'westBarrier':
      case 'chronoCone':
        this.playTone(180, 0.65, 'sine', 0.34, 0, 38);
        this.playTone(540, 0.42, 'sawtooth', 0.11, 12, 220);
        break;
      case 'barrageClash':
        this.playNoiseBurst(0.28, 0.22, 950);
        this.playTone(160, 0.18, 'square', 0.16, 0, 58);
        break;
      case 'memenCataclysm':
      case 'shockwave':
      case 'drillQuake':
        this.playTone(145, 0.95, 'sawtooth', 0.3, -10, 28);
        this.playNoiseBurst(0.65, 0.26, 420);
        break;
      case 'awakeningBeam':
      case 'prismLasers':
      case 'crimsonSpikes':
      case 'meltEruption':
      case 'phantomSlash':
        this.playTone(720, 0.48, 'sawtooth', 0.14, 0, 240);
        this.playNoiseBurst(0.22, 0.14, 2200);
        break;
      default:
        break;
    }
  }

  public dispose(): void {
    if (this.ctx) {
      void this.ctx.close();
      this.ctx = null;
    }
  }
}
