// Exercise the release launcher's own parser and edit path on the packaged schema.
#include "launcher_schema.h"
#include <fstream>
#include <iostream>
#include <iterator>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed at line " << __LINE__ << " " << #test << '\n'; return 1; } } while (0)

int main(int argc, char** argv)
{
    using namespace dlvr::launcher;
    CHECK(argc == 2);
    std::ifstream f(argv[1], std::ios::binary);
    CHECK(f.good());
    const std::string schema((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::vector<SchemaRow> rows;
    std::string md5, why;
    if (!ParseSchema(schema, &rows, &md5, &why)) { std::cerr << why << '\n'; return 1; }
    const auto* lean = FindRow(rows, "comfort_body_lock_lean_cm");
    const auto* room = FindRow(rows, "roomscale_enable");
    CHECK(lean && room && lean->tab == "comfort" && lean->section == "main");
    CHECK(lean->type == "int" && lean->items.empty() && !lean->restart && !lean->locked);
    std::string cfg = "roomscale_enable=1\r\n";
    const auto* anim = FindRow(rows, "comfort_animation_lock");
    CHECK(anim && anim->tab == "comfort" && anim->section == "main");
    CHECK(anim->type == "bool" && !anim->restart && !anim->locked && Visible(*anim, cfg, rows));
    CHECK(CurrentValue(*anim, cfg) == "1");
    cfg = ApplyEdits(cfg, rows, {{anim->key, "0"}});
    CHECK(CurrentValue(*anim, cfg) == "0");
    CHECK(!Visible(*lean, cfg, rows) && Visible(*room, cfg, rows));
    CHECK(CurrentValue(*lean, cfg) == "25");
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "1"}});
    CHECK(Visible(*lean, cfg, rows) && !Visible(*room, cfg, rows));
    for (int i = 25; i >= 0; --i) {
        cfg = ApplyEdits(cfg, rows, {{lean->key, std::to_string(i)}});
        CHECK(CurrentValue(*lean, cfg) == std::to_string(i));
    }
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "0"}});
    CHECK(!Visible(*lean, cfg, rows) && Visible(*room, cfg, rows) && CurrentValue(*room, cfg) == "1");
    cfg = ApplyEdits(cfg, rows, {{"comfort_body_lock", "1"}});
    CHECK(Visible(*lean, cfg, rows) && CurrentValue(*lean, cfg) == "0");
    CHECK(Visible(*anim, cfg, rows) && CurrentValue(*anim, cfg) == "0");
    cfg = ApplyEdits(cfg, rows, {{anim->key, "1"}});
    CHECK(CurrentValue(*anim, cfg) == "1" && CurrentValue(*lean, cfg) == "0");
    std::cout << "Camera animation lock, Body Lock slider visibility, 0-25 cm edits and saved zero passed.\n";
}
