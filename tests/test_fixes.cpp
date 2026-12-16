#include "test.h"

#include "fixes/fix.h"

#include <stdexcept>

using namespace tp::fixes;

namespace {
int g_installs = 0;
int g_changes = 0;

bool On(const tp::Settings&) { return true; }
bool Off(const tp::Settings&) { return false; }
bool InstallOk(std::string&) { ++g_installs; return true; }
bool InstallMissing(std::string& detail) { ++g_installs; detail = "pattern not found"; return false; }
bool InstallThrows(std::string&) { ++g_installs; throw std::runtime_error("boom"); }
void Changed(const tp::Settings&) { ++g_changes; }

Fix Make(const char* name, bool (*enabled)(const tp::Settings&), bool (*install)(std::string&),
         void (*changed)(const tp::Settings&) = nullptr) {
    Fix f;
    f.name = name;
    f.enabled = enabled;
    f.install = install;
    f.onSettingsChanged = changed;
    return f;
}

void Reset() {
    ResetForTests();
    g_installs = 0;
    g_changes = 0;
}
}

TEST(Fixes, DisabledFixIsNotInstalled) {
    Reset();
    Register(Make("off", &Off, &InstallOk));
    InstallAll();
    CHECK(All().size() == 1);
    CHECK(All()[0].state == State::Disabled);
    CHECK(g_installs == 0);
}

TEST(Fixes, MissingSignatureDisablesFix) {
    Reset();
    Register(Make("missing", &On, &InstallMissing));
    Register(Make("next", &On, &InstallOk));
    InstallAll();
    CHECK(All()[0].state == State::NotFound);
    CHECK(All()[0].detail == "pattern not found");
    CHECK(All()[1].state == State::Active);
}

TEST(Fixes, ThrowingInstallIsFailed) {
    Reset();
    Register(Make("throws", &On, &InstallThrows));
    Register(Make("next", &On, &InstallOk));
    InstallAll();
    CHECK(All()[0].state == State::Failed);
    CHECK(All()[1].state == State::Active);
}

TEST(Fixes, ChangeNotifiesOnlyActive) {
    Reset();
    Register(Make("active", &On, &InstallOk, &Changed));
    Register(Make("disabled", &Off, &InstallOk, &Changed));
    InstallAll();
    NotifySettingsChanged();
    CHECK(g_changes == 1);
}
