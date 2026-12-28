#include "stand.h"

#include "assets.h"
#include "atlas.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace stand {

namespace {

// ---- Where everything goes ----

struct V { float x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V of(const float* p) { return {p[0], p[1], p[2]}; }
V unit(V a, V other) { const float l = std::sqrt(dot(a, a)); return l > 1e-4f ? a * (1 / l) : other; }
V mix(V a, V b, float k) { return a + (b - a) * k; }
void put(float* to, V v) { to[0] = v.x, to[1] = v.y, to[2] = v.z; }
float smooth(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3 - 2 * x); }
float ramp(float t, float from, float to) { return smooth((t - from) / (to - from)); }
float rand(int n) { const float v = std::sin(n * 127.1f + 3.3f) * 43758.547f; return v - std::floor(v); }

// What each tube is plugged into: a capsule (5 and 6 are always the right arm here), how far along it, from which side (right, ahead, up).
struct Plug { int cap; float along; V side; float x, y; V out; };  // x, y: where it leaves the plate; out: the way it sets off
constexpr Plug kPlugs[kTubes] = {
    {5, 0.50f, {1.0f, -0.35f, 0.2f}, 0.130f, 0.010f, {0.55f, -0.10f, -0.6f}},
    {5, 0.92f, {0.55f, -1.0f, 0.0f}, 0.100f, -0.055f, {0.45f, -0.55f, -0.7f}},
    {6, 0.38f, {1.0f, -0.2f, 0.4f}, 0.150f, -0.020f, {0.85f, -0.25f, -0.6f}},
    {6, 0.74f, {0.7f, -0.6f, 0.6f}, 0.120f, -0.045f, {0.75f, -0.55f, -0.8f}},
    {1, 0.45f, {0.75f, -1.0f, 0.0f}, -0.020f, -0.050f, {-0.10f, -0.80f, -0.5f}},
    {1, 0.05f, {0.15f, -1.0f, 0.0f}, -0.070f, -0.035f, {-0.45f, -0.80f, -0.6f}},
    {0, 0.55f, {1.0f, -0.75f, 0.0f}, 0.040f, -0.060f, {0.25f, -0.75f, -0.9f}},
    {1, 0.35f, {0.85f, 1.0f, 0.0f}, 0.060f, 0.040f, {0.25f, 0.80f, -0.4f}},
    {-1, 0.56f, {0.10f, -0.10f, 0}, 0.075f, -0.050f, {0.20f, -0.55f, -0.8f}},
    {-1, 0.48f, {0.16f, -0.06f, 0}, 0.140f, -0.035f, {0.55f, -0.40f, -0.8f}},
    {-1, 0.62f, {0.03f, -0.13f, 0}, 0.010f, -0.055f, {0.02f, -0.65f, -0.8f}},
    {-1, 0.42f, {-0.07f, -0.10f, 0}, -0.050f, -0.050f, {-0.25f, -0.60f, -0.8f}}};

struct Frame {
    V right, ahead, up, at;
    V out(V v) const { return right * v.x + ahead * v.y + up * v.z; }
    V point(V v) const { return at + out(v); }
};
void put(float (*to)[4], const Frame& f, float size) {
    put(to[0], f.right), put(to[1], f.ahead), put(to[2], f.up), put(to[3], f.at);
    to[3][3] = size;
}

}  // namespace

