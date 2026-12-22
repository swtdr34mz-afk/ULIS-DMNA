/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
#include "Art.h"
#include <cmath>
#include <atomic>
#include <functional>
#include <map>
#include <thread>
#include <vector>

using juce::Colour;
using juce::Image;

namespace {
constexpr float PI = 3.14159265f;
constexpr float LIGHT = -2.36f;          /* the light's direction (radians, 0 = up, clockwise): the top left */

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }   /* 0..1 */
    float bi() { return next() * 2.0f - 1.0f; }
};
inline juce::uint8 clamp8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }
inline juce::uint32 hash2(int x, int y, juce::uint32 seed)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
/* smooth value noise (for the hide's slow variations and its folds) */
float vnoise(float x, float y, juce::uint32 seed)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hf(hash2(xi, yi, seed)), b = hf(hash2(xi + 1, yi, seed)), c = hf(hash2(xi, yi + 1, seed)), d = hf(hash2(xi + 1, yi + 1, seed));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
} // namespace

namespace ud_art {

static inline float crestOf(float c) { return juce::jlimit(0.0f, 1.0f, (c - 0.35f) * 2.5f); }

/* ------------------------------------------------------------------------------- the leather --- */
/* the grain: pebbles (a jittered cell pattern: each pebble a soft dome, the creases between them dark), finer pebbles
 * inside the big ones, pores, slow variations of the hide, a few creases; lit as a height field (a soft diffuse
 * light and the satin sheen leather has), warm black */
/* (the hide is 7 million pixels: drawn on all the cores, row by row; each row its own, so the picture is the same
   however many there are. stop: asked to give up, an empty image returned) */
static bool forRows(int H, const std::atomic<bool> *stop, unsigned threads, const std::function<void(int)> &row)
{
    std::atomic<int> next{ 0 };
    auto work = [&] {
        for (int y; (y = next.fetch_add(4)) < H;) {
            if (stop != nullptr && stop->load(std::memory_order_relaxed)) return;
            for (int yy = y; yy < std::min(H, y + 4); yy++) row(yy);
        }
    };
    unsigned n = juce::jlimit(1u, 16u, threads);
    std::vector<std::thread> pool;
    for (unsigned i = 1; i < n; i++) pool.emplace_back(work);
    work();
    for (auto &t : pool) t.join();
    return stop == nullptr || !stop->load();
}

Image leather(int w, int h, juce::uint32 seed, const std::vector<juce::Rectangle<float>> &wear, const std::atomic<bool> *stop)
{
    /* (in the background, while a song may be playing: half the cores, the host's audio keeps the rest) */
    unsigned cores = std::max(1u, std::thread::hardware_concurrency()), threads = stop != nullptr ? std::max(1u, cores / 2) : cores;
    const int W = (int)((float)w * SCALE), H = (int)((float)h * SCALE);
    std::vector<float> ht((size_t)W * (size_t)H);
    const float cell = 5.2f * SCALE, cell2 = 2.1f * SCALE;
    /* the pebbles' centres, each cell's worked out once (the same as hashing them for every pixel, only quicker) */
    struct Cells {
        int x0, y0, nx, ny; std::vector<float> v;
        Cells(float c, int W_, int H_, juce::uint32 sd) {
            const float m = 6.0f * SCALE + 2.0f * c;                    /* (the grain's flow takes a pixel this far) */
            x0 = (int)std::floor(-m / c) - 2; y0 = (int)std::floor(-m / c) - 2;
            nx = (int)std::ceil(((float)W_ + m) / c) - x0 + 3; ny = (int)std::ceil(((float)H_ + m) / c) - y0 + 3;
            v.resize((size_t)nx * (size_t)ny * 3);
            for (int j = 0; j < ny; j++)
                for (int i = 0; i < nx; i++) {
                    juce::uint32 hh = hash2(x0 + i, y0 + j, sd);
                    float *e = &v[((size_t)j * (size_t)nx + (size_t)i) * 3];
                    e[0] = (float)(x0 + i) + 0.15f + 0.7f * hf(hh); e[1] = (float)(y0 + j) + 0.15f + 0.7f * hf(hh * 2654435761u);
                    e[2] = 0.85f + 0.3f * hf(hh * 40503u);
                }
        }
    };
    const Cells big(cell, W, H, seed), small(cell2, W, H, seed + 99);
    auto worley = [&](float x, float y, float c, const Cells &cs, float &f1, float &f2) {
        float gx = x / c, gy = y / c;
        int ix = (int)std::floor(gx), iy = (int)std::floor(gy);
        float d1 = 81.0f, d2 = 81.0f;                                    /* (squared: the roots only for the two nearest) */
        for (int j = -1; j <= 1; j++) {
            const float *row = &cs.v[((size_t)(iy + j - cs.y0) * (size_t)cs.nx + (size_t)(ix - 1 - cs.x0)) * 3];
            for (int i = 0; i < 3; i++, row += 3) {
                float dx = gx - row[0], dy = (gy - row[1]) * row[2];
                float d = dx * dx + dy * dy;
                if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
            }
        }
        f1 = std::sqrt(d1); f2 = std::sqrt(d2);
    };
    if (!forRows(H, stop, threads, [&](int y) {
        /* (the slow noises, so slow that every 4th pixel and a straight line between them is all they need) */
        const float fy = (float)y;
        float slow[3][2];
        auto slowAt = [&](int x, float *o) {
            float fx = (float)x;
            o[0] = vnoise(fx * 0.004f, fy * 0.004f, seed + 7); o[1] = vnoise(fx * 0.004f + 9.1f, fy * 0.004f, seed + 7);
            o[2] = vnoise(fx * 0.012f, fy * 0.012f, seed + 3);
        };
        float s0[3], s1[3];
        slowAt(0, s1);
        for (int x = 0; x < W; x++) {
            if ((x & 3) == 0) { for (int k = 0; k < 3; k++) s0[k] = s1[k]; slowAt(x + 4, s1); }
            const float t = (float)(x & 3) * 0.25f;
            for (int k = 0; k < 3; k++) slow[k][0] = s0[k] + (s1[k] - s0[k]) * t;
            float fx = (float)x;
            /* the grain flows a little (a hide is never a grid) */
            float wx = fx + 6.0f * SCALE * (slow[0][0] - 0.5f);
            float wy = fy + 6.0f * SCALE * (slow[1][0] - 0.5f);
            float a1, a2, b1, b2;
            worley(wx, wy, cell, big, a1, a2);
            worley(wx, wy, cell2, small, b1, b2);
            float crease = std::min(1.0f, (a2 - a1) * 3.2f);              /* 0 in the crease, 1 on the pebble */
            float dome = std::sqrt(std::max(0.0f, 1.0f - a1 * a1 * 1.1f));
            float fine = std::min(1.0f, (b2 - b1) * 2.6f);
            float v = 0.55f * crease * (0.6f + 0.4f * dome) + 0.18f * fine;
            v += 0.25f * slow[2][0];                                       /* (the hide's slow rise and fall) */
            ht[(size_t)y * (size_t)W + (size_t)x] = v;
        }
    })) return {};
    Image img(Image::RGB, W, H, false, juce::SoftwareImageType());
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    /* the light: the room's soft light from the top left, and a lamp above the panel (over its
       top left, where the room's light comes from): its pool on the leather and, under it, its reflection in the grain's sheen. The eye
       straight above, so a pebble shines where its slope sends the lamp's light up */
    const float lx = -0.62f, ly = -0.68f, lz = 0.38f;
    const float lampX = 0.15f * (float)W, lampY = 0.10f * (float)H, lampZ = 0.42f * (float)W;
    /* the worn places: where hands rest and push, the grain is polished a little smoother and shinier */
    auto worn = [&](float px, float py) {
        float u = px / SCALE, v = py / SCALE, near = 0.0f;
        for (auto &r : wear) {
            float dx = std::max(0.0f, std::max(r.getX() - u, u - r.getRight())), dy = std::max(0.0f, std::max(r.getY() - v, v - r.getBottom()));
            float d2 = dx * dx + dy * dy;
            if (d2 < 4500.0f) near = std::max(near, std::exp(-d2 / 300.0f));   /* (further away: nothing left of it) */
        }
        return near > 0.0f ? near * (0.7f + 0.3f * vnoise(u * 0.08f, v * 0.08f, seed + 21)) : 0.0f;
    };
    /* (a high power of a cosine: nothing visible below its knee) */
    auto spec = [](float c, float e, float knee) { return c > knee ? std::pow(c, e) : 0.0f; };
    const float hx0 = lx, hy0 = ly, hz0 = lz + 1.0f, hl0 = std::sqrt(hx0 * hx0 + hy0 * hy0 + hz0 * hz0);
    if (!forRows(H, stop, threads, [&](int y) {
        auto *line = bd.getLinePointer(y);
        for (int x = 0; x < W; x++) {
            auto at = [&](int xx, int yy) { xx = juce::jlimit(0, W - 1, xx); yy = juce::jlimit(0, H - 1, yy); return ht[(size_t)yy * (size_t)W + (size_t)xx]; };
            float c = at(x, y);
            float wr = wear.empty() ? 0.0f : worn((float)x, (float)y);
            float bump = 2.2f * (1.0f - 0.45f * wr);                     /* (worn grain is flatter) */
            float dx = (at(x + 1, y) - at(x - 1, y)) * bump, dy = (at(x, y + 1) - at(x, y - 1)) * bump;
            float nx = -dx, ny = -dy, nz = 1.0f, nl = std::sqrt(nx * nx + ny * ny + nz * nz);
            nx /= nl; ny /= nl; nz /= nl;
            float diff = std::max(0.0f, nx * lx + ny * ly + nz * lz);
            /* the room's sheen: faint, everywhere */
            float sheen = spec((nx * hx0 + ny * hy0 + nz * hz0) / hl0, 22.0f, 0.62f);
            /* the lamp */
            float qx = lampX - (float)x, qy = lampY - (float)y, qz = lampZ, ql = std::sqrt(qx * qx + qy * qy + qz * qz);
            qx /= ql; qy /= ql; qz /= ql;
            float lampDiff = std::max(0.0f, nx * qx + ny * qy + nz * qz) * (lampZ * lampZ) / (ql * ql);
            /* the lamp's reflection: a soft gloss (the hide's broad shape, the grain only tilting it a little), its
               brightness broken up by the pebbles' tops and the creases */
            float sx = nx * 0.3f, sy = ny * 0.3f, sz = 1.0f, sl = std::sqrt(sx * sx + sy * sy + sz * sz);
            sx /= sl; sy /= sl; sz /= sl;
            float bx = qx, by = qy, bz = qz + 1.0f, bl = std::sqrt(bx * bx + by * by + bz * bz);
            float nh = std::max(0.0f, (sx * bx + sy * by + sz * bz) / bl);
            float gloss = spec(nh, 40.0f + 30.0f * wr, 0.78f);
            float glint = gloss > 0.0f ? spec((nx * bx + ny * by + nz * bz) / bl, 120.0f, 0.9f) : 0.0f;
            float lampSpec = gloss * (0.25f + 0.75f * c * c) * (0.6f + 0.4f * crestOf(c)) + 0.6f * glint * gloss;
            float base = 10.0f + 7.0f * c;
            float v = base + 8.0f * diff + 7.0f * lampDiff * lampDiff + 10.0f * sheen * (0.4f + 0.6f * c)
                      + 70.0f * lampSpec * (1.0f + 0.35f * wr) + 1.5f * wr;
            if (hf(hash2(x, y, seed ^ 0xA5A5u)) < 0.004f) v *= 0.55f;   /* a pore */
            /* the lamp warm, the hide a warm black */
            float warmth = std::min(1.0f, lampSpec * 3.0f);
            float r = v * 1.04f + 1.0f + 4.0f * warmth, g = v * 0.985f + 1.5f * warmth, b = v * 0.955f - 1.0f * warmth;
            reinterpret_cast<juce::PixelRGB *>(line + (size_t)x * (size_t)bd.pixelStride)->setARGB(255, clamp8(r), clamp8(g), clamp8(b));
        }
    })) return {};
    return img;
}

/* a stitched seam: the leather pressed down along the line, the needle holes, and the thread (a deep red, each stitch
 * a little differently tensioned, catching the light on its twist) */
void seam(juce::Graphics &g, const juce::Path &p, juce::uint32 seed)
{
    /* the groove the stitching sits in */
    g.setColour(Colour(0xb0000000));
    g.strokePath(p, juce::PathStrokeType(2.6f));
    g.setColour(Colour(0x16ffffff));
    g.strokePath(p, juce::PathStrokeType(0.7f), juce::AffineTransform::translation(0.6f, 1.6f));
    Rng r(seed);
    juce::PathFlatteningIterator it(p, juce::AffineTransform(), 0.2f);
    float stitch = 4.4f, gap = 2.2f;
    float carry = 0.0f;
    bool on = true;
    std::vector<juce::Point<float>> pts;
    while (it.next()) {
        juce::Point<float> a((float)it.x1, (float)it.y1), b((float)it.x2, (float)it.y2);
        float len = a.getDistanceFrom(b), pos = 0.0f;
        while (pos < len) {
            float need = (on ? stitch * (0.93f + 0.14f * r.next()) : gap * (0.9f + 0.2f * r.next())) - carry;
            if (pos + need <= len) {
                pts.push_back(a + (b - a) * ((pos + need) / std::max(len, 1e-4f)));
                pos += need; carry = 0.0f; on = !on;
            } else { carry += len - pos; pos = len; }
        }
    }
    juce::Point<float> start;
    bool have = false;
    on = true;
    if (!p.isEmpty()) { juce::PathFlatteningIterator i2(p); if (i2.next()) { start = { (float)i2.x1, (float)i2.y1 }; have = true; } }
    if (!have) return;
    juce::Point<float> prev = start;
    float wob = 0.0f, wobv = 0.0f;
    for (auto &q : pts) {
        wobv += (r.bi() * 0.35f - wobv) * 0.2f;              /* (a hand-guided seam: it drifts a little) */
        wob = juce::jlimit(-0.6f, 0.6f, wob + wobv * 0.25f);
        if (on) {
            float jx = r.bi() * 0.15f + wob * 0.5f, jy = r.bi() * 0.15f + wob;
            juce::Point<float> s0 = prev + juce::Point<float>(jx, jy), s1 = q + juce::Point<float>(-jx, jy);
            /* the holes */
            g.setColour(Colour(0xe0000000));
            g.fillEllipse(s0.x - 0.75f, s0.y - 0.75f, 1.5f, 1.5f);
            g.fillEllipse(s1.x - 0.75f, s1.y - 0.75f, 1.5f, 1.5f);
            /* the thread: its shadow, its body, its twist's highlight */
            float tone = 0.85f + 0.3f * r.next();
            g.setColour(Colour(0x90000000));
            g.drawLine(s0.x + 0.4f, s0.y + 0.7f, s1.x + 0.4f, s1.y + 0.7f, 1.6f);
            g.setColour(Colour(clamp8(150.0f * tone), clamp8(16.0f * tone), clamp8(22.0f * tone)));
            g.drawLine(s0.x, s0.y, s1.x, s1.y, 1.45f);
            auto mid = (s0 + s1) * 0.5f;
            g.setColour(Colour(0xffff6a6a).withAlpha(0.35f + 0.25f * r.next()));
            g.drawLine(mid.x - (s1.x - s0.x) * 0.22f, mid.y - (s1.y - s0.y) * 0.22f - 0.25f,
                       mid.x + (s1.x - s0.x) * 0.18f, mid.y + (s1.y - s0.y) * 0.18f - 0.25f, 0.45f);
        }
        prev = q;
        on = !on;
    }
}

/* the drawn images kept: plain pointers, freed when the last editor closes (never function statics, which would be
 * freed while the host unloads the plugin) */
static std::map<long, Image> *knobCache = nullptr;
static std::map<int, Image> *faderCache = nullptr;
void releaseCaches()
{
    delete knobCache; knobCache = nullptr;
    delete faderCache; faderCache = nullptr;
}

/* ------------------------------------------------------------------------------- the knobs --- */
/* a black knob as on the DMNO, drawn at 3x: its shadow on the leather (a wide soft one, a tight dark contact and the
 * leather pressed a little darker right around it), a knurled skirt (each ridge a lit face and a shaded face, the
 * light's angle deciding which), the chamfer between skirt and top catching the light at the top left, a satin top
 * a touch lighter than the skirt, slightly dished, the lamp's soft reflection in it. Every pixel inside the knob
 * opaque. Each knob its own: a hair lighter or darker, its sheen turned a little, a thumb-polished patch on the
 * skirt, scuffs and now and then a print on the top, dust in the knurls */
constexpr float KSCALE = 3.0f;
Image knob(float d, juce::uint32 variant)
{
    if (knobCache == nullptr) knobCache = new std::map<long, Image>();
    auto &cache = *knobCache;
    int key = (int)std::lround(d * 10.0f);
    long ck = (long)key * 100000L + (long)(variant % 99991u);
    if (auto it = cache.find(ck); it != cache.end()) return it->second;
    Rng rv(variant * 2654435761u + 0x51EDu);
    const float bright = 1.0f + rv.bi() * 0.07f, turn = rv.bi() * 0.22f;
    const float size = d + 28.0f;
    Image img(Image::ARGB, (int)(size * KSCALE), (int)(size * KSCALE), true, juce::SoftwareImageType());
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(KSCALE));
        const float cx = size * 0.5f, cy = size * 0.5f - 2.0f, R = d * 0.5f;
        juce::Path disc; disc.addEllipse(cx - R, cy - R, d, d);
        /* the shadows */
        juce::DropShadow(Colour(0x90000000), (int)(d * 0.32f), { 3, (int)(d * 0.14f) }).drawForPath(g, disc);
        juce::DropShadow(Colour(0xd0000000), 4, { 1, 2 }).drawForPath(g, disc);
        g.setColour(Colour(0x70000000)); g.drawEllipse(cx - R - 0.6f, cy - R + 0.2f, d + 1.2f, d + 1.2f, 1.4f);
        /* the skirt: an opaque base, then the knurls */
        g.setColour(Colour(0xff0b0b0c)); g.fillPath(disc);
        const float rTop = R * 0.8f;
        const int N = (int)(d * 2.4f);
        for (int i = 0; i < N; i++) {
            float a0 = 2.0f * PI * (float)i / (float)N, a1 = 2.0f * PI * ((float)i + 0.5f) / (float)N, a2 = 2.0f * PI * ((float)i + 1.0f) / (float)N;
            float lit = 0.5f + 0.5f * std::cos(a1 - LIGHT);           /* the ridge's face toward the light */
            float b = (10.0f + 58.0f * std::pow(lit, 2.4f)) * bright;
            if (rv.next() < 0.035f) b = b * 1.35f + 7.0f;              /* (polished by a thumb) */
            auto pt = [&](float a, float r) { return juce::Point<float>(cx + std::sin(a) * r, cy - std::cos(a) * r); };
            juce::Path faceA, faceB;
            faceA.startNewSubPath(pt(a0, rTop)); faceA.lineTo(pt(a0, R)); faceA.lineTo(pt(a1, R - 0.25f)); faceA.lineTo(pt(a1, rTop)); faceA.closeSubPath();
            faceB.startNewSubPath(pt(a1, rTop)); faceB.lineTo(pt(a1, R - 0.25f)); faceB.lineTo(pt(a2, R)); faceB.lineTo(pt(a2, rTop)); faceB.closeSubPath();
            g.setColour(Colour(clamp8(b), clamp8(b), clamp8(b + 1.5f)));
            g.fillPath(faceA);
            g.setColour(Colour(clamp8(b * 0.42f), clamp8(b * 0.42f), clamp8(b * 0.42f + 1)));
            g.fillPath(faceB);
            if (rv.next() < 0.06f) {                                    /* (dust settled in a groove) */
                auto q = pt(a1, rTop + (R - rTop) * (0.3f + 0.6f * rv.next()));
                g.setColour(Colour(0xffcfcac0).withAlpha(0.45f));
                g.fillEllipse(q.x - 0.25f, q.y - 0.25f, 0.5f, 0.5f);
            }
        }
        /* the skirt's outer rim, and the shade where it meets the top */
        juce::ColourGradient rim(Colour(0x60ffffff), cx - R * 0.7f, cy - R * 0.7f, Colour(0x00ffffff), cx + R * 0.1f, cy + R * 0.1f, false);
        g.setGradientFill(rim); g.drawEllipse(cx - R + 0.35f, cy - R + 0.35f, d - 0.7f, d - 0.7f, 0.6f);
        g.setColour(Colour(0xff030303)); g.drawEllipse(cx - rTop - 0.5f, cy - rTop - 0.5f, 2 * rTop + 1.0f, 2 * rTop + 1.0f, 1.0f);
        /* the chamfer: a narrow ring lit at the top left, dark at the bottom right */
        const float rc = rTop - 0.4f, rIn = rc - std::max(1.4f, d * 0.03f);
        for (int i = 0; i < 180; i++) {
            float a0 = 2.0f * PI * (float)i / 180.0f, a1 = a0 + 2.0f * PI / 180.0f + 0.01f;
            float lit = 0.5f + 0.5f * std::cos(a0 - LIGHT - turn * 0.5f);
            float b = (16.0f + 95.0f * std::pow(lit, 3.0f)) * bright;
            juce::Path seg; seg.addPieSegment(cx - rc, cy - rc, 2 * rc, 2 * rc, a0, a1, rIn / rc);
            g.setColour(Colour(clamp8(b), clamp8(b), clamp8(b + 1.5f)));
            g.fillPath(seg);
        }
        /* the top: satin, opaque, a shade lighter than the skirt, dished (darker toward the middle at the top left,
           lighter toward the lower right: the dish's far wall catches the light) */
        juce::Rectangle<float> top(cx - rIn, cy - rIn, 2 * rIn, 2 * rIn);
        float tb = 27.0f * bright;
        g.setColour(Colour(clamp8(tb), clamp8(tb), clamp8(tb + 1))); g.fillEllipse(top);
        juce::ColourGradient dish(Colour(clamp8(tb - 7), clamp8(tb - 7), clamp8(tb - 6)), cx - rIn * 0.35f, cy - rIn * 0.35f,
                                  Colour(clamp8(tb + 9), clamp8(tb + 9), clamp8(tb + 10)), cx + rIn * 0.75f, cy + rIn * 0.75f, false);
        g.setGradientFill(dish); g.fillEllipse(top);
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path cp; cp.addEllipse(top);
            g.reduceClipRegion(cp);
            /* the plastic: smooth satin, no grain (a speckled top read as the leather showing through) */
            /* the lamp in the top: a soft broad reflection at the top left, a faint second one off the dish's rim */
            float hx = cx - rIn * (0.42f - turn * 0.1f), hy = cy - rIn * 0.5f;
            juce::ColourGradient sheen(Colour(0x30ffffff), hx, hy, Colour(0x00ffffff), hx + rIn * 0.85f, hy + rIn * 0.6f, true);
            g.setGradientFill(sheen); g.fillEllipse(top);
            juce::ColourGradient sheen2(Colour(0x14ffffff), cx + rIn * 0.55f, cy + rIn * 0.6f, Colour(0x00ffffff), cx + rIn * 0.95f, cy + rIn * 0.9f, true);
            g.setGradientFill(sheen2); g.fillEllipse(top);
            int n = 2 + (int)(rv.next() * 5.0f);
            for (int i = 0; i < n; i++) {                                /* scuffs: fine arcs where fingers turned it */
                float a = rv.next() * 2.0f * PI, rr = rIn * (0.25f + 0.7f * rv.next()), len = 0.2f + rv.next() * 0.7f;
                juce::Path arc;
                arc.addCentredArc(cx, cy, rr, rr, 0.0f, a, a + len, true);
                g.setColour(Colour(0xffffffff).withAlpha(0.035f + 0.06f * rv.next()));
                g.strokePath(arc, juce::PathStrokeType(0.25f));
            }
            if (rv.next() < 0.4f) {                                      /* a print: a faint oily sheen, its ridges */
                float fx = cx + rv.bi() * rIn * 0.3f, fy = cy + rv.bi() * rIn * 0.3f, fw = rIn * (0.55f + 0.35f * rv.next());
                juce::ColourGradient fp(Colour(0x0fffffff), fx, fy, Colour(0x00ffffff), fx + fw, fy, true);
                g.setGradientFill(fp); g.fillEllipse(fx - fw, fy - fw * 0.8f, 2 * fw, 1.6f * fw);
                g.setColour(Colour(0x09ffffff));
                for (float r = 0.8f; r < fw; r += 0.7f) g.drawEllipse(fx - r, fy - r * 0.78f, 2 * r, 1.56f * r, 0.18f);
            }
        }
        g.setColour(Colour(0xff060606)); g.drawEllipse(top, 0.5f);
        for (int i = 0, n = 1 + (int)(rv.next() * 3.0f); i < n; i++) {   /* dust on the top */
            float a = rv.next() * 2.0f * PI, rr = rIn * rv.next() * 0.9f, sz = 0.12f + rv.next() * 0.2f;
            g.setColour(Colour(0xffd8d4ca).withAlpha(0.3f + 0.35f * rv.next()));
            g.fillEllipse(cx + std::sin(a) * rr - sz, cy - std::cos(a) * rr - sz, 2 * sz, 2 * sz);
        }
    }
    /* every pixel inside the skirt fully opaque (whatever a renderer does with the drawing, the leather never shows
       through a knob) */
    {
        Image::BitmapData bd(img, Image::BitmapData::readWrite);
        const float cx = size * 0.5f * KSCALE, cy = (size * 0.5f - 2.0f) * KSCALE, R = (d * 0.5f - 0.6f) * KSCALE;
        for (int y = 0; y < bd.height; y++)
            for (int x = 0; x < bd.width; x++) {
                float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
                if (dx * dx + dy * dy > R * R) continue;
                auto c = bd.getPixelColour(x, y);
                if (c.getAlpha() < 255) bd.setPixelColour(x, y, c.withAlpha((juce::uint8)255));
            }
    }
    cache[ck] = img;
    return img;
}

