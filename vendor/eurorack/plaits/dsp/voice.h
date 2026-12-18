// Copyright 2016 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Main synthesis voice.

#ifndef PLAITS_DSP_VOICE_H_
#define PLAITS_DSP_VOICE_H_

#include "stmlib/stmlib.h"

#include "stmlib/dsp/filter.h"
#include "stmlib/dsp/limiter.h"
#include "stmlib/utils/buffer_allocator.h"

#include "plaits/dsp/engine/additive_engine.h"
#include "plaits/dsp/engine/bass_drum_engine.h"
#include "plaits/dsp/engine/chord_engine.h"
#include "plaits/dsp/engine/engine.h"
#include "plaits/dsp/engine/fm_engine.h"
#include "plaits/dsp/engine/grain_engine.h"
#include "plaits/dsp/engine/hi_hat_engine.h"
#include "plaits/dsp/engine/modal_engine.h"
#include "plaits/dsp/engine/noise_engine.h"
#include "plaits/dsp/engine/particle_engine.h"
#include "plaits/dsp/engine/snare_drum_engine.h"
#include "plaits/dsp/engine/speech_engine.h"
#include "plaits/dsp/engine/string_engine.h"
#include "plaits/dsp/engine/swarm_engine.h"
#include "plaits/dsp/engine/virtual_analog_engine.h"
#include "plaits/dsp/engine/waveshaping_engine.h"
#include "plaits/dsp/engine/wavetable_engine.h"

#include "plaits/dsp/engine2/chiptune_engine.h"
#include "plaits/dsp/engine2/phase_distortion_engine.h"
#include "plaits/dsp/engine2/six_op_engine.h"
#include "plaits/dsp/engine2/string_machine_engine.h"
#include "plaits/dsp/engine2/virtual_analog_vcf_engine.h"
#include "plaits/dsp/engine2/wave_terrain_engine.h"

// Plaits Palette firmware engines (Rubato Audio / Lyle Mills and community
// authors; MIT). Registered after the 24 stock engines so their indices stay
// stable.
#include "plaits/dsp/engine2/natural_speech_engine.h"
#include "plaits/dsp/engine2/glisson_engine.h"
#include "plaits/dsp/engine2/gendy_engine.h"
#include "plaits/dsp/engine2/scanned_engine.h"
#include "plaits/dsp/engine2/pulsar_engine.h"
#include "plaits/dsp/engine2/loopback_engine.h"
#include "plaits/dsp/engine2/lockstep_engine.h"
#include "plaits/dsp/engine2/tapfield_engine.h"
#include "plaits/dsp/engine2/phase_weave_engine.h"
#include "plaits/dsp/engine2/sideband_engine.h"
#include "plaits/dsp/engine2/undertow_engine.h"
#include "plaits/dsp/engine2/reed_pipe_engine.h"
#include "plaits/dsp/engine2/phase_flock_engine.h"
#include "plaits/dsp/engine2/rulefield_engine.h"
#include "plaits/dsp/engine2/spectral_spiral_engine.h"
#include "plaits/dsp/engine2/bytebeat_engine.h"
#include "plaits/dsp/engine2/diatonic_chord_engine.h"
#include "plaits/dsp/engine2/scale_stack_engine.h"
#include "plaits/dsp/engine2/wavetable_chord_engine.h"
#include "plaits/dsp/engine2/wavetable_scale_stack_engine.h"
#include "plaits/dsp/engine2/shakers_engine.h"
#include "plaits/dsp/engine2/brass_engine.h"
#include "plaits/dsp/engine2/helix_engine.h"
#include "plaits/dsp/engine2/skins_engine.h"
#include "plaits/dsp/engine2/circuit_zaps_engine.h"
#include "plaits/dsp/engine2/metalwork_engine.h"
#include "plaits/dsp/engine2/clap_engine.h"
#include "plaits/dsp/engine2/analog_percussion_engine.h"
#include "plaits/dsp/engine2/freshets_formant_engine.h"
#include "plaits/dsp/engine2/bubbletime_engine.h"
#include "plaits/dsp/engine2/zxphase48k_engine.h"
#include "plaits/dsp/engine2/zxpulse48k_engine.h"
#include "plaits/dsp/engine2/acid_engine.h"
#include "plaits/dsp/engine2/chords_supersaw_engine.h"