void place(const Rig& rig, const mandom::Look& look, double dt, Moves& moves, Told& told) {
    told = {};
    // Stopped, everything on it all but stands still; going back, it moves the wrong way round and faster.
    moves.clock += dt;
    moves.sway += dt * (look.back > 0 ? -(0.5 + 2.2 * look.pull) : look.left < 1 ? 0.8 : 0.35);
    moves.pulse += dt * (0.25 + 1.6 * look.pull);
    if (!look.on || !rig.caps || look.solid <= 0) return;
    const Capsule* caps = rig.caps;
    const V hips = of(caps[0].a), neck = of(caps[1].b), one = of(caps[4].a), two = of(caps[4].b);
    const V ahead = of(rig.ahead), up = of(rig.up), right = of(rig.right);
    const bool first = dot(one - two, right) > 0;  // whose shoulder is the right one
    const Capsule* arm = caps + (first ? 5 : 8);

    // Upright with his back, and turned as his shoulders are.
    Frame body;
    body.up = unit(unit(neck - hips, up) + up * 0.6f, up);
    V across = unit(first ? one - two : two - one, right) + right * 0.5f;
    body.right = unit(across - body.up * dot(across, body.up), right);
    body.ahead = cross(body.right, body.up);  // the eye's axes are a left hand
    if (dot(body.ahead, ahead) < -0.5f) body.ahead = body.ahead * -1, body.right = body.right * -1;
    const float t = static_cast<float>(moves.sway), size = 0.92f + 0.08f * look.solid;
    const V middle = (one + two) * 0.5f;
    body.at = middle;
    body.at = body.point({0.230f, -0.105f, 0.135f + 0.007f * std::sin(t * 1.9f) - (1 - look.solid) * 0.05f});
    // It leans a little, and a tick goes through it.
    const float lean = 0.035f * std::sin(t * 1.3f + 1) - 0.05f * look.tick;
    const V flat = body.right;
    body.right = flat * std::cos(lean) + body.up * std::sin(lean), body.up = body.up * std::cos(lean) - flat * std::sin(lean);
    const float seen = rig.stand ? smooth((body.at.z / std::max(rig.focal, 0.5f) - 0.75f) / 0.55f) : 0;  // not when it would fill the screen

    float low[2] = {1e6f, 1e6f}, high[2] = {-1e6f, -1e6f};
    const auto cover = [&](V p, float r) {
        const float z = std::max(p.z - r, 0.05f);
        const float x = p.x * rig.focal / z, y = p.y * rig.focal / z, more = r * rig.focal / z;
        low[0] = std::min(low[0], x - more), high[0] = std::max(high[0], x + more), low[1] = std::min(low[1], y - more), high[1] = std::max(high[1], y + more);
    };
    if (seen > 0) {
        put(told.body, body, size);
        cover(body.point({0.015f, 0, 0.12f}), 0.25f);
        for (int i = 0; i < kTubes; i++) {
            const Plug& p = kPlugs[i];
            const float own = i * 1.7f;
            V at[4], in;
            at[0] = body.point(V{p.x, p.y, -0.026f} * size);
            const V off = body.out(unit(p.out, {0, 0, -1}));
            if (p.cap >= 0) {
                const Capsule& c = p.cap == 5 || p.cap == 6 ? arm[p.cap - 5] : caps[p.cap];
                const V a = of(c.a), b = of(c.b), along = unit(b - a, body.up), side = body.out(p.side);
                in = unit(side - along * dot(side, along), body.right);
                at[3] = mix(a, b, p.along) + in * (c.ra + (c.rb - c.ra) * p.along + 0.012f);
                const float way = std::sqrt(dot(at[3] - at[0], at[3] - at[0]));
                at[1] = at[0] + off * (way * 0.42f + 0.05f);
                at[2] = at[3] + in * (way * 0.30f + 0.055f) + body.up * 0.02f;
            } else {
                // loose ends, hanging down and feeling about
                const V down = unit(up * -1 + body.out(p.side) * 1.2f, up * -1);
                const V drift = body.right * std::sin(t * 1.4f + own) * 0.060f + body.ahead * std::cos(t * 1.1f + own * 2) * 0.050f;
                at[1] = at[0] + off * (p.along * 0.38f) + drift * 0.25f;
                at[3] = at[0] + down * p.along + body.out({p.side.x * 0.5f, p.side.y * 0.5f, 0}) + drift + up * 0.03f * std::sin(t * 1.7f + own);
                at[2] = mix(at[1], at[3], 0.60f) + off * 0.07f - drift * 0.7f;
                in = off;
            }
            Tube& tube = told.tubes[i];
            for (int k = 0; k < 4; k++) put(tube.at[k], at[k]), cover(at[k], 0.05f);
            // Any way across the curve will do, but the same one all along it, and never the way the curve itself goes.
            const V ways[] = {unit(cross(at[1] - at[0], at[3] - at[0]), body.ahead), body.ahead, body.right, body.up};
            float least = 9, length = 0;
            V old = at[0];
            for (const V& way : ways) {
                float most = 0;
                for (int k = 0; k <= 10; k++) {
                    const float u = k / 10.0f, v = 1 - u;
                    most = std::max(most, std::fabs(dot(way, unit((at[1] - at[0]) * (v * v) + (at[2] - at[1]) * (2 * u * v) + (at[3] - at[2]) * (u * u), body.up))));
                }
                if (most < least - 0.05f) least = most, put(tube.bow, way);
            }
            for (int k = 1; k <= 10; k++) {
                const float u = k / 10.0f, v = 1 - u;
                const V next = at[0] * (v * v * v) + at[1] * (3 * v * v * u) + at[2] * (3 * v * u * u) + at[3] * (u * u * u), d = next - old;
                length += std::sqrt(dot(d, d)), old = next;
            }
            tube.bow[3] = length;
            tube.at[0][3] = 0.0112f - 0.0014f * rand(i), tube.at[1][3] = p.cap >= 0 ? 0.009f : 0.016f, tube.at[2][3] = t * 1.6f + own, tube.at[3][3] = p.cap < 0;
        }
    }
    if (rig.wrist) {
        const V elbow = of(arm[1].a), wrist = of(arm[1].b);
        const float away = wrist.z;
        if (away > 0.35f) {
            Frame w;
            w.ahead = unit(wrist - elbow, up);
            const V from = wrist - mix(hips, neck, 0.55f), out = from * 1.4f + up * 0.10f;
            w.up = unit(out - w.ahead * dot(out, w.ahead), right);
            w.right = cross(w.up, w.ahead);
            w.at = wrist - w.ahead * 0.022f + w.up * 0.027f;
            put(told.watch, w, 1.12f);
            cover(w.at, 0.07f);
        }
    }
    if (high[0] <= low[0]) return;
    told.any = 1;
    told.look[0] = look.solid * (rig.stand ? std::max(seen, seen > 0 ? 0.0f : 1.0f) : 1), told.look[1] = look.back, told.look[2] = look.tick, told.look[3] = static_cast<float>(moves.clock);
    told.size[2] = static_cast<float>(moves.pulse - std::floor(moves.pulse)), told.size[3] = look.pull;
    told.eye[0] = rig.focal;
    // Light from above on the left, a little from behind the eye: where it comes from on the page.
    put(told.light, unit({-0.42f, 0.78f, -0.46f}, {0, 1, 0}));
    told.crop[0] = low[0], told.crop[1] = 0.5f - high[1], told.crop[2] = high[0], told.crop[3] = 0.5f - low[1];  // draw() knows how wide the screen is
}

// ---- What is written over it ----

