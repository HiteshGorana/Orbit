#pragma once

static void pmSingleLine(id field) {
    ONE(void, field, "setUsesSingleLineMode:", BOOL, YES);
    id cell = GET(field, "cell");
    ONE(void, cell, "setWraps:", BOOL, NO);
    ONE(void, cell, "setScrollable:", BOOL, YES);
}

static void pmRefreshRuleFields(void) {
    for (int i = 0; i < 3; i++) {
        id f = pm.ruleFields[i];
        id layer = f ? GET(f, "layer") : NULL;
        if (!layer)
            continue;
        ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.06), "CGColor"));
        ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.12), "CGColor"));
    }
}
static void pmMakeTriggerEditor(id parent) {
    const char *labels[] = {"Triggers", "Apps", "Exclude"};
    const char *placeholders[] = {":sig, :bye (optional)", "All apps or bundle IDs, comma separated",
                                  "Bundle IDs, comma separated"};
    for (int i = 0; i < 3; i++) {
        pm.ruleLabels[i] = panelLabel(parent, STR(labels[i]), CGRectZero, uiInkColor(.72), 12);
        id field = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectZero);
        ONE(void, field, "setPlaceholderString:", id, STR(placeholders[i]));
        ONE(void, field, "setAccessibilityLabel:", id, STR(labels[i]));
        ONE(void, field, "setDelegate:", id, pm.target);
        ONE(void, field, "setBezeled:", BOOL, NO);
        ONE(void, field, "setBordered:", BOOL, NO);
        ONE(void, field, "setDrawsBackground:", BOOL, NO);
        ONE(void, field, "setFocusRingType:", long, 1);
        ONE(void, field, "setWantsLayer:", BOOL, YES);
        ONE(void, GET(field, "layer"), "setCornerRadius:", double, 5.);
        ONE(void, GET(field, "layer"), "setBorderWidth:", double, 1.);
        pmSingleLine(field);
        ONE(void, field, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12));
        ONE(void, parent, "addSubview:", id, field);
        pm.ruleFields[i] = field;
    }
    pmRefreshRuleFields();
    pm.advancedBtn = pmMakeFlatButton(CGRectZero, "Advanced…", "pmAdvanced:", 12, uiInkColor(.72));
    ONE(void, pm.advancedBtn, "setAlignment:", long, 2);
    ONE(void, parent, "addSubview:", id, pm.advancedBtn);
    const char *options[] = {"Match case", "Whole word", "After Space", "Disabled"};
    for (int i = 0; i < 4; i++) {
        id button = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
            (id)CLS("NSButton"), sel_registerName("checkboxWithTitle:target:action:"), STR(options[i]), pm.target,
            sel_registerName("pmRuleChange:"));
        ONE(void, button, "setFrame:", CGRect, CGRectMake(16 + i * 107, PmEditorBodyH - 40, 106, 22));
        ONE(void, button, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 11.5));
        ONE(void, parent, "addSubview:", id, button);
        pm.options[i] = button;
    }
}

static void pmRuleLayout(double height) {
    ONE(void, pm.editorTitle, "setFrame:", CGRect, CGRectMake(16, height - 40, 290, 26));
    ONE(void, pm.editorFolderBtn, "setFrame:", CGRect, CGRectMake(314, height - 38, 130, 24));
    ONE(void, pm.advancedBtn, "setFrame:", CGRect, CGRectMake(340, height - 68, 104, 22));
    ONE(void, pm.advancedBtn, "setTitle:", id, STR(pm.advanced ? "Less" : "Advanced…"));
    for (int i = 0; i < 3; i++) {
        double y = height - 68 - i * 28;
        ONE(void, pm.ruleFields[i], "setFrame:", CGRect, CGRectMake(84, y, i ? 360 : 252, 22));
        ONE(void, pm.ruleLabels[i], "setFrame:", CGRect, CGRectMake(16, y + 2, 68, 18));
        ONE(void, pm.ruleFields[i], "setHidden:", BOOL, i == 2 && !pm.advanced);
        ONE(void, pm.ruleLabels[i], "setHidden:", BOOL, i == 2 && !pm.advanced);
    }
    for (int i = 0; i < 4; i++)
        ONE(void, pm.options[i], "setHidden:", BOOL, !pm.advanced);
}

static void pmLoadRule(TriggerRule rule) {
    pm.advanced = false;
    const char *values[] = {rule.keys, rule.apps, rule.excluded};
    for (int i = 0; i < 3; i++)
        ONE(void, pm.ruleFields[i], "setStringValue:", id, STR(values[i]));
    for (int i = 0; i < 4; i++)
        ONE(void, pm.options[i], "setState:", long, (rule.flags >> i) & 1);
}

static bool pmReadRule(TriggerRule *rule) {
    *rule = (TriggerRule){0};
    char *values[] = {rule->keys, rule->apps, rule->excluded};
    for (int i = 0; i < 3; i++) {
        const char *s = MSG(const char *, GET(pm.ruleFields[i], "stringValue"), "UTF8String");
        if (!s || strlcpy(values[i], s, sizeof rule->keys) >= sizeof rule->keys)
            return false;
    }
    for (int i = 0; i < 4; i++)
        if (MSG(long, pm.options[i], "state"))
            rule->flags |= 1u << i;
    return true;
}

static bool pmValidateRule(const TriggerRule *rule) {
    if (!rule->keys[0])
        return true;
    TriggerIndex temp = {0};
    bool valid = triggerAdd(&temp, rule, -1) && temp.count;
    for (int i = 0; valid && i < pm.store.count; i++) {
        PromptItem *it = &pm.store.items[i];
        if (strcmp(it->id, pm.editingId) && !(it->trigger.flags & TriggerOff) && !(rule->flags & TriggerOff))
            valid = triggerAdd(&temp, &it->trigger, i);
    }
    valid = valid && triggerCompile(&temp);
    triggerFree(&temp);
    return valid;
}
