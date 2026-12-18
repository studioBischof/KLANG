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
// Chords: wavetable and divide-down organ/string machine.

#include "plaits/dsp/engine/chord_engine.h"

#include <algorithm>
#include <cmath>

#include "plaits/resources.h"

namespace plaits {

using namespace std;
using namespace stmlib;

void ChordEngine::Init(BufferAllocator* allocator) {
  for (int i = 0; i < kChordNumVoices; ++i) {
    divide_down_voice_[i].Init();
    wavetable_voice_[i].Init();
  }
  chords_.Init(allocator);
  
  morph_lp_ = 0.0f;
  timbre_lp_ = 0.0f;
}

void ChordEngine::Reset() {
  chords_.Reset();
}

const float fade_point[kChordNumVoices] = {
  0.55f, 0.47f, 0.49f, 0.51f, 0.53f
};

const int kRegistrationTableSize = 8;
const float registrations[kRegistrationTableSize][kChordNumHarmonics * 2] = {
  { 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f },  // Square
  { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },  // Saw
  { 0.5f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f },  // Saw + saw
  { 0.33f, 0.0f, 0.33f, 0.0f, 0.33f, 0.0f },  // Full saw
  { 0.33f, 0.0f, 0.0f, 0.33f, 0.0f, 0.33f },  // Full saw + square hybrid
  { 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f },  // Saw + high square harmo
  { 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.5f },  // Square + high square harmo
  { 0.0f, 0.1f, 0.1f, 0.0f, 0.2f, 0.6f },  // // Saw+square + high harmo
};

void ChordEngine::ComputeRegistration(
    float registration,
    float* amplitudes) {
  registration *= (kRegistrationTableSize - 1.001f);
  MAKE_INTEGRAL_FRACTIONAL(registration);
  
  for (int i = 0; i < kChordNumHarmonics * 2; ++i) {
    float a = registrations[registration_integral][i];
    float b = registrations[registration_integral + 1][i];
    amplitudes[i] = a + (b - a) * registration_fractional;
  }
}

#define WAVE(bank, row, column) &wav_integrated_waves[(bank * 64 + row * 8 + column) * 132]

const int16_t* const wavetable[] = {
  WAVE(2, 6, 1),
  WAVE(2, 6, 6),
  WAVE(2, 6, 4),
  WAVE(0, 6, 0),
  WAVE(0, 6, 1),
  WAVE(0, 6, 2),
  WAVE(0, 6, 7),
  WAVE(2, 4, 7),
  WAVE(2, 4, 6),
  WAVE(2, 4, 5),
  WAVE(2, 4, 4),
  WAVE(2, 4, 3),
  WAVE(2, 4, 2),
  WAVE(2, 4, 1),
  WAVE(2, 4, 0),
};

void ChordEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  ONE_POLE(morph_lp_, parameters.morph, 0.1f);
  ONE_POLE(timbre_lp_, parameters.timbre, 0.1f);

  chords_.set_chord(parameters.harmonics);

  float harmonics[kChordNumHarmonics * 2 + 2];
  float note_amplitudes[kChordNumVoices];
  float registration = max(1.0f - morph_lp_ * 2.15f, 0.0f);
  
  ComputeRegistration(registration, harmonics);
  harmonics[kChordNumHarmonics * 2] = 0.0f;

  float ratios[kChordNumVoices];
  int aux_note_mask = chords_.ComputeChordInversion(
      timbre_lp_,
      ratios,
      note_amplitudes);
  
  fill(&out[0], &out[size], 0.0f);
  fill(&aux[0], &aux[size], 0.0f);
  
  const float f0 = NoteToFrequency(parameters.note) * 0.998f;
  const float waveform = max((morph_lp_ - 0.535f) * 2.15f, 0.0f);

