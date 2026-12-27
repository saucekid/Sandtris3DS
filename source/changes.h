#pragma once
// What changed in each version, the newest first: one plate for each on the ring of the version tag (tag.cpp). At most five lines of some
// thirty capitals, plain facts only. A version with more to say gets a second plate with the same number.
struct Change { const char* version; const char* line[5]; };
constexpr Change CHANGES[] = {
    {"1.1.0", {"2 NEW BOSSES", "BOSSES EASIER IN ENDLESS", "NEW BOSS INTROS", "DUST BAG ON THE LOWER SCREEN", "RESET PROGRESS IN OPTIONS"}},
    {"1.1.0", {"4 NEW HATS, 4 ACCESSORIES", "2 NEW OUTFITS, 8 NAME TOWELS", "NEW STATS AFTER A GAME", "FIXED HATS FLATTENING HEADS", nullptr}},
    {"1.1.0", {"2 NEW ROOMS IN THE KIOSK", "BOSS WARNING ON DEPTH METER", "NEW REPAIR ANIMATIONS", "SLOWER START IN ENDLESS", "FIXED BATHROBE CLIPPING"}},
    {"1.1.0", {"UPDATE CHECK ON TITLE SCREEN", "LOGO FOLLOWS THE CONSOLE BETTER", "L AND R TURN YOUR MII", nullptr, nullptr}},
    {"1.0.0", {"FIRST RELEASE", "7 BOSSES", "LOCAL AND ONLINE VERSUS", "KIOSK, BADGES, DAILY GOALS", nullptr}},
};
constexpr int CHANGED = sizeof CHANGES / sizeof *CHANGES;