namespace {
struct Spot { const atlas::Rect* what; float x, y, high, from; };
// Stopped, there is a rumble in the air; the page it is named on has what he says too.
// Three pages of each, or two turns in a row look the same.
constexpr Spot kRumble[3][4] = {
    {{&atlas::kGo1, -0.700f, 0.200f, 0.270f, 0.10f}, {&atlas::kGo2, 0.690f, 0.190f, 0.190f, 0.18f}, {&atlas::kGo3, -0.640f, 0.560f, 0.200f, 0.26f}, {&atlas::kGo4, 0.660f, 0.640f, 0.230f, 0.34f}},
    {{&atlas::kGo4, 0.710f, 0.250f, 0.290f, 0.10f}, {&atlas::kGo3, 0.590f, 0.520f, 0.200f, 0.18f}, {&atlas::kGo2, 0.730f, 0.740f, 0.160f, 0.26f}, {&atlas::kGo1, -0.690f, 0.680f, 0.250f, 0.34f}},
    {{&atlas::kGo2, -0.560f, 0.150f, 0.180f, 0.10f}, {&atlas::kGo1, -0.730f, 0.370f, 0.240f, 0.18f}, {&atlas::kGo4, -0.650f, 0.670f, 0.290f, 0.26f}, {&atlas::kGo3, 0.700f, 0.340f, 0.250f, 0.34f}},
};
constexpr Spot kNamed[] = {{&atlas::kGo1, -0.330f, 0.160f, 0.200f, 0.10f}, {&atlas::kGo2, -0.700f, 0.140f, 0.170f, 0.18f}, {&atlas::kGo3, 0.360f, 0.740f, 0.170f, 0.26f}, {&atlas::kGo4, -0.300f, 0.750f, 0.170f, 0.34f}};
constexpr Spot kSaid[] = {{&atlas::kOnly, 0.520f, 0.200f, 0.300f, 0.75f}, {&atlas::kNoMore, 0.720f, 0.690f, 0.260f, 1.20f}, {&atlas::kTurnBack, -0.690f, 0.420f, 0.400f, 1.65f}, {&atlas::kAbility, -0.470f, 0.760f, 0.280f, 2.05f}};
constexpr Spot kName = {&atlas::kName, 0.520f, 0.435f, 0.130f, 2.78f};  // when he says it
constexpr Spot kBack[3][5] = {
    {{&atlas::kDo, -0.700f, 0.210f, 0.330f, 0.00f}, {&atlas::kGu, 0.700f, 0.300f, 0.430f, 0.09f}, {&atlas::kOo, 0.560f, 0.590f, 0.190f, 0.18f}, {&atlas::kO1, -0.640f, 0.660f, 0.340f, 0.27f}, {&atlas::kO2, 0.740f, 0.810f, 0.290f, 0.36f}},
    {{&atlas::kDo, 0.680f, 0.200f, 0.350f, 0.00f}, {&atlas::kGu, 0.660f, 0.590f, 0.400f, 0.09f}, {&atlas::kOo, -0.560f, 0.170f, 0.190f, 0.18f}, {&atlas::kO1, -0.720f, 0.420f, 0.330f, 0.27f}, {&atlas::kO2, -0.620f, 0.760f, 0.290f, 0.36f}},
    {{&atlas::kDo, -0.600f, 0.190f, 0.300f, 0.00f}, {&atlas::kGu, -0.700f, 0.560f, 0.440f, 0.09f}, {&atlas::kOo, 0.740f, 0.170f, 0.200f, 0.18f}, {&atlas::kO1, 0.600f, 0.410f, 0.330f, 0.27f}, {&atlas::kO2, 0.710f, 0.740f, 0.310f, 0.36f}},
};

void add(Told& told, const atlas::Rect& r, float x, float y, float high, float seen, float turned = 0, float white = 0) {
    if (told.count >= kMostSprites || seen <= 0.004f) return;
    told.sprites[told.count++] = {{x, y, high * r.w / r.h, high}, {r.x / atlas::kWide, r.y / atlas::kHigh, r.w / atlas::kWide, r.h / atlas::kHigh}, {seen, turned, white, 0}};
}
}  // namespace

void letters(const mandom::Look& look, const Dial& dial, bool words, Told& told) {
    told.count = 0;
    if (!look.on) return;
    // The figures: in red on the page it is named on, in green on the way back.
    const float R = dial.radius;
    const auto figure = [&](const atlas::Rect& r, float angle, float seen) {
        const float a = angle + dial.tilt;
        add(told, r, dial.x + 0.69f * R * std::sin(a), dial.y - 0.69f * R * std::cos(a), 0.100f * R * r.h / 150, seen * dial.solid, dial.tilt * 0.4f);
    };
    figure(atlas::kSixtyRed, 0, 1 - look.back), figure(atlas::kSixtyGreen, 0, look.back);
    figure(atlas::kFiveRed, 0.5235988f, 1 - look.back), figure(atlas::kFiveGreen, 0.5235988f, look.back);
    if (!words) return;
    const float t = look.since;
    const int beat = static_cast<int>(t * 12);
    const auto shout = [&](const Spot& s, float since, float seen, float shake, int n) {
        const float in = std::clamp(since / 0.10f, 0.0f, 1.0f), big = 1 + 0.45f * (1 - in) * (1 - in);
        add(told, *s.what, s.x + (rand(beat * 7 + n) - 0.5f) * shake, s.y + (rand(beat * 13 + n * 5) - 0.5f) * shake, s.high * big, seen * smooth(in), 0, 1 - in);
    };
    const float still = std::clamp(1 - look.back * 3, 0.0f, 1.0f);  // gone before the other letters come
    int n = 0;
    const int page = std::max(look.turns - 1, 0) % 3;
    if (look.page) {
        for (const Spot& s : kNamed) if (t > s.from) shout(s, t - s.from, still * look.left, 0.007f, n++);
        for (const Spot& s : kSaid) if (t > s.from) shout(s, t - s.from, still * look.left, 0, n++);
        if (t > kName.from) shout(kName, t - kName.from, still * look.left, 0.004f, n++);
    } else {
        for (const Spot& s : kRumble[page]) if (t > s.from) shout(s, t - s.from, still * look.left, 0.007f, n++);
    }
    for (const Spot& s : kBack[page])
        if (look.gone > s.from) shout(s, look.gone - s.from, look.left * look.left, 0.006f + 0.006f * look.tick, n++);
}