  if (parameters.internal_stereo) {
    // Independent chord voices: render each voice into a mono scratch buffer
    // and pan/detune it into out (left) and aux (right). The mono out path
    // before this extension is the same linear sum. The mono aux voice group
    // (root/alternate voices) is kept separately so AUX OSC can still blend
    // it into the stereo pair.
    const float aux_osc_level = parameters.aux_osc_level;
    float aux_osc[kMaxBlockSize];
    if (aux_osc_level > 0.0f) {
      fill(&aux_osc[0], &aux_osc[size], 0.0f);
    }
    float voice_buffer[kMaxBlockSize];
    for (int note = 0; note < kChordNumVoices; ++note) {
      float wavetable_amount = 50.0f * (morph_lp_ - fade_point[note]);
      CONSTRAIN(wavetable_amount, 0.0f, 1.0f);

      float divide_down_amount = 1.0f - wavetable_amount;
      const float note_f0 = f0 * ratios[note];
      float divide_down_gain = 4.0f - note_f0 * 32.0f;
      CONSTRAIN(divide_down_gain, 0.0f, 1.0f);
      divide_down_amount *= divide_down_gain;

      const float rank = kChordNumVoices > 1
          ? (static_cast<float>(note) / static_cast<float>(kChordNumVoices - 1)
             * 2.0f - 1.0f)
          : 0.0f;
      const float detuned_f0 = note_f0
          * SemitonesToRatio(rank * parameters.internal_detune_cents * 0.005f);

      fill(&voice_buffer[0], &voice_buffer[size], 0.0f);
      if (wavetable_amount) {
        wavetable_voice_[note].Render(
            detuned_f0 * 1.004f,
            note_amplitudes[note] * wavetable_amount,
            waveform,
            wavetable,
            voice_buffer,
            size);
      }
      if (divide_down_amount) {
        divide_down_voice_[note].Render(
            detuned_f0,
            harmonics,
            note_amplitudes[note] * divide_down_amount,
            voice_buffer,
            size);
      }

      float pan = parameters.pan_center
                  + rank * parameters.internal_pan_spread;
      CONSTRAIN(pan, -1.0f, 1.0f);
      const float gain_left = sqrtf(0.5f * (1.0f - pan));
      const float gain_right = sqrtf(0.5f * (1.0f + pan));

      for (size_t i = 0; i < size; ++i) {
        out[i] += voice_buffer[i] * gain_left;
        aux[i] += voice_buffer[i] * gain_right;
      }

      if (aux_osc_level > 0.0f && ((1 << note) & aux_note_mask)) {
        // Matches the mono aux output level (masked voices boosted 3x).
        for (size_t i = 0; i < size; ++i) {
          aux_osc[i] += voice_buffer[i] * 3.0f;
        }
      }
    }

    if (aux_osc_level > 0.0f) {
      const float t = aux_osc_level;
      const float main_gain = t <= 0.5f ? 1.0f : 2.0f - 2.0f * t;
      const float aux_gain = t <= 0.5f ? 2.0f * t : 1.0f;
      for (size_t i = 0; i < size; ++i) {
        const float aux_mix = aux_osc[i] * aux_gain;
        out[i] = out[i] * main_gain + aux_mix;
        aux[i] = aux[i] * main_gain + aux_mix;
      }
    }
    return;
  }
  
  for (int note = 0; note < kChordNumVoices; ++note) {
    float wavetable_amount = 50.0f * (morph_lp_ - fade_point[note]);
    CONSTRAIN(wavetable_amount, 0.0f, 1.0f);

    float divide_down_amount = 1.0f - wavetable_amount;
    float* destination = (1 << note) & aux_note_mask ? aux : out;

    const float rank = kChordNumVoices > 1
        ? (static_cast<float>(note)
           / static_cast<float>(kChordNumVoices - 1) * 2.0f - 1.0f)
        : 0.0f;
    const float note_f0 = f0 * ratios[note]
        * SemitonesToRatio(rank * parameters.internal_detune_cents * 0.005f);
    float divide_down_gain = 4.0f - note_f0 * 32.0f;
    CONSTRAIN(divide_down_gain, 0.0f, 1.0f);
    divide_down_amount *= divide_down_gain;
    
    if (wavetable_amount) {
      wavetable_voice_[note].Render(
          note_f0 * 1.004f,
          note_amplitudes[note] * wavetable_amount,
          waveform,
          wavetable,
          destination,
          size);
    }
    
    if (divide_down_amount) {
      divide_down_voice_[note].Render(
          note_f0,
          harmonics,
          note_amplitudes[note] * divide_down_amount,
          destination,
          size);
    }
  }
  
  for (size_t i = 0; i < size; ++i) {
    out[i] += aux[i];
    aux[i] *= 3.0f;
  }
}

}  // namespace plaits
