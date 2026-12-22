#include "voice/waveform.h"
#include <math.h>
#include <string.h>

static float clamp01(float v) {
    if (!(v > 0.0f))
        return 0.0f;
    return v > 1.0f ? 1.0f : v;
}

void voiceWaveformReset(VoiceWaveform *wf) {
    if (!wf)
        return;
    memset(wf, 0, sizeof *wf);
    wf->noiseFloor = 0.002f;
    wf->peakRef = 0.035f;
    wf->lastDt = -1.0;
}

float voiceRms(const float *samples, size_t count) {
    if (!samples || count == 0)
        return 0.0f;
    // 4-lane float accumulation lets Clang vectorize cleanly on Apple Silicon NEON.
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    size_t i = 0;
    for (; i + 4 <= count; i += 4) {
        float a = samples[i];
        float b = samples[i + 1];
        float c = samples[i + 2];
        float d = samples[i + 3];
        s0 += a * a;
        s1 += b * b;
        s2 += c * c;
        s3 += d * d;
    }
    float sum = (s0 + s1) + (s2 + s3);
    for (; i < count; i++) {
        float v = samples[i];
        sum += v * v;
    }
    return sqrtf(sum / (float)count);
}

void voiceWaveformPushRms(VoiceWaveform *wf, float rms) {
    if (!wf || !isfinite(rms) || rms < 0.0f)
        return;
    if (rms > wf->pendingRms)
        wf->pendingRms = rms;
    wf->sampleCount++;
}

static float normalizeRms(VoiceWaveform *wf, float rms, double dt) {
    // Track ambient floor slowly upward during steady sound and faster downward in quiet.
    float floorTarget = rms < wf->noiseFloor ? rms : wf->noiseFloor + 0.001f;
    if (floorTarget < 0.001f)
        floorTarget = 0.001f;
    if (floorTarget > 0.03f)
        floorTarget = 0.03f;
    float floorAlpha = (float)(1.0 - exp(-dt / (rms < wf->noiseFloor ? 0.30 : 2.0)));
    wf->noiseFloor += (floorTarget - wf->noiseFloor) * floorAlpha;

    // Noise gate: suppress low room tone so silence settles cleanly to dots without eating quiet speech.
    float gate = wf->noiseFloor * 2.0f;
    if (gate < 0.005f)
        gate = 0.005f;
    float gated = rms > gate ? (rms - gate) : 0.0f;

    // Adaptive RMS peak reference so quiet built-in mics and loud external mics both animate cleanly.
    if (gated > wf->peakRef) {
        float upAlpha = (float)(1.0 - exp(-dt / 0.04));
        wf->peakRef += (gated - wf->peakRef) * upAlpha;
    } else {
        float downAlpha = (float)(1.0 - exp(-dt / 1.2));
        float target = wf->peakRef * 0.990f;
        if (target < 0.030f)
            target = 0.030f;
        wf->peakRef += (target - wf->peakRef) * downAlpha;
    }
    if (wf->peakRef < 0.030f)
        wf->peakRef = 0.030f;

    if (gated <= 0.0f)
        return 0.0f;
    // Perceptual curve keeps quiet speech clearly visible while preserving loud peaks and valleys.
    float norm = gated / wf->peakRef;
    if (norm > 1.0f)
        norm = 1.0f;
    return clamp01(powf(norm, 0.65f));
}

void voiceWaveformStep(VoiceWaveform *wf, double dt) {
    if (!wf || dt <= 0.0)
        return;
    if (dt > 0.1)
        dt = 0.1;

    // Fast path: stay flat at 0.0 without calling exp() when silent and already settled.
    if (!wf->active && wf->pendingRms <= 0.0f) {
        wf->sampleAccum += dt;
        if (wf->sampleAccum >= VOICE_SAMPLE_INTERVAL) {
            wf->sampleAccum -= floor(wf->sampleAccum / VOICE_SAMPLE_INTERVAL) * VOICE_SAMPLE_INTERVAL;
            wf->sampleCount = 0;
        }
        return;
    }

    bool anyNonZero = false;
    wf->sampleAccum += dt;
    if (wf->sampleAccum >= VOICE_SAMPLE_INTERVAL) {
        int shifts = (int)(wf->sampleAccum / VOICE_SAMPLE_INTERVAL);
        if (shifts > VoiceBarCount)
            shifts = VoiceBarCount;
        wf->sampleAccum -= (double)shifts * VOICE_SAMPLE_INTERVAL;
        float rms = wf->sampleCount > 0 ? wf->pendingRms : 0.0f;
        float level = normalizeRms(wf, rms, (double)shifts * VOICE_SAMPLE_INTERVAL);
        wf->pendingRms = 0.0f;
        wf->sampleCount = 0;

        for (int s = 0; s < shifts; s++) {
            memmove(&wf->history[0], &wf->history[1], (VoiceBarCount - 1) * sizeof wf->history[0]);
            wf->history[VoiceBarCount - 1] = (s == 0) ? level : level * 0.75f;
        }
        if (level > 0.0f)
            anyNonZero = true;
    } else if (wf->pendingRms > 0.0f) {
        anyNonZero = true;
    }

    float attackAlpha, decayAlpha;
    if (dt == wf->lastDt) {
        attackAlpha = wf->lastAttackAlpha;
        decayAlpha = wf->lastDecayAlpha;
    } else {
        attackAlpha = (float)(1.0 - exp(-dt / VOICE_ATTACK_TAU));
        decayAlpha = (float)(1.0 - exp(-dt / VOICE_DECAY_TAU));
        wf->lastDt = dt;
        wf->lastAttackAlpha = attackAlpha;
        wf->lastDecayAlpha = decayAlpha;
    }

    for (int i = 0; i < VoiceBarCount; i++) {
        float target = wf->history[i];
        float cur = wf->display[i];
        float alpha = target > cur ? attackAlpha : decayAlpha;
        float next = cur + (target - cur) * alpha;
        if (next < 0.002f && target == 0.0f)
            next = 0.0f;
        wf->display[i] = clamp01(next);
        if (wf->display[i] > 0.0f || target > 0.0f)
            anyNonZero = true;
    }
    wf->active = anyNonZero;
}