// ---- Drawing it: on the thread that presents ----

namespace {
constexpr char kShader[] = R"(
struct Tube { float4 at[4]; float4 bow; };
struct Sprite { float4 at, from, look; };
cbuffer Told : register(b0) {
    float4 eye, crop, look, size;
    float4 body[4], wrist[4];
    float4 light;
    Tube tubes[12];
    Sprite sprites[24];
    int4 count;
};
Texture2D atlas : register(t0);
Texture2D<float> depth : register(t1);
Texture2D drawn : register(t2);
SamplerState smooth : register(s0);

struct In { float3 at : POSITION; float3 n : NORMAL; float3 e : EDGE; uint mat : MAT; uint part : PART; };
struct Corner { float4 at : SV_Position; float3 eyeAt : EYE; float3 n : NORMAL; float4 own : OWN; nointerpolation uint mat : MAT; nointerpolation uint part : PART; };

float3 curve(Tube t, float u, float3 across) {
    float v = 1 - u;
    float3 p = t.at[0].xyz * (v * v * v) + t.at[1].xyz * (3 * v * v * u) + t.at[2].xyz * (3 * v * u * u) + t.at[3].xyz * (u * u * u);
    float loose = t.at[3].w, held = lerp(sin(u * 3.14159265), u, loose), a = t.at[2].w;
    return p + across * (t.at[1].w * held * sin(u * 9.0 - a)) + cross(across, normalize(t.at[3].xyz - t.at[0].xyz)) * (t.at[1].w * 0.7 * held * sin(u * 7.0 - a * 0.8 + 1));
}
void frameAt(Tube t, float u, out float3 at, out float3 one, out float3 two, out float3 along) {
    float a = max(u - 0.01, 0), b = min(u + 0.01, 1);
    at = curve(t, u, t.bow.xyz);
    along = normalize(curve(t, b, t.bow.xyz) - curve(t, a, t.bow.xyz));
    one = normalize(t.bow.xyz - along * dot(t.bow.xyz, along));
    two = cross(one, along);
}
Corner corner(In v, float ink) {
    Corner o;
    float3 p, n, e;
    o.own = float4(v.at, 0);
    if (v.part < 2) {
        float4 f[4] = body;
        if (v.part == 1) f = wrist;
        float big = f[3].w;
        p = f[3].xyz + (f[0].xyz * v.at.x + f[1].xyz * v.at.y + f[2].xyz * v.at.z) * big;
        n = f[0].xyz * v.n.x + f[1].xyz * v.n.y + f[2].xyz * v.n.z, e = f[0].xyz * v.e.x + f[1].xyz * v.e.y + f[2].xyz * v.e.z;
        if (big <= 0) p = 0;
    } else {
        Tube t = tubes[(v.part - 2) % 12];
        float3 at, one, two, along;
        bool clamp_ = v.part >= 14;
        frameAt(t, clamp_ ? 1 : v.at.x, at, one, two, along);
        float r = t.at[0].w * (clamp_ ? 1 : 1 + 0.10 * sin(v.at.x * t.bow.w * 260));  // ribs
        if (clamp_) p = at + one * v.at.x + two * v.at.y + along * v.at.z, n = one * v.n.x + two * v.n.y + along * v.n.z, e = one * v.e.x + two * v.e.y + along * v.e.z;
        else p = at + (one * v.at.y + two * v.at.z) * r, n = one * v.at.y + two * v.at.z, e = n, o.own = float4(v.at.x * t.bow.w, atan2(v.at.z, v.at.y), v.at.x, 0);
        if (body[3].w <= 0) p = 0;
    }
    float many = eye.x * eye.w / max(p.z, 0.05);  // pixels in a metre
    p += e * ink * clamp(0.0026 * many, 0.8, 2.4) / many;
    o.eyeAt = p, o.n = n, o.mat = v.mat, o.part = v.part;
    float2 wide = crop.zw - crop.xy, at2 = float2(p.x * eye.x - crop.x * p.z, 0.5 * p.z - p.y * eye.x - crop.y * p.z) / wide;
    o.at = float4(at2.x * 2 - p.z, p.z - at2.y * 2, 0.05, p.z);
    return o;
}
Corner solidVs(In v) { return corner(v, 0); }
Corner inkVs(In v) { return corner(v, 1); }

float rand3(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
float cloud(float3 p) {
    float3 i = floor(p), k = smoothstep(0, 1, p - i);
    float4 a = float4(rand3(i), rand3(i + float3(1, 0, 0)), rand3(i + float3(0, 1, 0)), rand3(i + float3(1, 1, 0)));
    float4 b = float4(rand3(i + float3(0, 0, 1)), rand3(i + float3(1, 0, 1)), rand3(i + float3(0, 1, 1)), rand3(i + 1));
    float4 c = lerp(a, b, k.z);
    return lerp(lerp(c.x, c.y, k.x), lerp(c.z, c.w, k.x), k.y);
}
// 1 where nothing of the game's stands before it.
float free(float2 at, float ahead) {
    uint w, h;
    depth.GetDimensions(w, h);
    float2 uv = float2(lerp(crop.x, crop.z, at.x / size.x) / eye.y + 0.5, lerp(crop.y, crop.w, at.y / size.y)), p = uv * float2(w, h) - 0.5, k = frac(p);
    float mine = eye.z / (ahead - 0.015 - ahead * 0.004);
    int2 i = int2(floor(p)), most = int2(w, h) - 1;
    float4 d = float4(depth.Load(int3(clamp(i, 0, most), 0)), depth.Load(int3(clamp(i + int2(1, 0), 0, most), 0)), depth.Load(int3(clamp(i + int2(0, 1), 0, most), 0)), depth.Load(int3(clamp(i + 1, 0, most), 0)));
    d = step(d, mine);
    return smoothstep(0.2, 0.8, lerp(lerp(d.x, d.y, k.x), lerp(d.z, d.w, k.x), k.y));
}
float3 hex(uint c) { return float3(c >> 16 & 255, c >> 8 & 255, c & 255) / 255; }
static const uint kMid[10] = {0x8E3F5E, 0x3A1428, 0xC9A23F, 0xC9A23F, 0x8C4F50, 0x8B3A50, 0xD2A63C, 0xF3E7C4, 0x3A1410, 0x5E2840};
static const uint kHigh[10] = {0xD493B8, 0x7A3A5C, 0xF6E3A0, 0xF6E3A0, 0xC79A92, 0xE4A8B8, 0xFBEBAE, 0xFFFFF4, 0x5A2A20, 0x9A5C7C};
static const uint kLow[10] = {0x4A1B33, 0x1C0714, 0x6A4418, 0x6A4418, 0x4A2528, 0x40141F, 0x74481A, 0xB49A78, 0x1C0806, 0x2C0F1E};

float4 inkPs(Corner c) : SV_Target {
    float a = look.x * free(c.at.xy, c.eyeAt.z);
    return float4(lerp(hex(0x1A0612), hex(0xB050D0), look.y * 0.55) * a, a);
}
float4 solidPs(Corner c) : SV_Target {
    float a = look.x * free(c.at.xy, c.eyeAt.z);
    float3 n = normalize(c.n), v = -normalize(c.eyeAt), l = light.xyz;
    bool tube = c.part >= 2 && c.part < 14;
    float d = dot(n, l), shine = dot(n, normalize(l + v)), rim = 1 - saturate(dot(n, v));
    float rough = c.mat == 0 || c.mat == 4 || c.mat == 9 ? cloud(c.own.xyz * 42) - 0.5 : 0;
    d += rough * 0.22;
    float aa = fwidth(d) + 0.02;
    float dark = 1 - smoothstep(-aa, aa, d + 0.05), bright = c.mat == 2 || c.mat == 3 || c.mat == 6 || tube ? smoothstep(0.86, 0.90, shine) : smoothstep(0.90, 0.94, shine) * smoothstep(-0.05, 0.05, rough + 0.12);
    // drawn shadow: strokes that go round the form, thicker the darker it is
    float stroke = tube ? c.own.x * 170 + sin(c.own.y) * 0.5 : c.part == 0 ? (c.own.z + c.own.x * 0.55) * 130 + rough * 0.6 : c.own.y * 260;
    float w = fwidth(stroke), full = saturate((0.38 - d) / 0.55) * 0.62, line_ = smoothstep(full + w * 0.5 + 0.02, full - w * 0.5 - 0.02, abs(frac(stroke) - 0.5) * 2);
    line_ = lerp(line_, full, saturate(w * 1.3 - 0.4)) * (d < 0.40);
    float3 mid = hex(kMid[c.mat]), high = hex(kHigh[c.mat]), low = hex(kLow[c.mat]);
    float3 col = lerp(mid, lerp(mid, high, 0.45), smoothstep(0.55 - aa, 0.55 + aa, d));
    col = lerp(col, low, max(dark, line_ * 0.85));
    col = lerp(col, high, bright * (1 - dark));
    col = lerp(col, lerp(low, high, 0.45), smoothstep(0.70, 0.78, rim) * dark * 0.7);  // light from behind, in the shadow
    // Going back it is ink like everybody else, but for its light.
    float3 ink = lerp(hex(0x120318), hex(0x3A1050), smoothstep(0.1, 0.6, d));
    ink = lerp(ink, hex(0xB34AD2), line_ * (1 - dark) * 0.9);
    ink = lerp(ink, hex(0xECC4FA), max(bright, smoothstep(0.72, 0.80, rim) * dark));
    if (c.mat == 2 || c.mat == 3 || c.mat == 6) ink = lerp(ink, hex(0xF3B9F0), smoothstep(0.3, 0.45, d) * 0.7);
    col = lerp(col, ink, look.y);
    // What it takes out of him, or puts back.
    if (tube) {
        float at = frac(c.own.z * 1.5 - size.z), bump = smoothstep(0.80, 0.90, at) * smoothstep(1.0, 0.94, at);
        col = lerp(col, lerp(high, hex(0xFFE6FF), look.y), bump * (0.35 + 0.55 * look.y) * (d > -0.2 ? 1 : 0.4));
    }
    col += look.z * 0.10;
    return float4(saturate(col) * a, a);
}

struct Quad { float4 at : SV_Position; float2 uv : UV; nointerpolation float2 look : LOOK; };
Quad overVs(uint id : SV_VertexID) {
    float2 k = float2(id & 1, id >> 1);
    Quad o;
    float2 p = lerp(crop.xy, crop.zw, k);
    o.at = float4(p.x / eye.y * 2, 1 - 2 * p.y, 0, 1);
    o.uv = k * size.xy / 1024;
    o.look = 1;
    return o;
}
float4 overPs(Quad q) : SV_Target { return drawn.SampleLevel(smooth, q.uv, 0); }
Quad wordVs(uint id : SV_VertexID, uint n : SV_InstanceID) {
    Sprite s = sprites[n];
    float2 k = float2(id & 1, id >> 1), p = (k - 0.5) * s.at.zw;
    float a, b;
    sincos(s.look.y, a, b);
    p = float2(b * p.x - a * p.y, a * p.x + b * p.y) + s.at.xy;
    Quad o;
    o.at = float4(p.x / eye.y * 2, 1 - 2 * p.y, 0, 1);
    o.uv = s.from.xy + k * s.from.zw, o.look = s.look.xz;
    return o;
}
float4 wordPs(Quad q) : SV_Target {
    float4 c = atlas.SampleBias(smooth, q.uv, -0.4);
    c.rgb = lerp(c.rgb, c.a, q.look.y * 0.8);
    return c * q.look.x;
}
)";

template <class T> void let(T*& p) { if (p) p->Release(); p = nullptr; }
constexpr int kSide = 1024, kSamples = 4;
constexpr DXGI_FORMAT kColour = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr UINT64 kSlot = (sizeof(Told) + 255) & ~UINT64{255};
struct {
    ID3D12Device* device = nullptr;  // not held
    ID3D12RootSignature* root = nullptr;
    ID3D12PipelineState *solid = nullptr, *ink = nullptr, *over = nullptr, *word = nullptr;
    ID3D12DescriptorHeap *views = nullptr, *targets = nullptr, *deep = nullptr;
    ID3D12Resource *load = nullptr, *mesh = nullptr, *atlas = nullptr, *many = nullptr, *manyDeep = nullptr, *one = nullptr, *told = nullptr;
    uint8_t* map = nullptr;
    uint32_t corners = 0, places = 0, wide = 0, high = 0, levels = 0;
    UINT64 meshAt = 0;
    int drawn = 0;
    bool ok = false;
} g;

ID3DBlob* compile(const char* entry, const char* target) {
    ID3DBlob *out = nullptr, *errors = nullptr;
    if (FAILED(D3DCompile(kShader, sizeof(kShader) - 1, nullptr, nullptr, nullptr, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out, &errors)) && errors) OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
    let(errors);
    return out;
}
}  // namespace