#include "plaits/dsp/envelope.h"

#include "plaits/dsp/fx/low_pass_gate.h"

namespace plaits {

const int kMaxEngines = 58;
const int kMaxTriggerDelay = 8;
const int kTriggerDelay = 5;

class ChannelPostProcessor {
 public:
  ChannelPostProcessor() { }
  ~ChannelPostProcessor() { }
  
  void Init() {
    lpg_.Init();
    Reset();
  }
  
  void Reset() {
    limiter_.Init();
  }
  
  void Process(
      float gain,
      bool bypass_lpg,
      float low_pass_gate_gain,
      float low_pass_gate_frequency,
      float low_pass_gate_hf_bleed,
      float* in,
      short* out,
      size_t size,
      size_t stride) {
    if (gain < 0.0f) {
      limiter_.Process(-gain, in, size);
    }
    const float post_gain = (gain < 0.0f ? 1.0f : gain) * -32767.0f;
    if (!bypass_lpg) {
      lpg_.Process(
          post_gain * low_pass_gate_gain,
          low_pass_gate_frequency,
          low_pass_gate_hf_bleed,
          in,
          out,
          size,
          stride);
    } else {
      while (size--) {
        *out = stmlib::Clip16(1 + static_cast<int32_t>(*in++ * post_gain));
        out += stride;
      }
    }
  }
  
 private:
  stmlib::Limiter limiter_;
  LowPassGate lpg_;
  
  DISALLOW_COPY_AND_ASSIGN(ChannelPostProcessor);
};

struct Patch {
  float note;
  float harmonics;
  float timbre;
  float morph;
  float frequency_modulation_amount;
  float timbre_modulation_amount;
  float morph_modulation_amount;

  int engine;
  float decay;
  float lpg_colour;
  // Muse/KLANG extension: internal multi-voice spread on models whose
  // sources are independent until the linear final mix (Chords, Swarm).
  float internal_detune_cents = 0.0f;
  float internal_pan_spread = 0.0f;
  float pan_center = 0.0f;
  bool internal_stereo = false;
  float aux_osc_level = 0.0f;
  // Palette engines use EngineParameters::stereo for their native L/R path.
  bool native_stereo = false;
};

struct Modulations {
  float engine;
  float note;
  float frequency;
  float harmonics;
  float timbre;
  float morph;
  float trigger;
  float level;

  bool frequency_patched;
  bool timbre_patched;
  bool morph_patched;
  bool trigger_patched;
  bool level_patched;
};

// char (*__foo)[sizeof(HiHatEngine)] = 1;


class Voice {
 public:
  Voice() { }
  ~Voice() { }
  
  struct Frame {
    short out;
    short aux;
  };
  
  void Init(stmlib::BufferAllocator* allocator);
  void ReloadUserData() {
    reload_user_data_ = true;
  }
  void Render(
      const Patch& patch,
      const Modulations& modulations,
      Frame* frames,
      size_t size);
  inline int active_engine() const { return previous_engine_index_; }
    
 private:
  void ComputeDecayParameters(const Patch& settings);
  
  inline float ApplyModulations(
      float base_value,
      float modulation_amount,
      bool use_external_modulation,
      float external_modulation,
      bool use_internal_envelope,
      float envelope,
      float default_internal_modulation,
      float minimum_value,
      float maximum_value) {
    float value = base_value;
    modulation_amount *= std::max(fabsf(modulation_amount) - 0.05f, 0.05f);
    modulation_amount *= 1.05f;
    
    float modulation = use_external_modulation
        ? external_modulation
        : (use_internal_envelope ? envelope : default_internal_modulation);
    value += modulation_amount * modulation;
    CONSTRAIN(value, minimum_value, maximum_value);
    return value;
  }

