# Read Clang's -MM output so indirect includes count too.
function fail(message) {
    print "architecture: " message > "/dev/stderr"
    failed = 1
}
BEGIN {
    # Clang names its dependency targets by basename, even for nested sources.
    count = split(sources, files)
    for (i = 1; i <= count; i++) {
        name = files[i]
        sub(/^.*\//, "", name)
        sub(/\.c$/, "", name)
        if (name in source) fail("duplicate source basename: " files[i])
        source[name] = files[i]
    }
    module["app"] = module["clipboard"] = module["pomodoro"] = "main"
    shared["src/prompts/trigger.h"] = "main store trigger"
    shared["src/prompts/store.h"] = "main store"
    module["tasks"] = "main"
    shared["src/tasks/todo.h"] = "main todo"
    module["prompts"] = "main"
    shared["src/scratchpad/scratch_note.h"] = "scratchpad scratch_note"
    module["scratchpad"] = "scratchpad"
    shared["src/scratchpad/scratchpad.h"] = "main scratchpad"
    module["screenshots"] = "capture"
    module["tiling"] = "windows"
    module["onboarding"] = "onboarding"
    module["config"] = "config"

    shared["src/app/config_path.h"] = "main config_path"
    shared["src/orbit.h"] = "main windows config tree recovery onboarding shortcuts layout_constraints snap_assist"
    shared["src/tiling/snap_assist.h"] = "main snap_assist"
    shared["src/tiling/tree.h"] = "tree windows layout_constraints"
    shared["src/tiling/layout/layout_constraints.h"] = "windows layout_constraints"
    shared["src/config/shortcuts.h"] = "config shortcuts"
    shared["src/clipboard/item.h"] = "main item"
    shared["src/voice/waveform.h"] = "main waveform"
    shared["src/shared/channel.h"] = "main onboarding scratch_note config_path store"
    shared["src/shared/ui.h"] = "main capture onboarding capture_worker scratchpad"
    shared["src/shared/native.h"] = "main capture onboarding capture_worker scratchpad scratch_note item"
    shared["src/onboarding/onboarding.h"] = "main onboarding"
    shared["src/screenshots/capture.h"] = "capture_worker capture"
    shared["src/capture_worker.h"] = "main capture_worker"
    shared["src/shared/child.h"] = "child recovery capture_worker"
}
/^[^ ]+\.o:/ {
    unit = $1
    sub(/\.o:$/, "", unit)
}
{
    for (i = 1; i <= NF; i++) {
        file = $i
        if (file !~ /^src\//) continue
        if (file ~ /\.c$/ && file != source[unit])
            fail(unit ".c includes " file)
        if (file !~ /\.h$/) continue
        split(file, path, "/")
        if (file in shared) {
            if (!index(" " shared[file] " ", " " unit " "))
                fail(unit ".c cannot depend on " file)
        } else if (path[2] in module && module[path[2]] != unit)
            fail(file " belongs to " module[path[2]] ".c, not " unit ".c")
        else if (file in owner && owner[file] != unit)
            fail(file " is private but included by " owner[file] ".c and " unit ".c")
        owner[file] = unit
    }
}
END {
    count = split(headers, files)
    for (i = 1; i <= count; i++)
        if (!(files[i] in owner)) fail(files[i] " is unused by the production build")
    exit failed
}