bool make(ID3D12Device* device, DXGI_FORMAT format) {
    drop();
    const std::vector<uint8_t> atlas = assets::unpacked(assets::kAtlas), mesh = assets::unpacked(assets::kMesh);
    if (atlas.size() < 16 || mesh.size() < 16) return false;
    uint32_t head[4];
    memcpy(head, atlas.data(), 16), g.wide = head[0], g.high = head[1], g.levels = head[2];
    memcpy(head, mesh.data(), 16), g.corners = head[0], g.places = head[1];
    const UINT64 atlasSize = atlas.size() - 16, meshSize = mesh.size() - 16;
    if (meshSize != UINT64{g.corners} * 44 + UINT64{g.places} * 4) return false;
    g.device = device, g.meshAt = (atlasSize + 511) & ~UINT64{511};

    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 0, 0, 0};
    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, params[1].DescriptorTable = {1, &range};
    D3D12_STATIC_SAMPLER_DESC sampler{D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP};
    sampler.MaxLOD = D3D12_FLOAT32_MAX, sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    const D3D12_ROOT_SIGNATURE_DESC rd{2, params, 1, &sampler, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    const auto serialize = reinterpret_cast<PFN_D3D12_SERIALIZE_ROOT_SIGNATURE>(GetProcAddress(GetModuleHandleW(L"d3d12.dll"), "D3D12SerializeRootSignature"));
    ID3DBlob* sig = nullptr;
    bool ok = serialize && SUCCEEDED(serialize(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, nullptr)) && SUCCEEDED(device->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&g.root)));
    let(sig);

    const D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}, {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"EDGE", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}, {"MAT", 0, DXGI_FORMAT_R32_UINT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"PART", 0, DXGI_FORMAT_R32_UINT, 0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    const auto pipe = [&](const char* vs, const char* ps, bool shape, D3D12_CULL_MODE cull, ID3D12PipelineState** out) {
        ID3DBlob *v = compile(vs, "vs_5_0"), *p = compile(ps, "ps_5_0");
        bool good = v && p;
        if (good) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
            d.pRootSignature = g.root;
            d.VS = {v->GetBufferPointer(), v->GetBufferSize()}, d.PS = {p->GetBufferPointer(), p->GetBufferSize()};
            auto& b = d.BlendState.RenderTarget[0];
            b.RenderTargetWriteMask = shape ? D3D12_COLOR_WRITE_ENABLE_ALL : D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
            b.BlendEnable = !shape, b.SrcBlend = b.SrcBlendAlpha = D3D12_BLEND_ONE, b.DestBlend = b.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA, b.BlendOp = b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
            d.SampleMask = UINT_MAX;
            d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, d.RasterizerState.CullMode = cull, d.RasterizerState.FrontCounterClockwise = TRUE, d.RasterizerState.DepthClipEnable = TRUE;
            d.RasterizerState.MultisampleEnable = shape;
            if (shape) d.DepthStencilState.DepthEnable = TRUE, d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL, d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER, d.DSVFormat = DXGI_FORMAT_D32_FLOAT, d.InputLayout = {layout, 5};
            d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            d.NumRenderTargets = 1, d.RTVFormats[0] = shape ? kColour : format, d.SampleDesc.Count = shape ? kSamples : 1;
            good = SUCCEEDED(device->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(out)));
        }
        let(v), let(p);
        return good;
    };
    ok = ok && pipe("solidVs", "solidPs", true, D3D12_CULL_MODE_BACK, &g.solid) && pipe("inkVs", "inkPs", true, D3D12_CULL_MODE_FRONT, &g.ink) &&
         pipe("overVs", "overPs", false, D3D12_CULL_MODE_NONE, &g.over) && pipe("wordVs", "wordPs", false, D3D12_CULL_MODE_NONE, &g.word);

    const D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 3 * kSlots, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0}, td{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0},
        dd{D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
    ok = ok && SUCCEEDED(device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g.views))) && SUCCEEDED(device->CreateDescriptorHeap(&td, IID_PPV_ARGS(&g.targets))) && SUCCEEDED(device->CreateDescriptorHeap(&dd, IID_PPV_ARGS(&g.deep)));
    const D3D12_HEAP_PROPERTIES card{D3D12_HEAP_TYPE_DEFAULT}, up{D3D12_HEAP_TYPE_UPLOAD};
    const auto bytes = [&](const D3D12_HEAP_PROPERTIES& where, UINT64 size, D3D12_RESOURCE_STATES state, ID3D12Resource** out) {
        const D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_BUFFER, 0, size, 1, 1, 1, DXGI_FORMAT_UNKNOWN, {1, 0}, D3D12_TEXTURE_LAYOUT_ROW_MAJOR, D3D12_RESOURCE_FLAG_NONE};
        return SUCCEEDED(device->CreateCommittedResource(&where, D3D12_HEAP_FLAG_NONE, &d, state, nullptr, IID_PPV_ARGS(out)));
    };
    const auto picture = [&](UINT w, UINT h, UINT levels, DXGI_FORMAT as, UINT samples, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ID3D12Resource** out) {
        const D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, w, h, 1, static_cast<UINT16>(levels), as, {samples, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, flags};
        D3D12_CLEAR_VALUE none{as};
        return SUCCEEDED(device->CreateCommittedResource(&card, D3D12_HEAP_FLAG_NONE, &d, state, flags ? &none : nullptr, IID_PPV_ARGS(out)));
    };
    uint8_t* load = nullptr;
    ok = ok && bytes(up, g.meshAt + meshSize, D3D12_RESOURCE_STATE_GENERIC_READ, &g.load) && bytes(card, meshSize, D3D12_RESOURCE_STATE_COMMON, &g.mesh) && bytes(up, kSlot * kSlots, D3D12_RESOURCE_STATE_GENERIC_READ, &g.told) &&
         picture(g.wide, g.high, g.levels, kColour, 1, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, &g.atlas) &&
         picture(kSide, kSide, 1, kColour, kSamples, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET, &g.many) &&
         picture(kSide, kSide, 1, DXGI_FORMAT_D32_FLOAT, kSamples, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, D3D12_RESOURCE_STATE_DEPTH_WRITE, &g.manyDeep) &&
         picture(kSide, kSide, 1, kColour, 1, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &g.one) &&
         SUCCEEDED(g.load->Map(0, nullptr, reinterpret_cast<void**>(&load))) && SUCCEEDED(g.told->Map(0, nullptr, reinterpret_cast<void**>(&g.map)));
    if (ok) {
        memcpy(load, atlas.data() + 16, atlasSize), memcpy(load + g.meshAt, mesh.data() + 16, meshSize);
        g.load->Unmap(0, nullptr);
        device->CreateRenderTargetView(g.many, nullptr, g.targets->GetCPUDescriptorHandleForHeapStart());
        device->CreateDepthStencilView(g.manyDeep, nullptr, g.deep->GetCPUDescriptorHandleForHeapStart());
    }
    if (!ok) drop();
    return g.ok = ok;
}