float voiceBarHeight(const VoiceWaveform *wf, int index) {
    if (!wf || index < 0 || index >= VoiceBarCount)
        return (float)VOICE_BAR_MIN_H;
    float center = (float)(VoiceBarCount - 1) * 0.5f;
    float dist = center > 0.0f ? fabsf((float)index - center) / center : 0.0f;
    // Gentle symmetric envelope prevents all bars from saturating to equal height during sustained speech.
    float taper = 0.62f + 0.38f * (1.0f - dist * dist);
    return (float)(VOICE_BAR_MIN_H + (VOICE_BAR_MAX_H - VOICE_BAR_MIN_H) * clamp01(wf->display[index] * taper));
}

float voiceWaveformMaxDisplay(const VoiceWaveform *wf) {
    if (!wf)
        return 0.0f;
    float maxv = 0.0f;
    for (int i = 0; i < VoiceBarCount; i++)
        if (wf->display[i] > maxv)
            maxv = wf->display[i];
    return maxv;
}

double voiceEaseOutCubic(double t) {
    if (t <= 0.0)
        return 0.0;
    if (t >= 1.0)
        return 1.0;
    double inv = 1.0 - t;
    return 1.0 - inv * inv * inv;
}

double voiceEaseInCubic(double t) {
    if (t <= 0.0)
        return 0.0;
    if (t >= 1.0)
        return 1.0;
    return t * t * t;
}

void voiceMachineReset(VoiceMachine *m) {
    if (!m)
        return;
    memset(m, 0, sizeof *m);
}

VoiceAction voiceMachineEvent(VoiceMachine *m, VoiceEvent ev, double now) {
    if (!m)
        return VoiceActNone;

    if (ev == VoiceEvCancel) {
        if (m->state == VoiceIdle)
            return VoiceActNone;
        voiceMachineReset(m);
        return VoiceActCancel;
    }

    switch (m->state) {
    case VoiceIdle:
        if (ev == VoiceEvFnDown) {
            m->state = VoiceHoldPending;
            m->fnDownAt = now;
            m->ignoreNextFnUp = false;
            return VoiceActStartCompact;
        }
        return VoiceActNone;

    case VoiceHoldPending:
        if (ev == VoiceEvFnUp) {
            double held = now - m->fnDownAt;
            if (held >= VOICE_HOLD_THRESHOLD) {
                m->state = VoiceTranscribing;
                m->ignoreNextFnUp = false;
                return VoiceActTranscribe;
            }
            m->state = VoiceDoubleTapWait;
            m->tapUpAt = now;
            return VoiceActNone;
        }
        return VoiceActNone;

    case VoiceDoubleTapWait:
        if (ev == VoiceEvFnDown) {
            if (now - m->tapUpAt <= VOICE_DOUBLETAP_WINDOW) {
                m->state = VoiceHandsFree;
                m->ignoreNextFnUp = true;
                return VoiceActExpandHandsFree;
            }
            m->state = VoiceHoldPending;
            m->fnDownAt = now;
            m->ignoreNextFnUp = false;
            return VoiceActStartCompact;
        }
        // Small grace margin lets a queued second Fn press beat the expiry tick.
        if (ev == VoiceEvTick && now - m->tapUpAt > VOICE_DOUBLETAP_WINDOW + 0.060) {
            voiceMachineReset(m);
            return VoiceActCancel;
        }
        return VoiceActNone;

    case VoiceHandsFree:
        if (ev == VoiceEvFnUp && m->ignoreNextFnUp) {
            m->ignoreNextFnUp = false;
            return VoiceActNone;
        }
        if (ev == VoiceEvFnDown || ev == VoiceEvConfirm) {
            m->state = VoiceTranscribing;
            m->ignoreNextFnUp = false;
            return VoiceActTranscribe;
        }
        return VoiceActNone;

    case VoiceTranscribing:
        if (ev == VoiceEvTranscribeDone) {
            voiceMachineReset(m);
            return VoiceActNone;
        }
        return VoiceActNone;
    }
    return VoiceActNone;
}

bool voiceMachineIsExpanded(const VoiceMachine *m) { return m && m->state == VoiceHandsFree; }

bool voiceMachineIsActive(const VoiceMachine *m) { return m && m->state != VoiceIdle; }