/* ------------------------------------------------------------------------------- the faders --- */
Image faderCap(juce::uint32 variant)
{
    if (faderCache == nullptr) faderCache = new std::map<int, Image>();
    int key = (int)(variant % 997u);
    if (auto it = faderCache->find(key); it != faderCache->end()) return it->second;
    Rng rv(variant * 69069u + 7u);
    float br = 1.0f + rv.bi() * 0.08f;
    Image im(Image::ARGB, (int)(44 * SCALE), (int)(36 * SCALE), true, juce::SoftwareImageType());
    juce::Graphics g(im);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    juce::Rectangle<float> c(4, 4, 36, 26);
    juce::Path p; p.addRoundedRectangle(c, 3.0f);
    juce::DropShadow(Colour(0xd0000000), 7, { 1, 6 }).drawForPath(g, p);
    /* a black cap with two sloped faces meeting at a ridge, the white line in the ridge */
    juce::ColourGradient top(Colour(clamp8(52 * br), clamp8(52 * br), clamp8(54 * br)), 0, c.getY(), Colour(clamp8(20 * br), clamp8(20 * br), clamp8(21 * br)), 0, c.getCentreY(), false);
    g.setGradientFill(top); g.fillRoundedRectangle(c.withHeight(c.getHeight() * 0.5f), 3.0f);
    juce::ColourGradient bot(Colour(clamp8(14 * br), clamp8(14 * br), clamp8(15 * br)), 0, c.getCentreY(), Colour(clamp8(30 * br), clamp8(30 * br), clamp8(31 * br)), 0, c.getBottom(), false);
    g.setGradientFill(bot); g.fillRoundedRectangle(c.withTrimmedTop(c.getHeight() * 0.5f), 3.0f);
    g.setColour(Colour(0x60ffffff)); g.drawLine(c.getX() + 2, c.getY() + 0.7f, c.getRight() - 2, c.getY() + 0.7f, 0.8f);
    g.setColour(Colour(0xff030303)); g.drawRoundedRectangle(c, 3.0f, 0.9f);
    g.setColour(Colour(0xffefefea).withAlpha(0.85f + 0.15f * rv.next())); g.fillRect(c.getX() + 3.0f, c.getCentreY() - 1.0f, c.getWidth() - 6.0f, 2.0f);
    for (int i = 0; i < 3; i++) {                                    /* scuffs and dust */
        float x = c.getX() + 3 + rv.next() * (c.getWidth() - 6), y = c.getY() + 2 + rv.next() * (c.getHeight() - 4);
        g.setColour(Colour(0xffffffff).withAlpha(0.05f + 0.08f * rv.next()));
        g.drawLine(x, y, x + 2.0f + rv.next() * 4.0f, y + rv.bi(), 0.35f);
    }
    (*faderCache)[key] = im;
    return im;
}

