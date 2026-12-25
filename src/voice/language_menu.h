#pragma once

static id voiceChoices[VoiceLanguageCount];
static unsigned voiceChoiceGeneration;

static void refreshVoiceChoices(void) {
    for (int i = 0; i < VoiceLanguageCount; i++)
        ONE(void, voiceChoices[i], "setState:", long, voiceLanguage == (VoiceLanguage)i);
}

static void selectVoiceLanguage(VoiceLanguage language) {
    if (language != voiceLanguage) {
        voiceCancelNow();
        if (voice.audioQueue)
            dispatch_async(voice.audioQueue, ^{
              MSG(void, voice.recognizer, "release");
              voice.recognizer = NULL;
            });
        voiceLanguage = language;
    }
    put(preferences, "VoiceLanguage", STR(voiceLanguages[language]));
    refreshVoiceChoices();
}

static bool confirmVoiceLanguage(const char *title, const char *message, const char *action) {
    id alert = GET(GET(CLS("NSAlert"), "new"), "autorelease");
    ONE(void, alert, "setMessageText:", id, STR(title));
    ONE(void, alert, "setInformativeText:", id, STR(message));
    ONE(id, alert, "addButtonWithTitle:", id, STR(action));
    ONE(id, alert, "addButtonWithTitle:", id, STR("Cancel"));
    return MSG(long, alert, "runModal") == 1000;
}

static void voiceChoiceStatus(VoiceLanguage language, const char *suffix) {
    id entry = voiceChoices[language];
    char title[64];
    snprintf(title, sizeof title, "%s%s", voiceLanguages[language], suffix ? suffix : "");
    ONE(void, entry, "setTitle:", id, STR(title));
    ONE(void, entry, "setEnabled:", BOOL, !suffix);
}

static void prepareVoiceModel(VoiceLanguage language, unsigned generation, bool install) {
    voiceChoiceStatus(language, install ? " (downloading…)" : " (checking…)");
    orbitVoicePrepareModel(language == VoiceHindi, install, ^(int32_t status) {
      if (generation != voiceChoiceGeneration || quitting)
          return;
      voiceChoiceStatus(language, NULL);
      if (sessionLocked)
          return;
      if (status == 1) {
          selectVoiceLanguage(language);
      } else if (status == 0 && !install) {
          if (confirmVoiceLanguage(language == VoiceHindi ? "Download Hindi speech recognition?"
                                                          : "Download English speech recognition?",
                                   "Apple’s speech model is required for on-device dictation. Your current language "
                                   "stays active until the download finishes.",
                                   "Download"))
              prepareVoiceModel(language, generation, true);
      } else {
          managerError("Speech model unavailable",
                       "Check your connection, available storage and language support, then try again.");
      }
    });
}

static void chooseVoiceLanguage(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    long tag = MSG(long, sender, "tag");
    if (tag < 0 || tag >= VoiceLanguageCount || sessionLocked || quitting)
        return;
    unsigned generation = ++voiceChoiceGeneration;
    voiceChoiceStatus(VoiceEnglish, NULL);
    voiceChoiceStatus(VoiceHindi, NULL);
    VoiceLanguage language = (VoiceLanguage)tag;
    if (language != VoiceHinglish && orbitVoiceAnalyzerAvailable()) {
        prepareVoiceModel(language, generation, false);
        return;
    }
    id recognizer = newVoiceRecognizer(language);
    if (!recognizer) {
        managerError("Language unavailable", "This Mac does not support the selected speech recognition mode.");
        return;
    }
    MSG(void, recognizer, "release");
    if (language == VoiceHinglish && voiceLanguage != VoiceHinglish &&
        !confirmVoiceLanguage("Use Hinglish dictation?",
                              "Orbit uses Apple’s Hindi transliteration to write Hindi in Latin letters. Apple may "
                              "receive your audio for recognition. Mixed English and Hindi accuracy varies.",
                              "Use Hinglish"))
        return;
    selectVoiceLanguage(language);
}

static void addVoiceMenu(id menu, id target) {
    id sub = GET(CLS("NSMenu"), "new");
    ONE(void, sub, "setDelegate:", id, target);
    ONE(void, sub, "setAutoenablesItems:", BOOL, NO);
    ONE(void, menuEntry(menu, NULL, "Voice Typing", NULL), "setSubmenu:", id, sub);
    // Fn is a modifier. AppKit interprets a "Fn" key equivalent as Shift-F.
    id toggle = menuEntry(sub, target, "Enabled (Fn)", "toggleVoiceTyping:");
    ONE(void, toggle, "setState:", long, voiceTypingEnabled());
    ONE(void, sub, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    for (int i = 0; i < VoiceLanguageCount; i++) {
        voiceChoices[i] = menuEntry(sub, target, voiceLanguages[i], "chooseVoiceLanguage:");
        ONE(void, voiceChoices[i], "setTag:", long, i);
    }
    refreshVoiceChoices();
    MSG(void, sub, "release");
}
