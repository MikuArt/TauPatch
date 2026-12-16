#include "fixes/fix.h"

#include "core/log.h"

#include <exception>

namespace tp::fixes {
const char* StateName(State s) {
    switch (s) {
    case State::Active: return "Active";
    case State::Disabled: return "Disabled";
    case State::NotFound: return "Not found";
    case State::Failed: return "Failed";
    }
    return "?";
}

std::vector<Fix>& All() {
    static std::vector<Fix> fixes;
    return fixes;
}

void Register(Fix fix) { All().push_back(std::move(fix)); }

void InstallAll() {
    const auto& settings = CurrentSettings();
    for (auto& f : All()) {
        if (!f.enabled || !f.enabled(settings)) {
            f.state = State::Disabled;
        } else {
            try {
                f.state = f.install && f.install(f.detail) ? State::Active : State::NotFound;
            } catch (const std::exception& e) {
                f.state = State::Failed;
                f.detail = e.what();
            } catch (...) {
                f.state = State::Failed;
                f.detail = "unknown exception";
            }
        }
        log::Info("fix %s: %s%s%s", f.name, StateName(f.state), f.detail.empty() ? "" : " - ",
                  f.detail.c_str());
    }
}

void NotifySettingsChanged() {
    const auto& settings = CurrentSettings();
    for (auto& f : All())
        if (f.state == State::Active && f.onSettingsChanged) f.onSettingsChanged(settings);
}

void ResetForTests() { All().clear(); }
}
