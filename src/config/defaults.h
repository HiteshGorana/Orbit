#pragma once

static const char starter[] = "persistent-workspaces = [\"1\", \"2\"]\n"
                              "\n"
                              "[mode.main.binding]\n"
                              "alt-1 = \"workspace 1\"\n"
                              "alt-2 = \"workspace 2\"\n"
                              "ctrl-alt-1 = \"move-node-to-workspace 1\"\n"
                              "ctrl-alt-2 = \"move-node-to-workspace 2\"\n"
                              "alt-s = \"split opposite\"\n"
                              "alt-shift-s = \"swap --wrap-around dfs-next\"\n"
                              "alt-d = \"workspace dev\"\n"
                              "ctrl-alt-d = \"move-node-to-workspace dev\"\n"
                              "alt-shift-semicolon = \"mode service\"\n"
                              "\n"
                              "[mode.service.binding]\n"
                              "esc = [\"reload-config\", \"mode main\"]\n";
const char *starterConfig(void) { return starter; }

static toml_table_t *parseStarter(char *error, int capacity) {
    char copy[sizeof starter];
    memcpy(copy, starter, sizeof copy);
    return toml_parse(copy, error, capacity);
}
