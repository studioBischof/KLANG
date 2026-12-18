#pragma once

#include <array>

// Per-model texts for the Braids engines. The knob descriptions follow the
// Mutable Instruments Braids manual.
struct BraidsModelInfo
{
    const char* name;
    const char* description;
    const char* timbre;
    const char* color;
};

inline const std::array<BraidsModelInfo, 47>& braidsModelInfo()
{
    static const std::array<BraidsModelInfo, 47> info { {
        { "CSAW",  "CS80-style sawtooth with a notch filter.", "Notch width", "Notch depth and polarity" },
        { "/\\-_", "Variable analog-style waveform: triangle, saw, square, pulse.", "Triangle -> saw -> square -> pulse", "Tone: 1-pole filter to waveshaper" },
        { "//-_",  "Dephased saw morphing into a square with pulse width.", "Saw dephasing / pulse width", "Saw -> square" },
        { "FOLD",  "Sine/triangle pair through a wavefolder.", "Folder strength", "Sine -> triangle" },
        { "uuuu",  "Two detuned sine-to-comb waveforms.\nUses KLANG unison stack.", "Sine -> Dirac comb", "Detune" },
        { "SUB-",  "Square wave with a square sub-oscillator.", "Pulse width", "Sub level / octave" },
        { "SUB/",  "Sawtooth with a square sub-oscillator.", "Saw shape", "Sub level / octave" },
        { "SYN-",  "Two square oscillators, one hard-synced.", "Sync interval", "Oscillator mix" },
        { "SYN/",  "Two saw oscillators, one hard-synced.", "Sync interval", "Oscillator mix" },
        { "//x3",  "Three detuned saw oscillators.\nUses KLANG unison stack.", "2nd oscillator ratio", "3rd oscillator ratio" },
        { "-_x3",  "Three detuned square oscillators.\nUses KLANG unison stack.", "2nd oscillator ratio", "3rd oscillator ratio" },
        { "/\\x3", "Three detuned triangle oscillators.\nUses KLANG unison stack.", "2nd oscillator ratio", "3rd oscillator ratio" },
        { "SIx3",  "Three detuned sine oscillators.\nUses KLANG unison stack.", "2nd oscillator ratio", "3rd oscillator ratio" },
        { "RING",  "Three sines ring-modulated into a waveshaper.", "2nd oscillator ratio", "3rd oscillator ratio" },
        { "////",  "Seven-saw supersaw.", "Detune", "Highpass" },
        { "//uu",  "Saw through a tuned comb filter.", "Comb tuning", "Feedback polarity" },
        { "TOY*",  "Circuit-bent toy emulation.", "Toy clock rate", "Data-line glitching" },
        { "ZLPF",  "Lowpass filter response excited by a waveform.", "Filter frequency", "Saw -> square -> triangle" },
        { "ZPKF",  "Peaking filter response excited by a waveform.", "Filter frequency", "Saw -> square -> triangle" },
        { "ZBPF",  "Bandpass filter response excited by a waveform.", "Filter frequency", "Saw -> square -> triangle" },
        { "ZHPF",  "Highpass filter response excited by a waveform.", "Filter frequency", "Saw -> square -> triangle" },
        { "VOSM",  "VOSIM formant synthesis.", "Formant ratio", "Formant ratio" },
        { "VOWL",  "Vowel speech synthesis.", "Vowel A/E/I/O/U", "Formant shift" },
        { "VFOF",  "FOF vowel speech synthesis.", "Vowel A/E/I/O/U", "Formant shift" },
        { "HARM",  "Additive synthesis with 12 sine harmonics.", "Amplitude distribution", "Center frequency" },
        { "FM",    "Two-operator phase modulation.", "Modulation amount", "Frequency ratio" },
        { "FBFM",  "Two-operator PM with carrier feedback.", "Modulation amount", "Frequency ratio" },
        { "WTFM",  "Two-operator PM with two feedback paths.", "Modulation amount", "Frequency ratio" },
        { "PLUK",  "Plucked-string model (needs trigger).", "Damping", "Pluck position" },
        { "BOWD",  "Bowed-string model (needs trigger).", "Friction", "Bow position" },
        { "BLOW",  "Reed instrument model.", "Air pressure", "Instrument geometry" },
        { "FLUT",  "Flute model.", "Air pressure", "Instrument geometry" },
        { "BELL",  "Additive bell synthesis.", "Damping", "Inharmonicity" },
        { "DRUM",  "Metal drum synthesis.", "Damping", "Brightness" },
        { "KICK",  "TR-808 kick simulation.", "Decay", "Tone / brightness" },
        { "CYMB",  "TR-808 cymbal simulation.", "Bandpass frequency", "Oscillator / noise" },
        { "SNAR",  "TR-808 snare simulation.", "Tone", "Noise / snap" },
        { "WTBL",  "Wavetable synthesis.", "Sweeps wavetable", "Selects wavetable" },
        { "WMAP",  "2D wavetable synthesis on a 16x16 grid.", "X position", "Y position" },
        { "WLIN",  "1D scan through all wavetables.", "Wavetable sweep", "Interpolation / resolution" },
        { "WTx4",  "Four-voice wavetable chords.\nUses KLANG unison stack.", "Wave selection", "Chord structure" },
        { "NOIS",  "White noise through a state-variable filter.", "Resonance", "Lowpass / highpass" },
        { "TWNQ",  "White noise through two bandpass filters.", "Resonance", "Filter spacing" },
        { "CLKN",  "Random samples clocked at the main pitch.", "Periodicity", "Quantization (2-32 steps)" },
        { "CLOU",  "Granular cloud of short windowed sine grains.", "Density / overlap", "Frequency randomisation" },
        { "PRTC",  "Particle noise from short decaying pings.", "Density / overlap", "Frequency randomisation" },
        { "QPSK",  "Audio-rate QPSK data stream.", "Bit rate", "8-bit value" },
    } };
    return info;
}