void faderSlot(juce::Graphics &g, juce::Rectangle<float> r)
{
    g.setColour(Colour(0xff020202)); g.fillRoundedRectangle(r, r.getWidth() * 0.5f);
    g.setColour(Colour(0x22ffffff)); g.drawLine(r.getX() + 0.5f, r.getBottom() + 0.8f, r.getRight() - 0.5f, r.getBottom() + 0.8f, 0.7f);
    g.setColour(Colour(0x14ffffff)); g.drawLine(r.getRight() + 0.6f, r.getY() + 2, r.getRight() + 0.6f, r.getBottom() - 2, 0.6f);
}

/* ------------------------------------------------------------------------------ the buttons --- */
void rubberButton(juce::Graphics &g, juce::Rectangle<float> r, Colour body, bool down, juce::uint32 variant)
{
    Rng rv(variant * 2246822519u + 3u);
    float rad = 3.0f;
    juce::Path p; p.addRoundedRectangle(r, rad);
    if (!down) juce::DropShadow(Colour(0xc0000000), 6, { 1, 4 }).drawForPath(g, p);
    else juce::DropShadow(Colour(0xc0000000), 3, { 0, 1 }).drawForPath(g, p);
    auto b = body.withMultipliedBrightness(1.0f + rv.bi() * 0.06f);
    juce::ColourGradient gr(b.brighter(0.18f), 0, r.getY(), b.darker(0.35f), 0, r.getBottom(), false);
    g.setGradientFill(gr); g.fillPath(p);
    /* the cap's top a little dished: lighter rim at the top, a soft shine where thumbs press */
    g.setColour(Colour(0x30ffffff)); g.drawLine(r.getX() + 2, r.getY() + 0.8f, r.getRight() - 2, r.getY() + 0.8f, 0.8f);
    juce::ColourGradient th(Colour(0x12ffffff).withMultipliedAlpha(1.0f + rv.bi() * 0.5f), r.getCentreX(), r.getCentreY() + 2, Colour(0x00ffffff), r.getRight(), r.getCentreY(), true);
    g.setGradientFill(th); g.fillRoundedRectangle(r.reduced(3.0f), rad);
    g.setColour(Colour(0xff000000)); g.drawRoundedRectangle(r, rad, 0.9f);
    for (int i = 0; i < 2; i++) {                                    /* dust on the cap */
        float x = r.getX() + 3 + rv.next() * (r.getWidth() - 6), y = r.getY() + 3 + rv.next() * (r.getHeight() - 6);
        g.setColour(Colour(0xffd8d4ca).withAlpha(0.2f + 0.25f * rv.next()));
        g.fillEllipse(x, y, 0.5f, 0.5f);
    }
}

