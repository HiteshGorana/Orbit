#include "voice/waveform.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void testWaveformSilenceAndBounds(void) {
    VoiceWaveform wf;
    voiceWaveformReset(&wf);
    assert(voiceBarHeight(&wf, 0) == VOICE_BAR_MIN_H);
    assert(voiceBarHeight(&wf, VoiceBarCount - 1) == VOICE_BAR_MIN_H);
    assert(voiceBarHeight(&wf, -1) == VOICE_BAR_MIN_H);
    assert(voiceBarHeight(&wf, VoiceBarCount) == VOICE_BAR_MIN_H);

    // Silence below noise gate remains dots.
    for (int i = 0; i < 60; i++) {
        voiceWaveformPushRms(&wf, 0.004f);
        voiceWaveformStep(&wf, 0.016);
    }
    assert(voiceWaveformMaxDisplay(&wf) == 0.0f);
    for (int i = 0; i < VoiceBarCount; i++)
        assert(fabsf(voiceBarHeight(&wf, i) - (float)VOICE_BAR_MIN_H) < 0.01f);
}

static void testWaveformRmsAttackDecayHistory(void) {
    const float quiet[] = {0.0f, 0.0f, 0.0f, 0.0f};
    const float loud[] = {0.2f, -0.2f, 0.2f, -0.2f};
    assert(voiceRms(quiet, 4) == 0.0f);
    assert(fabsf(voiceRms(loud, 4) - 0.2f) < 0.0001f);
    assert(voiceRms(NULL, 4) == 0.0f);
    assert(voiceRms(loud, 0) == 0.0f);

    VoiceWaveform wf;
    voiceWaveformReset(&wf);
    // Feed a speech burst for 200 ms.
    for (int i = 0; i < 12; i++) {
        voiceWaveformPushRms(&wf, 0.18f);
        voiceWaveformStep(&wf, 0.016);
    }
    float peakRight = voiceBarHeight(&wf, VoiceBarCount - 1);
    float left = voiceBarHeight(&wf, 0);
    assert(peakRight > 10.0f && peakRight <= VOICE_BAR_MAX_H);
    // History shifts right -> left, so earlier bars stay lower on a fresh burst.
    assert(peakRight > left);

    // Smooth decay back toward dots on silence (~135 ms time constant; flush in-flight 35 ms window first).
    for (int i = 0; i < 6; i++) {
        voiceWaveformPushRms(&wf, 0.0f);
        voiceWaveformStep(&wf, 0.016);
    }
    float afterOneStep = voiceBarHeight(&wf, VoiceBarCount - 1);
    assert(afterOneStep < peakRight);
    for (int i = 0; i < 120; i++) {
        voiceWaveformPushRms(&wf, 0.0f);
        voiceWaveformStep(&wf, 0.016);
    }
    assert(voiceWaveformMaxDisplay(&wf) < 0.02f);
}

static void testStateMachineHoldAndDoubleTap(void) {
    VoiceMachine m;
    voiceMachineReset(&m);
    assert(!voiceMachineIsActive(&m));

    // Hold Fn >= 250 ms -> compact -> release -> transcribe -> done -> idle.
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 1.00) == VoiceActStartCompact);
    assert(voiceMachineIsActive(&m) && !voiceMachineIsExpanded(&m));
    assert(voiceMachineEvent(&m, VoiceEvFnUp, 1.40) == VoiceActTranscribe);
    assert(m.state == VoiceTranscribing);
    assert(voiceMachineEvent(&m, VoiceEvTranscribeDone, 1.90) == VoiceActNone);
    assert(!voiceMachineIsActive(&m));

    // Double-tap Fn -> expand hands-free -> ignore 2nd release -> Fn down finishes.
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 2.00) == VoiceActStartCompact);
    assert(voiceMachineEvent(&m, VoiceEvFnUp, 2.08) == VoiceActNone);
    assert(m.state == VoiceDoubleTapWait);
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 2.22) == VoiceActExpandHandsFree);
    assert(voiceMachineIsExpanded(&m));
    assert(voiceMachineEvent(&m, VoiceEvFnUp, 2.30) == VoiceActNone);
    assert(voiceMachineIsExpanded(&m));
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 5.00) == VoiceActTranscribe);
    assert(m.state == VoiceTranscribing);

    // Cancel from transcribing.
    assert(voiceMachineEvent(&m, VoiceEvCancel, 5.10) == VoiceActCancel);
    assert(!voiceMachineIsActive(&m));

    // Single brief tap expires -> cancel.
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 6.00) == VoiceActStartCompact);
    assert(voiceMachineEvent(&m, VoiceEvFnUp, 6.08) == VoiceActNone);
    assert(voiceMachineEvent(&m, VoiceEvTick, 6.20) == VoiceActNone);
    assert(voiceMachineEvent(&m, VoiceEvTick, 6.60) == VoiceActCancel);
    assert(!voiceMachineIsActive(&m));

    // Hands-free confirm button & cancel button.
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 7.00) == VoiceActStartCompact);
    assert(voiceMachineEvent(&m, VoiceEvFnUp, 7.05) == VoiceActNone);
    assert(voiceMachineEvent(&m, VoiceEvFnDown, 7.18) == VoiceActExpandHandsFree);
    assert(voiceMachineEvent(&m, VoiceEvConfirm, 8.00) == VoiceActTranscribe);
    assert(voiceMachineEvent(&m, VoiceEvCancel, 8.10) == VoiceActCancel);
}

int main(void) {
    testWaveformSilenceAndBounds();
    testWaveformRmsAttackDecayHistory();
    testStateMachineHoldAndDoubleTap();
    printf("voice waveform tests passed\n");
    return 0;
}
