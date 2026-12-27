#include <cstring>
#include "help.h"

int main() {
    if (CS_HELP_COUNT <= 0) return 1;
    for (int i = 0; i < CS_HELP_COUNT; ++i) {
        const CsHelpEntry &entry = cs_help_entries[i];
        if (!entry.id || !entry.id[0] || !entry.title || !entry.title[0] ||
            !entry.summary || !entry.summary[0] || !entry.details || !entry.details[0] ||
            !entry.android_status || !entry.android_status[0] ||
            !entry.psp_status || !entry.psp_status[0]) return 2;
        if ((!std::strstr(entry.details, "WHAT IT DOES") &&
             !std::strstr(entry.details, "OVERVIEW")) ||
            !std::strstr(entry.details, "LIMITATIONS")) return 3;
        for (int j = i + 1; j < CS_HELP_COUNT; ++j)
            if (std::strcmp(entry.id, cs_help_entries[j].id) == 0) return 4;
    }
    return 0;
}
