#pragma once
// What changed in each version, the newest first: one plate for each on the ring of the version tag (tag.cpp). At most five lines of some
// thirty capitals, plain facts only. A version with more to say gets a second plate with the same number.
struct Change { const char* version; const char* line[5]; };
constexpr Change CHANGES[] = {
    {"1.2.4", {"NEW TUTORIAL FOR FIRST GAMES", "HOW TO PLAY SHOWS EXAMPLES", "PLAY IT AGAIN IN OPTIONS", "FREEZE FOLLOWS THE SAND", nullptr}},
    {"1.2.3", {"2 NEW ROOMS IN THE KIOSK", "8 NEW MOVES FOR YOUR MII", "4 NEW THINGS TO CARRY", "12 NEW BADGES, 6 WIN PRIZES", "EASIER BOSSES COME FIRST"}},
    {"1.2.3", {"3D LOGO IN THE HOME MENU", "MENU SHOWS YOUR BEST DEPTH", "ARMS STAY OUT OF HEADS", "FEWER STUTTERS", "FIXED REMATCH AND SAVE BUGS"}},
    {"1.2.2", {"FIXED UPDATES ON CONSOLES", "SHOWS WHY AN UPDATE FAILED", "UPDATES ASK TO RESTART", "FIXED A SIGN IN VERSUS", "ONLINE PLAY NEEDS NO SETUP"}},
    {"1.2.1", {"FIXED HOME MENU FREEZING", "SMOOTHER SCREEN CHANGES", "MATCHES END MORE SAFELY", nullptr, nullptr}},
    {"1.2.0", {"UPDATES INSTALL IN THE GAME", "DOWNLOADS RESUME AFTER A CUT", "DAMAGED FILES ARE REFUSED", nullptr, nullptr}},
    {"1.1.0", {"2 NEW BOSSES", "BOSSES EASIER IN ENDLESS", "SLOWER START IN ENDLESS", "NEW BOSS INTROS", "BOSS WARNING ON DEPTH METER"}},
    {"1.1.0", {"2 NEW ROOMS IN THE KIOSK", "NEW HATS, OUTFITS AND TOWELS", "NEW STATS AFTER A GAME", "RESET PROGRESS IN OPTIONS", "FIXED HATS FLATTENING HEADS"}},
    {"1.0.0", {"FIRST RELEASE", "7 BOSSES", "LOCAL AND ONLINE VERSUS", "KIOSK, BADGES, DAILY GOALS", nullptr}},
};
constexpr int CHANGED = sizeof CHANGES / sizeof *CHANGES;
