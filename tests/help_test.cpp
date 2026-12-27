#include <cassert>
#include <cstring>
#include "help.h"

int main() {
    assert(CS_HELP_COUNT > 0);
    for (int i = 0; i < CS_HELP_COUNT; ++i) {
        const CsHelpEntry &entry = cs_help_entries[i];
        assert(entry.id && entry.id[0]);
        assert(entry.title && entry.title[0]);
        assert(entry.summary && entry.summary[0]);
        assert(entry.details && entry.details[0]);
        assert(entry.android_status && entry.android_status[0]);
        assert(entry.psp_status && entry.psp_status[0]);
        assert(std::strstr(entry.details, "WHAT IT DOES") != 0);
        assert(std::strstr(entry.details, "LIMITATIONS") != 0);
        for (int j = i + 1; j < CS_HELP_COUNT; ++j)
            assert(std::strcmp(entry.id, cs_help_entries[j].id) != 0);
    }
    return 0;
}