  VirtualAnalogEngine virtual_analog_engine_;
  WaveshapingEngine waveshaping_engine_;
  FMEngine fm_engine_;
  GrainEngine grain_engine_;
  AdditiveEngine additive_engine_;
  WavetableEngine wavetable_engine_;
  ChordEngine chord_engine_;
  SpeechEngine speech_engine_;

  SwarmEngine swarm_engine_;
  NoiseEngine noise_engine_;
  ParticleEngine particle_engine_;
  StringEngine string_engine_;
  ModalEngine modal_engine_;
  BassDrumEngine bass_drum_engine_;
  SnareDrumEngine snare_drum_engine_;
  HiHatEngine hi_hat_engine_;
  
  VirtualAnalogVCFEngine virtual_analog_vcf_engine_;
  PhaseDistortionEngine phase_distortion_engine_;
  SixOpEngine six_op_engine_;
  WaveTerrainEngine wave_terrain_engine_;
  StringMachineEngine string_machine_engine_;
  ChiptuneEngine chiptune_engine_;

  // Plaits Palette engines, in ModelCatalog order (models 24..57).
  NaturalSpeechEngine natural_speech_engine_;
  GlissonEngine glisson_engine_;
  GendyEngine gendy_engine_;
  ScannedEngine scanned_engine_;
  PulsarEngine pulsar_engine_;
  LoopbackEngine loopback_engine_;
  LockstepEngine lockstep_engine_;
  TapfieldEngine tapfield_engine_;
  PhaseWeaveEngine phase_weave_engine_;
  SidebandEngine sideband_engine_;
  UndertowEngine undertow_engine_;
  ReedPipeEngine reed_pipe_engine_;
  PhaseFlockEngine phase_flock_engine_;
  RulefieldEngine rulefield_engine_;
  SpectralSpiralEngine spectral_spiral_engine_;
  ShakersEngine shakers_engine_;
  BrassEngine brass_engine_;
  HelixEngine helix_engine_;
  SkinsEngine skins_engine_;
  CircuitZapsEngine circuit_zaps_engine_;
  MetalworkEngine metalwork_engine_;
  BytebeatEngine bytebeat_engine_;
  DiatonicChordEngine diatonic_chord_engine_;
  ScaleStackEngine scale_stack_engine_;
  WavetableChordEngine wavetable_chord_engine_;
  WavetableScaleStackEngine wavetable_scale_stack_engine_;
  ClapEngine clap_engine_;
  AnalogPercussionEngine analog_percussion_engine_;
  FreshetsFormantEngine freshets_formant_engine_;
  AcidEngine acid_engine_;
  BubbleTimeEngine bubbletime_engine_;
  ZxPhase48kEngine zxphase48k_engine_;
  ZxPulse48kEngine zxpulse48k_engine_;
  ChordsSupersawEngine chords_supersaw_engine_;

  stmlib::HysteresisQuantizer2 engine_quantizer_;
  
  bool reload_user_data_;
  int previous_engine_index_;
  float engine_cv_;
  
  float previous_note_;
  bool trigger_state_;
  
  DecayEnvelope decay_envelope_;
  LPGEnvelope lpg_envelope_;
  
  float trigger_delay_line_[kMaxTriggerDelay];
  DelayLine<float, kMaxTriggerDelay> trigger_delay_;
  
  ChannelPostProcessor out_post_processor_;
  ChannelPostProcessor aux_post_processor_;
  // Peak follower for the linked stereo limiter used by native-stereo engines
  // with a negative out_gain (for example the stereo String variant).
  float stereo_limiter_peak_;
  
  EngineRegistry<kMaxEngines> engines_;
  
  float out_buffer_[kMaxBlockSize];
  float aux_buffer_[kMaxBlockSize];
  
  DISALLOW_COPY_AND_ASSIGN(Voice);
};

}  // namespace plaits

#endif  // PLAITS_DSP_VOICE_H_
