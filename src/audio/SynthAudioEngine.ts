import type { VfxEvent } from '../story/StoryTypes';

/**
 * 100% self-contained procedural Web Audio API cinematic score & combat SE synthesizer.
 * Synchronizes act-specific harmonic progressions (In-sen Japanese pentatonic,
 * rock battle drive, apocalyptic brass drone, dawn resolution) and combat VFX cues
 * with zero external audio asset dependencies.
 */
export class SynthAudioEngine {
  private ctx: AudioContext | null = null;
  private masterGain: GainNode | null = null;
  private muted = false;
  private active = false;
  private lastStepIndex = -1;
  private triggeredEvents = new Set<string>();
  private lastT = 0;

  public isMuted(): boolean {
    return this.muted;
  }

  public unlock(): void {
    if (!this.ctx) {
      const AudioCtx = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      if (!AudioCtx) return;
      this.ctx = new AudioCtx();
      this.masterGain = this.ctx.createGain();
      this.masterGain.gain.value = this.muted ? 0 : 0.42;
      this.masterGain.connect(this.ctx.destination);
    }
    if (this.ctx.state === 'suspended') {
      void this.ctx.resume();
    }
    this.active = true;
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
    if (!this.active || this.muted || !this.ctx || !this.masterGain || this.ctx.state !== 'running') {
      return;
    }

    if (Math.abs(t - this.lastT) > 1.5) {
      this.onSeek(t);
    }
    this.lastT = t;

    // 1. Sequenced dynamic soundtrack (16th-note grid ~ 120 BPM = 4 steps/sec)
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
  ): void {
    if (!this.ctx || !this.masterGain) return;
    const now = this.ctx.currentTime;
    const osc = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(Math.max(24, freq), now);
    if (freqEnd !== undefined) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(24, freqEnd), now + duration);
    }
    osc.detune.value = detune;

    g.gain.setValueAtTime(0.0001, now);
    g.gain.linearRampToValueAtTime(gainVal, now + 0.015);
    g.gain.exponentialRampToValueAtTime(0.0001, now + duration);

    osc.connect(g);
    g.connect(this.masterGain);
    osc.start(now);
    osc.stop(now + duration + 0.02);
  }

  private playNoiseBurst(duration: number, gainVal: number, highpassHz = 600): void {
    if (!this.ctx || !this.masterGain) return;
    const now = this.ctx.currentTime;
    const bufLen = Math.max(1, Math.floor(this.ctx.sampleRate * duration));
    const buffer = this.ctx.createBuffer(1, bufLen, this.ctx.sampleRate);
    const data = buffer.getChannelData(0);
    for (let i = 0; i < bufLen; i++) {
      data[i] = (Math.random() * 2 - 1) * Math.exp(-i / (bufLen * 0.4));
    }

    const src = this.ctx.createBufferSource();
    src.buffer = buffer;

    const filter = this.ctx.createBiquadFilter();
    filter.type = 'bandpass';
    filter.frequency.value = highpassHz;

    const g = this.ctx.createGain();
    g.gain.setValueAtTime(gainVal, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + duration);

    src.connect(filter);
    filter.connect(g);
    g.connect(this.masterGain);
    src.start(now);
  }

  private playMusicStep(step: number, t: number): void {
    const barStep = step % 16;
    const bar = Math.floor(step / 16);

    // Act 5 Dawn Epilogue (342 - 360s): Peaceful luminous D major 9th strings & chimes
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

    // Act 4 Memen Apocalypse (210 - 310s): Ominous low tritone brass & thunderous taiko
    if (t >= 210 && t < 310) {
      const bassRoot = bar % 4 === 3 ? 69.3 : bar % 2 === 0 ? 73.42 : 77.78; // D2 / Eb2 / C#2 dread
      if (barStep % 4 === 0) {
        this.playTone(bassRoot, 0.55, 'sawtooth', 0.18, -6);
        this.playTone(bassRoot * 0.5, 0.45, 'sine', 0.24, 0, bassRoot * 0.35);
      }
      if (barStep === 0 || barStep === 6 || barStep === 10) {
        // Heavy taiko impact
        this.playTone(115, 0.22, 'sine', 0.25, 0, 42);
        this.playNoiseBurst(0.12, 0.08, 350);
      }
      if (barStep % 2 === 0 && t > 228) {
        const arp = [293.66, 311.13, 415.3, 440.0, 587.33];
        this.playTone(arp[(step + bar) % arp.length]!, 0.18, 'square', 0.055);
      }
      return;
    }

    // Act 5 Awakening Climax (310 - 342s): Heroic blazing high-energy rock-orchestral surge!
    if (t >= 310) {
      const prog = [146.83, 174.61, 196.0, 220.0]; // D - F - G - A heroic drive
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

    // Act 1 - 3: Japanese In-sen Pentatonic Shamisen + Driving Battle Percussion
    const isAct3Heroic = t >= 130;
    const scale = isAct3Heroic
      ? [293.66, 329.63, 440.0, 493.88, 587.33, 659.25] // Energetic Yo pentatonic
      : [293.66, 311.13, 392.0, 440.0, 523.25, 587.33]; // Mysterious In-sen pentatonic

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
        // Deep iconic Stand manifestation sub-drop + metallic chime!
        this.playTone(180, 0.65, 'sine', 0.34, 0, 38);
        this.playTone(540, 0.42, 'sawtooth', 0.11, 12, 220);
        break;
      case 'barrageClash':
        // Rapid multi-punch burst
        this.playNoiseBurst(0.28, 0.22, 950);
        this.playTone(160, 0.18, 'square', 0.16, 0, 58);
        break;
      case 'memenCataclysm':
      case 'shockwave':
      case 'drillQuake':
        // Ground-shattering low explosion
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
