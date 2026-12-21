#pragma once
#include <stdbool.h>
#include <stddef.h>

enum {
    VoiceBarCount = 15,
};

#define VOICE_COMPACT_W 108.0
#define VOICE_EXPANDED_W 152.0
#define VOICE_CAPSULE_H 30.0
#define VOICE_CAPSULE_RADIUS 15.0
#define VOICE_BAR_W 2.0
#define VOICE_BAR_GAP 3.5
#define VOICE_BAR_PITCH (VOICE_BAR_W + VOICE_BAR_GAP)
#define VOICE_BAR_MIN_H 2.0
#define VOICE_BAR_MAX_H 14.0
#define VOICE_WAVEFORM_W (VoiceBarCount * VOICE_BAR_W + (VoiceBarCount - 1) * VOICE_BAR_GAP)
#define VOICE_BTN_SIZE 20.0
#define VOICE_BTN_INSET 7.5
#define VOICE_BOTTOM_MARGIN 32.0

#define VOICE_FADE_SEC 0.120
#define VOICE_EXPAND_SEC 0.180
#define VOICE_ATTACK_TAU 0.040
#define VOICE_DECAY_TAU 0.180
#define VOICE_SAMPLE_INTERVAL 0.040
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
