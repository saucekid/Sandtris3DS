#include "audio.h"
#include "selftest.h"
#include <3ds.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace snd {
namespace {
constexpr int RATE = 32000, MUSIC = 0, LAYERS = 5, POUR = 5, FIRST = 6, VOICES = 17, HUM = 18;     // channels 0-4: the music's layers
constexpr int BLOCK = 1024, FRAMES = 1017, BLOCKS = 1, BUFS = 16;    // a packed block; blocks to a buffer; 16 buffers are half a second
bool ok = false;
s16* fx = nullptr;
ndspWaveBuf voice[VOICES], rush, hum, stream[BUFS][LAYERS];
float gain[LAYERS] = {1, 1, 1, 0, 0}, goal[LAYERS] = {1, 1, 1, 0, 0}, speed = 1, pace = 1;
u32 now = 0;                                      // frames
// What each voice is doing. Nothing is cut: a voice that is wanted for something else goes out within six frames, and three are
// always being kept free that way, so what has just happened is heard at once.
struct Said { u8 kind; bool loops; s16 left; float v, pan, pitch, out; u32 at; } said[VOICES] = {};
struct Later { u8 kind; s16 in; float v, pitch, pan; } later_[6] = {};
constexpr int voiceAt(int i) { return i < HUM - FIRST ? FIRST + i : FIRST + i + 1; }     // around the one that hums
constexpr float GOES = 1 / 6.f;
s16* pcm = nullptr;
Sfx humming = SFX_KINDS, hummed = SFX_KINDS;
float humLevel = 0, humWant = 0, humRate = 1, humTo = 1;
float fxGain = 1, musicGain = 1, level = 0, want = 0, fade = 0, cutoff = 16000;
bool under = false;
int ducked = 0;
Song playing = SONG_NONE, next = SONG_NONE;
Thread thread = nullptr;
LightEvent wake;
volatile bool stop = false;
volatile int asked = SONG_NONE;                   // what the thread should be reading
int wrap = 0;

void mix(int ch, float v, float pan) {
    float m[12] = {};
    m[0] = v * std::min(1.f, 1 - pan);
    m[1] = v * std::min(1.f, 1 + pan);
    ndspChnSetMix(ch, m);
}

constexpr s16 STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr s8 TURN[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
void unpack(const u8* in, s16* out) {
    for (int c = 0; c < 2; c++) {
        const u8* h = in + c * 4;
        int p = (s16)(h[0] | h[1] << 8), k = std::min<int>(h[2], 88);
        s16* o = out + c;
        *o = (s16)p; o += 2;
        for (const u8* b = in + 8 + c * 4; b < in + BLOCK; b += 8)
            for (int j = 0; j < 8; j++) {
                const int n = b[j >> 1] >> (j & 1) * 4 & 15, s = STEP[k];
                int d = s >> 3;
                if (n & 1) d += s >> 2;
                if (n & 2) d += s >> 1;
                if (n & 4) d += s;
                p = std::clamp(n & 8 ? p - d : p + d, -32768, 32767);
                k = std::clamp(k + TURN[n & 7], 0, 88);
                *o = (s16)p; o += 2;
            }
    }
}

bool idle(const ndspWaveBuf& b) { return b.status == NDSP_WBUF_DONE || b.status == NDSP_WBUF_FREE; }
volatile bool filtered = false;
void ready(int c) {
    ndspChnReset(c);
    ndspChnSetInterp(c, c < LAYERS ? NDSP_INTERP_LINEAR : NDSP_INTERP_POLYPHASE);
    ndspChnSetRate(c, RATE);
    ndspChnSetFormat(c, c == MUSIC ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    mix(c, 0, 0);
}
// Clearing a channel leaves the scrap it was playing, a different length in each, so the layers would start apart. A reset
// leaves nothing. Silent until frame() sets the volumes again.
void clear() {
    for (int c = 0; c < LAYERS; c++) {
        ready(MUSIC + c);
        if (filtered) { ndspChnIirMonoSetParamsLowPassFilter(MUSIC + c, 520); ndspChnIirMonoSetEnable(MUSIC + c, true); }
    }
    for (auto& b : stream) for (auto& l : b) l.status = NDSP_WBUF_DONE;
}
// The sound chip takes what it is given every 5 ms. Waiting for it to have just done so means layers that start together
// are also taken together.
void afterTick() { const u32 f = ndspGetFrameCount(); for (int k = 0; k < 40 && ndspGetFrameCount() == f; k++) svcSleepThread(250'000); }
int place(int c) {                                 // where a layer is in the ring of buffers, in samples; -1: between two
    for (int i = 0; i < BUFS; i++) if (stream[i][c].status == NDSP_WBUF_PLAYING) return i * FRAMES * BLOCKS + (int)ndspChnGetSamplePos(MUSIC + c);
    return -1;
}
int apart(int c) {                                 // how far a layer is from the ground, 0 if that cannot be told right now
    constexpr int RING = BUFS * FRAMES * BLOCKS;
    const u32 f = ndspGetFrameCount();
    const int a = place(0), b = place(c);
    if (a < 0 || b < 0 || ndspGetFrameCount() != f) return 0;
    const int d = (b - a + RING) % RING;
    return d > RING / 2 ? d - RING : d;
}
bool together() { for (int c = 1; c < LAYERS; c++) if (std::abs(apart(c)) > 48) return false; return true; }
// After sleep or the HOME Menu the share of the second core has to be asked for again.
aptHookCookie cookie;
bool second = false;
void woken(APT_HookType t, void*) { if (second && (t == APTHOOK_ONRESTORE || t == APTHOOK_ONWAKEUP)) APT_SetAppCpuTimeLimit(30); }

void reader(void*) {
    FILE* f = nullptr;
    int open = SONG_NONE, tries = 0, wait = 0;       // starting again is a last resort: a second apart, three times a song
    static u8 in[BLOCK * BLOCKS * 3];
    static s16 pair[FRAMES * 2];
    while (!stop) {
        LightEvent_WaitTimeout(&wake, 12'000'000);
        const int a = asked;
        if (a != open) {
            clear();
            afterTick(); afterTick();             // let the reset through before the next song
            tries = wait = 0;
            if (f) std::fclose(f);
            f = a ? std::fopen(kSongs[a], "rb") : nullptr;
            open = a;
        }
        if (!f) continue;
        const int streams = kStreams[open], layers = streams == 1 ? 1 : LAYERS;
        static int off = 0;
        if (layers > 1 && tries < 3 && ++wait > 80) {
            if (static int held = 0; test::value("slip", 0) && ndspChnIsPlaying(MUSIC) && ++held == 200) {      // the self-test holds one layer back
                test::log("music: layer 3 held back");
                for (int k = 0; k < 60; k++) { ndspChnSetRate(MUSIC + 3, RATE * 2); svcSleepThread(500'000); }
            }
            off = together() ? 0 : off + 1;
            if (off > 2) { const int off1[4] = {apart(1), apart(2), apart(3), apart(4)}; off = wait = 0; tries++; clear(); afterTick(); afterTick(); test::log("music: a layer was %d %d %d %d samples off, started again", off1[0], off1[1], off1[2], off1[3]); }
        }
        for (int i = 0; i < 2; i++) {             // a little at a time, so it never holds up a frame
            bool busy = false;
            for (int c = 0; c < layers; c++) busy |= !idle(stream[wrap][c]);
            if (busy) break;
            const size_t need = BLOCK * BLOCKS * streams;
            size_t n = std::fread(in, 1, need, f);
            while (n < need) {                    // the end: straight on from the start
                std::fseek(f, 0, SEEK_SET);
                const size_t m = std::fread(in + n, 1, need - n, f);
                if (!m) { std::memset(in + n, 0, need - n); break; }
                n += m;
            }
            // one buffer: the stereo ground, then the four single layers
            s16* out = pcm + wrap * FRAMES * BLOCKS * (2 + LAYERS - 1);
            s16* at[LAYERS] = {out};
            for (int c = 1; c < LAYERS; c++) at[c] = out + FRAMES * BLOCKS * (1 + c);
            for (int k = 0; k < BLOCKS; k++) {
                unpack(in + k * streams * BLOCK, out + k * FRAMES * 2);
                for (int q = 1; q < streams; q++) {
                    unpack(in + (k * streams + q) * BLOCK, pair);
                    s16 *a = at[q * 2 - 1] + k * FRAMES, *b = at[q * 2] + k * FRAMES;
                    for (int j = 0; j < FRAMES; j++) { a[j] = pair[j * 2]; b[j] = pair[j * 2 + 1]; }
                }
            }
            DSP_FlushDataCache(out, FRAMES * BLOCKS * (streams == 1 ? 4 : 2 * (2 + LAYERS - 1)));
            for (int c = 0; c < layers; c++) {
                ndspWaveBuf& b = stream[wrap][c];
                std::memset(&b, 0, sizeof b);
                b.data_pcm16 = at[c];
                b.nsamples = FRAMES * BLOCKS;
            }
            if (layers > 1 && idle(stream[(wrap + BUFS - 1) % BUFS][0])) afterTick();           // from silence
            for (int c = 0; c < layers; c++) ndspChnWaveBufAdd(MUSIC + c, &stream[wrap][c]);     // together, so they start in the same moment
            wrap = (wrap + 1) % BUFS;
        }
    }
    if (f) std::fclose(f);
}
}

bool init() {
    if (R_FAILED(ndspInit())) return false;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    FILE* f = std::fopen("romfs:/sfx.bin", "rb");
    if (!f) { ndspExit(); return false; }
    std::fseek(f, 0, SEEK_END);
    const size_t n = std::ftell(f);
    std::rewind(f);
    fx = (s16*)linearAlloc(n);
    pcm = (s16*)linearAlloc(BUFS * BLOCKS * FRAMES * 2 * (2 + LAYERS - 1));
    const bool read = fx && pcm && std::fread(fx, 1, n, f) == n;
    std::fclose(f);
    if (!read) { linearFree(fx); linearFree(pcm); ndspExit(); return false; }
    DSP_FlushDataCache(fx, n);
    ndspSetClippingMode(NDSP_CLIP_SOFT);
    for (int c = 0; c <= FIRST + VOICES; c++) {
        ready(c);
    }
    const Take& t = kTakes[kGroups[SFX_POUR].first];
    rush.data_pcm16 = fx + t.at;
    rush.nsamples = t.n;
    rush.looping = true;
    ndspChnWaveBufAdd(POUR, &rush);
    LightEvent_Init(&wake, RESET_ONESHOT);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    // On the second core if the system lends us some of it, else above the game on the first.
    const bool lent = R_SUCCEEDED(APT_SetAppCpuTimeLimit(30));
    if (lent) thread = threadCreate(reader, nullptr, 0x4000, 0x18, 1, false);
    test::log("music thread on core %d", thread ? 1 : 0);
    second = thread;
    aptHook(&cookie, woken, nullptr);
    if (!thread) thread = threadCreate(reader, nullptr, 0x4000, prio - 1, -2, false);
    if (!thread) { aptUnhook(&cookie); ndspExit(); linearFree(fx); linearFree(pcm); return false; }
    return ok = true;
}
void quit() {
    if (!ok) return;
    ok = false;
    aptUnhook(&cookie);
    stop = true;
    LightEvent_Signal(&wake);
    threadJoin(thread, U64_MAX);
    threadFree(thread);
    ndspExit();
    linearFree(fx);
    linearFree(pcm);
}
bool working() { return ok; }

void play(Sfx s, float v, float pitch, float pan) {
    if (!ok || fxGain <= 0) return;
    const Group& g = kGroups[s];
    int same = 0, first = -1, best = -1, least = 0;
    auto worth = [](int i) { return said[i].v * said[i].out * std::min(1.f, said[i].left / 40.f); };
    for (int i = 0; i < VOICES; i++) {
        Said& q = said[i];
        if (idle(voice[i])) { if (best < 0) best = i; continue; }
        if (worth(i) < worth(least) || idle(voice[least])) least = i;
        if (q.kind != s || q.out < 1) continue;
        // the same thing twice in one moment is one thing, a little louder; two would only blur each other
        if (now - q.at < 3 && std::fabs(q.pitch - pitch) < .02f && std::fabs(q.pan - pan) < .3f) {
            q.v = std::min(1.2f, std::max(q.v, v) + .15f * std::min(q.v, v));
            mix(voiceAt(i), q.v * fxGain, q.pan);
            return;
        }
        same++;
        if (first < 0 || q.at < said[first].at) first = i;
    }
    if (same >= (kTakes[g.first].n > RATE ? 2 : 4)) said[first].out = 1 - GOES;         // an echo of an echo of an echo: the oldest makes room
    if (best < 0) { if (worth(least) > v) return; best = least; }
    static int last[SFX_KINDS];
    int k = g.count > 1 ? std::rand() % g.count : 0;
    if (g.count > 1 && k == last[s]) k = (k + 1) % g.count;
    last[s] = k;
    const Take& t = kTakes[g.first + k];
    ndspWaveBuf& w = voice[best];
    const int c = voiceAt(best);
    ndspChnWaveBufClear(c);
    std::memset(&w, 0, sizeof w);
    w.data_pcm16 = fx + t.at;
    w.nsamples = t.n;
    ndspChnSetRate(c, RATE * pitch);
    mix(c, v * fxGain, pan);
    ndspChnWaveBufAdd(c, &w);
    said[best] = {(u8)s, endless(s), (s16)(t.n * 60 / (RATE * pitch)), v, pan, pitch, 1, now};
    if (test::value("ears", 0)) test::log("ear %lu %d %d %.3f %.3f %.2f", (unsigned long)now, (int)s, g.first + k, v, pitch, pan);
}
void later(Sfx s, int in, float v, float pitch, float pan) {
    if (Later* q = std::find_if(later_, later_ + 6, [](const Later& l) { return !l.in; }); q != later_ + 6) *q = {(u8)s, (s16)std::max(1, in), v, pitch, pan};
}
static void voices() {
    now++;
    for (auto& q : later_) if (q.in && !--q.in) play((Sfx)q.kind, q.v, q.pitch, q.pan);
    int spare = 0, least = -1;
    for (int i = 0; i < VOICES; i++) {
        Said& q = said[i];
        if (idle(voice[i])) { spare++; continue; }
        if (q.left > 0) q.left--;
        if (q.out < 1) {
            q.out -= GOES;
            if (q.out <= 0) { ndspChnWaveBufClear(voiceAt(i)); voice[i].status = NDSP_WBUF_DONE; }
            else mix(voiceAt(i), q.v * q.out * fxGain, q.pan);
            spare++;
        } else {
            if (q.loops && q.left < 30) mix(voiceAt(i), q.v * (q.left / 30.f) * fxGain, q.pan);     // half a second to run out in
            if (now - q.at > 12 && (least < 0 || q.v * std::min(1.f, q.left / 40.f) < said[least].v * std::min(1.f, said[least].left / 40.f))) least = i;
        }
    }
    if (spare < 3 && least >= 0) { said[least].out = 1 - GOES; if (test::value("ears", 0)) test::log("ear %lu away %d", (unsigned long)now, said[least].kind); }
}
// Lasts for this frame only: whoever has sand running says so every frame, and it falls silent by itself.
void pour(float l) { want = std::clamp(l, 0.f, 1.f); }
void drone(Sfx s, float l, float p) { hummed = s; humWant = std::clamp(l, 0.f, 1.f); humTo = p; }
void song(Song s) {
    if (s != next && kStreams[s] > 1 && kStreams[next] <= 1) mood(0, 1, 0, 0);       // a new game starts without drums
    next = s;
}
void mood(float beat, float tune, float joy, float heat, float r) {
    const float g[LAYERS] = {1, beat, tune, joy, heat};
    std::copy(g, g + LAYERS, goal);
    pace = r;
}
void muffle(bool u) { under = u; }
void duck(int n) { ducked = std::max(ducked, n); }
void volumes(int m, int e) { static const float k[6] = {0, .12f, .28f, .5f, .75f, 1}; musicGain = k[m]; fxGain = k[e]; }

void frame() {
    if (!ok) return;
    voices();
    level += (want - level) * (want > level ? .25f : .08f);
    want = 0;
    if (level < .002f) level = 0;
    mix(POUR, level * fxGain, 0);
    ndspChnSetRate(POUR, RATE * (.85f + .3f * level));
    if (hummed != humming) humWant = 0;               // another one: this one goes down first
    humLevel += (humWant - humLevel) * (humWant > humLevel ? .16f : .10f);
    humRate += (humTo - humRate) * .10f;
    humWant = 0;
    if (humLevel < .003f) {
        humLevel = 0;
        if (hummed != humming) {
            humming = hummed;
            ndspChnReset(HUM); ready(HUM);
            const Take& t = kTakes[kGroups[humming].first];
            std::memset(&hum, 0, sizeof hum);
            hum.data_pcm16 = fx + t.at; hum.nsamples = t.n; hum.looping = true;
            ndspChnWaveBufAdd(HUM, &hum);
        }
    }
    mix(HUM, humLevel * fxGain * (under ? .3f : 1), 0);
    if (humming != SFX_KINDS) ndspChnSetRate(HUM, RATE * humRate);
    if (next != playing) {
        fade -= kStreams[playing] > 1 && next == SONG_NONE ? 1 / 55.f : 1 / 24.f;       // the end of a game: it runs down
        if (fade <= 0) { fade = 0; playing = next; asked = playing; LightEvent_Signal(&wake); }
    } else fade = std::min(1.f, fade + 1 / 12.f);
    static float dip = 1;
    dip += ((ducked > 0 ? .35f : 1) - dip) * .12f;
    if (ducked) ducked--;
    const bool layered = kStreams[playing] > 1;
    speed += ((layered ? next == SONG_NONE ? .55f : pace : 1) - speed) * (next == SONG_NONE ? .03f : pace < .8f || speed < .8f ? .07f : .02f);
    static float swing = 0;
    swing += .03f;
    const float pans[LAYERS] = {0, 0, .1f, .5f * std::sin(swing), 0};             // the glitter wanders from side to side
    for (int c = 0; c < LAYERS; c++) {
        gain[c] += (goal[c] - gain[c]) * (goal[c] > gain[c] ? .10f : .025f);       // in at once, out slowly
        mix(MUSIC + c, musicGain * fade * dip * (under ? .7f : 1) * (layered && c ? gain[c] : 1), pans[c]);
        ndspChnSetRate(MUSIC + c, RATE * speed);
    }
    const float to = under ? 520 : 9000;
    if (std::fabs(cutoff - to) > 20) {
        cutoff += (to - cutoff) * .16f;
        const bool on = cutoff < 7600;            // near the top the filter's fixed-point numbers are no good
        filtered = on;
        for (int c = 0; c < LAYERS; c++) {
            if (on) ndspChnIirMonoSetParamsLowPassFilter(MUSIC + c, cutoff);
            ndspChnIirMonoSetEnable(MUSIC + c, on);
        }
    }
    static u32 tick = 0;
    if (++tick % 150 == 0 && test::value("hear", 0)) { test::log("sand noise %.3f", level); test::log("music %d at %lu %lu %lu, beat %.2f tune %.2f joy %.2f heat %.2f speed %.3f, dropped %lu", playing, (unsigned long)ndspChnGetSamplePos(0), (unsigned long)ndspChnGetSamplePos(1), (unsigned long)ndspChnGetSamplePos(4), gain[1], gain[2], gain[3], gain[4], speed, (unsigned long)ndspGetDroppedFrames()); }
}
}
