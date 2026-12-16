#include "test.h"

#include "core/pattern.h"

#include <cstdint>

using tp::pattern::FindAll;
using tp::pattern::FindUnique;
using tp::pattern::Parse;

TEST(Pattern, ParsesBytesAndWildcards) {
    auto p = Parse("8B ?? 0D ?");
    CHECK(p.has_value());
    if (!p) return;
    CHECK((p->bytes == std::vector<uint8_t>{0x8B, 0, 0x0D, 0}));
    CHECK((p->mask == std::vector<bool>{true, false, true, false}));
}

TEST(Pattern, RejectsBadText) {
    CHECK(!Parse(""));
    CHECK(!Parse("8G"));
    CHECK(!Parse("123"));
    CHECK(!Parse("8B  0D x"));
}

TEST(Pattern, FindsUniqueMatch) {
    const uint8_t buf[] = {0x90, 0x8B, 0x45, 0x0D, 0x90};
    auto r = FindUnique(buf, sizeof(buf), *Parse("8B ? 0D"));
    CHECK(r.has_value());
    CHECK(r && *r == reinterpret_cast<uintptr_t>(buf + 1));
}

TEST(Pattern, ScanRejectsZeroOrMultipleMatches) {
    const uint8_t none[] = {0x01, 0x02, 0x03};
    CHECK(!FindUnique(none, sizeof(none), *Parse("AA BB")));
    const uint8_t two[] = {0xAA, 0xBB, 0xAA, 0xBB};
    CHECK(!FindUnique(two, sizeof(two), *Parse("AA BB")));
    CHECK(FindAll(two, sizeof(two), *Parse("AA BB")).size() == 2);
}

TEST(Pattern, MatchAtBufferEnd) {
    const uint8_t buf[] = {0x00, 0x11, 0x22};
    auto r = FindUnique(buf, sizeof(buf), *Parse("11 22"));
    CHECK(r && *r == reinterpret_cast<uintptr_t>(buf + 1));
    CHECK(!FindUnique(buf, sizeof(buf), *Parse("00 11 22 33")));
}

#include "core/game_module.h"

TEST(Game, KnownBuildRecognised) {
    tp::game::ModuleInfo m;
    m.timeDateStamp = 0x511E9327;
    m.sizeOfImage = 0x012D4000;
    CHECK(tp::game::IsKnownBuild(m));
    m.timeDateStamp = 0x12345678;
    CHECK(!tp::game::IsKnownBuild(m));
}

TEST(Pattern, LeadingWildcardMatchesAtEdges) {
    const uint8_t data[] = {0x11, 0xAA, 0xBB, 0x00, 0x22, 0xAA, 0xBB};
    auto p = *tp::pattern::Parse("?? AA BB");
    auto all = tp::pattern::FindAll(data, sizeof(data), p);
    CHECK(all.size() == 2);
    CHECK(all[0] == reinterpret_cast<uintptr_t>(data));
    CHECK(all[1] == reinterpret_cast<uintptr_t>(data + 4));  // ends exactly at the buffer end
    CHECK(!tp::pattern::FindUnique(data, sizeof(data), p));
    CHECK(!tp::pattern::FindUnique(data, 1, p));  // anchor byte present but no room
}