void led(juce::Graphics &g, juce::Point<float> c, float r, Colour col, float on)
{
    g.setColour(Colour(0xff050505)); g.fillEllipse(c.x - r - 1.2f, c.y - r - 1.2f, 2 * r + 2.4f, 2 * r + 2.4f);
    if (on > 0.02f) {
        for (int i = 5; i >= 1; i--) { g.setColour(col.withAlpha(0.07f * on)); g.fillEllipse(c.x - r - (float)i * 1.2f, c.y - r - (float)i * 1.2f, 2 * r + (float)i * 2.4f, 2 * r + (float)i * 2.4f); }
    }
    juce::ColourGradient lg(col.brighter(0.9f).withAlpha(0.3f + 0.7f * on), c.x - r * 0.3f, c.y - r * 0.4f,
                            col.withMultipliedBrightness(0.25f + 0.75f * on), c.x + r, c.y + r, true);
    g.setGradientFill(lg); g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(Colour(0x60ffffff)); g.fillEllipse(c.x - r * 0.5f, c.y - r * 0.6f, r * 0.6f, r * 0.45f);
}

/* ------------------------------------------------------------------------------ the display --- */
void vfdGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    auto o = r.expanded(5.0f);
    g.setColour(Colour(0x26ffffff)); g.fillRoundedRectangle(o.translated(0, 1.2f), 5.0f);
    g.setColour(Colour(0xff000000)); g.fillRoundedRectangle(o, 5.0f);
    juce::ColourGradient gl(Colour(0xff030706), r.getX(), r.getY(), Colour(0xff081010), r.getRight(), r.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(r, 3.0f);
    /* the VFD's grid, barely there */
    g.setColour(Colour(0x0a6fffe0));
    for (float x = r.getX() + 2; x < r.getRight(); x += 3.0f) g.drawVerticalLine((int)x, r.getY() + 2, r.getBottom() - 2);
}
void vfdReflection(juce::Graphics &g, juce::Rectangle<float> r)
{
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip; clip.addRoundedRectangle(r, 3.0f);
    g.reduceClipRegion(clip);
    juce::Path refl;
    refl.startNewSubPath(r.getX(), r.getY());
    refl.lineTo(r.getX() + r.getWidth() * 0.55f, r.getY());
    refl.lineTo(r.getX() + r.getWidth() * 0.33f, r.getBottom());
    refl.lineTo(r.getX(), r.getBottom());
    refl.closeSubPath();
    juce::ColourGradient rg(Colour(0x12ffffff), r.getX(), r.getY(), Colour(0x02ffffff), r.getX() + r.getWidth() * 0.5f, r.getBottom(), false);
    g.setGradientFill(rg); g.fillPath(refl);
    g.setColour(Colour(0x1effffff)); g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 4, r.getRight() - 4);
}

