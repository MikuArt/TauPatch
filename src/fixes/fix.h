#pragma once
#include "core/settings.h"

#include <string>
#include <vector>

namespace tp::fixes {
enum class State { Active, Disabled, NotFound, Failed };
const char* StateName(State s);

struct Fix {
    const char* name = "";
    bool (*enabled)(const Settings&) = nullptr;            // read at startup
    bool (*install)(std::string& detail) = nullptr;       // find code + hook; false -> NotFound
    void (*onSettingsChanged)(const Settings&) = nullptr; // optional, menu changes
    State state = State::Disabled;
    std::string detail;
};

void Register(Fix fix);
// For each fix: enabled ? install : Disabled. Exceptions mark it Failed. Logs one line per fix.
void InstallAll();
std::vector<Fix>& All();
// Calls onSettingsChanged of every Active fix.
void NotifySettingsChanged();
void ResetForTests();

// Registers a fix at static-initialisation time: `static tp::fixes::Registrar r{...};`
struct Registrar {
    explicit Registrar(Fix fix) { Register(std::move(fix)); }
};
}
