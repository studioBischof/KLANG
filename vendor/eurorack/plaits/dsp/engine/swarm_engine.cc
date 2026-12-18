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
// Swarm of sawtooths and sines.

#include "plaits/dsp/engine/swarm_engine.h"

#include <algorithm>
#include <cmath>

namespace plaits {

using namespace std;
using namespace stmlib;

void SwarmEngine::Init(BufferAllocator* allocator) {
  swarm_voice_ = allocator->Allocate<SwarmVoice>(kNumSwarmVoices);
}

void SwarmEngine::Reset() {
  const float n = (kNumSwarmVoices - 1) / 2;
  for (int i = 0; i < kNumSwarmVoices; ++i) {
    float rank = (static_cast<float>(i) - n) / n;
    swarm_voice_[i].Init(rank);
  }
}

void SwarmEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  const float f0 = NoteToFrequency(parameters.note);
  const float control_rate = static_cast<float>(size);
  const float density = NoteToFrequency(parameters.timbre * 120.0f) * \
      0.025f * control_rate;
  const float spread = parameters.harmonics * parameters.harmonics * \
      parameters.harmonics;
  float size_ratio = 0.25f * SemitonesToRatio(
      (1.0f - parameters.morph) * 84.0f);
  
  const bool burst_mode = !(parameters.trigger & TRIGGER_UNPATCHED);
  const bool start_burst = parameters.trigger & TRIGGER_RISING_EDGE;

  fill(&out[0], &out[size], 0.0f);
  fill(&aux[0], &aux[size], 0.0f);
  
  if (parameters.internal_stereo) {
    // Independent swarm voices: render each saw voice into a scratch buffer
    // and pan/detune it into out (left) and aux (right). The sine layer is the
    // mono aux output; keep it separately so AUX OSC can still blend it into
    // the stereo pair.
    const float aux_osc_level = parameters.aux_osc_level;
    float aux_osc[kMaxBlockSize];
    if (aux_osc_level > 0.0f) {
      fill(&aux_osc[0], &aux_osc[size], 0.0f);
    }
    const float n = (kNumSwarmVoices - 1) * 0.5f;
    float voice_buffer[kMaxBlockSize];
    float scratch[kMaxBlockSize];
    for (int i = 0; i < kNumSwarmVoices; ++i) {
      const float rank = (static_cast<float>(i) - n) / n;
      fill(&voice_buffer[0], &voice_buffer[size], 0.0f);
      fill(&scratch[0], &scratch[size], 0.0f);
      swarm_voice_[i].Render(
          f0,
          density,
          burst_mode,
          start_burst,
          spread,
          size_ratio,
          parameters.internal_detune_cents,
          voice_buffer,
          scratch,
          size);
      size_ratio *= 0.97f;

      float pan = parameters.pan_center
                  + rank * parameters.internal_pan_spread;
      CONSTRAIN(pan, -1.0f, 1.0f);
      const float gain_left = sqrtf(0.5f * (1.0f - pan));
      const float gain_right = sqrtf(0.5f * (1.0f + pan));

      for (size_t j = 0; j < size; ++j) {
        out[j] += voice_buffer[j] * gain_left;
        aux[j] += voice_buffer[j] * gain_right;
      }

      if (aux_osc_level > 0.0f) {
        for (size_t j = 0; j < size; ++j) {
          aux_osc[j] += scratch[j];
        }
      }
    }

    if (aux_osc_level > 0.0f) {
      const float t = aux_osc_level;
      const float main_gain = t <= 0.5f ? 1.0f : 2.0f - 2.0f * t;
      const float aux_gain = t <= 0.5f ? 2.0f * t : 1.0f;
      // Swarm's native out gain runs the limiter at 3x * 0.8 while aux runs
      // at unity; match that relative balance before the shared post stage.
      const float native_aux_scale = 1.0f / (3.0f * 0.8f);
      for (size_t j = 0; j < size; ++j) {
        const float aux_mix = aux_osc[j] * aux_gain * native_aux_scale;
        out[j] = out[j] * main_gain + aux_mix;
        aux[j] = aux[j] * main_gain + aux_mix;
      }
    }
    return;
  }

  for (int i = 0; i < kNumSwarmVoices; ++i) {
    swarm_voice_[i].Render(
        f0,
        density,
        burst_mode,
        start_burst,
        spread,
        size_ratio,
        parameters.internal_detune_cents,
        out,
        aux,
        size);
    size_ratio *= 0.97f;
  }
}

}  // namespace plaits