void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, Colour c, juce::Justification j, float glow)
{
    if (glow > 0.0f) {
        g.setColour(c.withAlpha(0.09f * glow));
        for (auto o : { juce::Point<float>(-1.4f, 0), { 1.4f, 0 }, { 0, -1.4f }, { 0, 1.4f }, { -1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f }, { 1.0f, -1.0f } })
            g.drawText(t, r.translated(o.x, o.y), j, false);
    }
    g.setColour(c);
    g.drawText(t, r, j, false);
}

/* --------------------------------------------------------------------------------- the dust --- */
/* dust on the leather, under the controls: single specks (fewer in the open, more toward the bottom, the corners and
 * along the seams' edges), now and then a lint fibre. No haze: leather shows use as shine (see leather's wear), not
 * as smears */
Image dust(int w, int h, float scale, juce::uint32 seed)
{
    Image img(Image::ARGB, (int)((float)w * scale), (int)((float)h * scale), true, juce::SoftwareImageType());
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    Rng r(seed);
    const float W = (float)w, H = (float)h;
    int n = (int)(W * H / 900.0f);
    for (int i = 0; i < n; i++) {
        float x = r.next() * W, y = r.next() * H;
        float ex = std::min(x, W - x) / (W * 0.5f), ey = y / H;
        float keep = 0.15f + 0.45f * ey * ey + 0.4f * std::pow(1.0f - ex, 3.0f);
        if (r.next() > keep) continue;
        float sz = 0.14f + r.next() * r.next() * 0.6f;
        g.setColour(Colour(0xffcfcbc2).withAlpha(0.10f + 0.28f * r.next()));
        g.fillEllipse(x - sz, y - sz, 2 * sz * (0.8f + 0.4f * r.next()), 2 * sz);
    }
    for (int i = 0, m = (int)(W * H / 90000.0f); i < m; i++) {
        float x = r.next() * W, y = H * (0.35f + 0.65f * r.next()), len = 2.5f + r.next() * 6.0f, a = r.next() * 6.28f;
        juce::Path p;
        p.startNewSubPath(x, y);
        p.quadraticTo(x + std::cos(a) * len * 0.5f + r.bi() * 2.0f, y + std::sin(a) * len * 0.5f + r.bi() * 2.0f, x + std::cos(a) * len, y + std::sin(a) * len);
        g.setColour(Colour(0xffd2cec4).withAlpha(0.10f + 0.10f * r.next()));
        g.strokePath(p, juce::PathStrokeType(0.25f));
    }
    return img;
}

} // namespace ud_art
