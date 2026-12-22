#pragma once
#include <stdbool.h>
#include <stddef.h>

enum {
    VoiceBarCount = 11,
};

#define VOICE_COMPACT_W 88.0
#define VOICE_COMPACT_H 32.0
#define VOICE_EXPANDED_W 142.0
#define VOICE_EXPANDED_H 36.0
#define VOICE_PROCESS_W 52.0
#define VOICE_PROCESS_H 28.0
#define VOICE_CAPSULE_H VOICE_COMPACT_H
#define VOICE_CAPSULE_RADIUS (VOICE_COMPACT_H * 0.5)
#define VOICE_BAR_W 3.0
#define VOICE_BAR_GAP 3.5
#define VOICE_BAR_PITCH (VOICE_BAR_W + VOICE_BAR_GAP)
#define VOICE_BAR_MIN_H 3.0
#define VOICE_BAR_MAX_H 18.0
#define VOICE_WAVEFORM_W (VoiceBarCount * VOICE_BAR_W + (VoiceBarCount - 1) * VOICE_BAR_GAP)
#define VOICE_BTN_SIZE 24.0
#define VOICE_BTN_INSET 6.0
#define VOICE_BOTTOM_MARGIN 28.0

#define VOICE_FADE_SEC 0.120
#define VOICE_EXPAND_SEC 0.180
#define VOICE_ATTACK_TAU 0.022
#define VOICE_DECAY_TAU 0.135
#define VOICE_SAMPLE_INTERVAL 0.035
#define VOICE_HOLD_THRESHOLD 0.300
#define VOICE_DOUBLETAP_WINDOW 0.420

typedef struct {
    float history[VoiceBarCount];
    float display[VoiceBarCount];
    float noiseFloor;
    float peakRef;
    float pendingRms;
    double sampleAccum;
    double lastDt;
    float lastAttackAlpha;
    float lastDecayAlpha;
    unsigned sampleCount;
    bool active;
} VoiceWaveform;

void voiceWaveformReset(VoiceWaveform *wf);
float voiceRms(const float *samples, size_t count);
void voiceWaveformPushRms(VoiceWaveform *wf, float rms);
void voiceWaveformStep(VoiceWaveform *wf, double dt);
float voiceBarHeight(const VoiceWaveform *wf, int index);
float voiceWaveformMaxDisplay(const VoiceWaveform *wf);
double voiceEaseOutCubic(double t);
double voiceEaseInCubic(double t);

typedef enum {
    VoiceIdle = 0,
    VoiceHoldPending,
    VoiceDoubleTapWait,
    VoiceHandsFree,
    VoiceTranscribing,
} VoiceState;

typedef enum {
    VoiceEvFnDown = 0,
    VoiceEvFnUp,
    VoiceEvConfirm,
    VoiceEvCancel,
    VoiceEvTick,
    VoiceEvTranscribeDone,
} VoiceEvent;

typedef enum {
    VoiceActNone = 0,
    VoiceActStartCompact,
    VoiceActExpandHandsFree,
    VoiceActTranscribe,
    VoiceActCancel,
} VoiceAction;

typedef struct {
    VoiceState state;
    double fnDownAt;
    double tapUpAt;
    bool ignoreNextFnUp;
} VoiceMachine;

void voiceMachineReset(VoiceMachine *m);
VoiceAction voiceMachineEvent(VoiceMachine *m, VoiceEvent ev, double now);
bool voiceMachineIsExpanded(const VoiceMachine *m);
bool voiceMachineIsActive(const VoiceMachine *m);