// The caller sees to it that the card is through with SLOT, and with everything before drop().
void draw(ID3D12GraphicsCommandList* list, D3D12_CPU_DESCRIPTOR_HANDLE target, ID3D12Resource* depth, int width, int height, float nearest, const Told& what, int slot) {
    if (!g.ok || (!what.any && !what.count)) return;
    const auto turn = [&](ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
        D3D12_RESOURCE_BARRIER b{};
        b.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to};
        list->ResourceBarrier(1, &b);
    };
    if (!g.drawn) {
        UINT64 at = 0;
        for (UINT i = 0; i < g.levels; i++) {
            const UINT w = g.wide >> i, h = g.high >> i;
            D3D12_TEXTURE_COPY_LOCATION to{g.atlas, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, from{g.load, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            to.SubresourceIndex = i, from.PlacedFootprint = {at, {kColour, w, h, 1, w * 4}};
            list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
            at += UINT64{w} * h * 4;
        }
        turn(g.atlas, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        list->CopyBufferRegion(g.mesh, 0, g.load, g.meshAt, UINT64{g.corners} * 44 + UINT64{g.places} * 4);
        turn(g.mesh, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER | D3D12_RESOURCE_STATE_INDEX_BUFFER);
    }
    if (++g.drawn > kSlots * 2) let(g.load);

    Told told = what;
    const float wide = static_cast<float>(width) / height;
    told.eye[1] = wide, told.eye[2] = nearest, told.eye[3] = static_cast<float>(height);
    // On whole pixels of the screen, twice as fine as they are if there is room.
    int box[4];
    const float h = static_cast<float>(height), edge = 4.0f;
    box[0] = std::max(0, static_cast<int>(std::floor((std::clamp(told.crop[0], -edge, edge) + wide / 2) * h)) - 2), box[1] = std::max(0, static_cast<int>(std::floor(std::clamp(told.crop[1], -edge, edge) * h)) - 2);
    box[2] = std::min(width, static_cast<int>(std::ceil((std::clamp(told.crop[2], -edge, edge) + wide / 2) * h)) + 2), box[3] = std::min(height, static_cast<int>(std::ceil(std::clamp(told.crop[3], -edge, edge) * h)) + 2);
    const int w = box[2] - box[0], t = box[3] - box[1];
    const bool shape = told.any && w > 0 && t > 0;
    if (shape) {
        const int most = std::max(w, t);
        const float fine = most * 2 <= kSide ? 2.0f : most <= kSide ? 1.0f : static_cast<float>(kSide) / most;
        told.size[0] = std::floor(w * fine), told.size[1] = std::floor(t * fine);
        told.crop[0] = box[0] / h - wide / 2, told.crop[1] = box[1] / h, told.crop[2] = box[2] / h - wide / 2, told.crop[3] = box[3] / h;
    }
    memcpy(g.map + kSlot * slot, &told, sizeof(told));

    const UINT step = g.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    const SIZE_T views = g.views->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T{step} * 3 * slot;
    const auto see = [&](int i, ID3D12Resource* r, DXGI_FORMAT format, UINT levels) {
        D3D12_SHADER_RESOURCE_VIEW_DESC v{format, D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING};
        v.Texture2D.MipLevels = levels;
        g.device->CreateShaderResourceView(r, &v, {views + SIZE_T{step} * i});
    };
    see(0, g.atlas, kColour, g.levels), see(1, depth, DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, 1), see(2, g.one, kColour, 1);
    list->SetDescriptorHeaps(1, &g.views);
    list->SetGraphicsRootSignature(g.root);
    list->SetGraphicsRootConstantBufferView(0, g.told->GetGPUVirtualAddress() + kSlot * slot);
    list->SetGraphicsRootDescriptorTable(1, {g.views->GetGPUDescriptorHandleForHeapStart().ptr + UINT64{step} * 3 * slot});
    if (shape) {
        const D3D12_CPU_DESCRIPTOR_HANDLE to = g.targets->GetCPUDescriptorHandleForHeapStart(), deep = g.deep->GetCPUDescriptorHandleForHeapStart();
        const D3D12_VIEWPORT area{0, 0, told.size[0], told.size[1], 0, 1};
        const D3D12_RECT cut{0, 0, static_cast<LONG>(told.size[0]), static_cast<LONG>(told.size[1])};
        const float none[4]{};
        list->OMSetRenderTargets(1, &to, FALSE, &deep);
        list->ClearRenderTargetView(to, none, 0, nullptr);
        list->ClearDepthStencilView(deep, D3D12_CLEAR_FLAG_DEPTH, 0, 0, 0, nullptr);
        list->RSSetViewports(1, &area), list->RSSetScissorRects(1, &cut);
        const D3D12_VERTEX_BUFFER_VIEW corners{g.mesh->GetGPUVirtualAddress(), g.corners * 44, 44};
        const D3D12_INDEX_BUFFER_VIEW places{g.mesh->GetGPUVirtualAddress() + UINT64{g.corners} * 44, g.places * 4, DXGI_FORMAT_R32_UINT};
        list->IASetVertexBuffers(0, 1, &corners), list->IASetIndexBuffer(&places);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        for (ID3D12PipelineState* p : {g.solid, g.ink}) list->SetPipelineState(p), list->DrawIndexedInstanced(g.places, 1, 0, 0, 0);
        turn(g.many, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE), turn(g.one, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RESOLVE_DEST);
        list->ResolveSubresource(g.one, 0, g.many, 0, kColour);
        turn(g.many, D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET), turn(g.one, D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    const D3D12_VIEWPORT all{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
    const D3D12_RECT whole{0, 0, width, height};
    list->OMSetRenderTargets(1, &target, FALSE, nullptr);
    list->RSSetViewports(1, &all), list->RSSetScissorRects(1, &whole);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    if (shape) list->SetPipelineState(g.over), list->DrawInstanced(4, 1, 0, 0);
    if (told.count > 0) list->SetPipelineState(g.word), list->DrawInstanced(4, told.count, 0, 0);
}

void drop() {
    let(g.solid), let(g.ink), let(g.over), let(g.word), let(g.root), let(g.views), let(g.targets), let(g.deep);
    let(g.load), let(g.mesh), let(g.atlas), let(g.many), let(g.manyDeep), let(g.one), let(g.told);
    g = {};
}

}  // namespace stand
