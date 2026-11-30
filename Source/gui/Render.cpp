#include "Render.h"
#include <cmath>
#include <map>
#include <tuple>
#include <algorithm>

namespace cb::ui::render
{
namespace
{
    inline float clampf (float v, float lo, float hi) noexcept { return std::min (hi, std::max (lo, v)); }
    inline float smooth (float e0, float e1, float x) noexcept
    {
        const float t = clampf ((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }
    inline float box (float x, float x0, float x1, float soft) noexcept
    {
        return smooth (x0 - soft, x0 + soft, x) * (1.0f - smooth (x1 - soft, x1 + soft, x));
    }
    inline V3 norm (V3 v) noexcept
    {
        const float l = std::sqrt (v.x * v.x + v.y * v.y + v.z * v.z) + 1.0e-9f;
        return { v.x / l, v.y / l, v.z / l };
    }
    inline std::uint32_t hash (std::uint32_t x) noexcept
    {
        x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
        return x;
    }
    inline float hash2 (int x, int y, std::uint32_t seed) noexcept
    {
        return (float) (hash ((std::uint32_t) x * 73856093U ^ (std::uint32_t) y * 19349663U ^ seed * 83492791U) & 0xffffffU) / 16777215.0f;
    }

    // separable box blur (in place), radius in pixels
    void boxBlur (std::vector<float>& d, int w, int h, int r)
    {
        if (r < 1) return;
        std::vector<float> tmp (d.size());
        const float inv = 1.0f / (float) (2 * r + 1);
        for (int y = 0; y < h; ++y)
        {
            float acc = 0.0f;
            const float* row = d.data() + (size_t) y * (size_t) w;
            for (int i = -r; i <= r; ++i) acc += row[std::clamp (i, 0, w - 1)];
            for (int x = 0; x < w; ++x)
            {
                tmp[(size_t) y * (size_t) w + (size_t) x] = acc * inv;
                acc += row[std::min (x + r + 1, w - 1)] - row[std::max (x - r, 0)];
            }
        }
        for (int x = 0; x < w; ++x)
        {
            float acc = 0.0f;
            for (int i = -r; i <= r; ++i) acc += tmp[(size_t) std::clamp (i, 0, h - 1) * (size_t) w + (size_t) x];
            for (int y = 0; y < h; ++y)
            {
                d[(size_t) y * (size_t) w + (size_t) x] = acc * inv;
                acc += tmp[(size_t) std::min (y + r + 1, h - 1) * (size_t) w + (size_t) x]
                     - tmp[(size_t) std::max (y - r, 0) * (size_t) w + (size_t) x];
            }
        }
    }
}

Surface::Surface (int width, int hgt, float pixelsPerUnit)
    : w (width), h (hgt), s (pixelsPerUnit),
      height ((size_t) (width * hgt), 0.0f), alpha ((size_t) (width * hgt), 0.0f),
      mat ((size_t) (width * hgt), None), tint ((size_t) (width * hgt), 0.0f)
{
}

//==============================================================================
V3 env (V3 r) noexcept
{
    const float up = -r.y, sx = r.x;
    // floor -> bright front wall (what flat chrome facing you mirrors) -> ceiling
    float v;
    if (up < -0.35f)      v = 0.05f + 0.12f * smooth (-0.9f, -0.35f, up);
    else if (up < 0.06f)  v = 0.17f + 0.75f * smooth (-0.35f, -0.10f, up) - 0.10f * smooth (-0.10f, 0.06f, up);
    else                  v = 0.82f - 0.52f * smooth (0.06f, 0.40f, up);
    // dark studio flags: one narrow band just above eye level, one soft higher up
    v *= 1.0f - 0.72f * std::exp (-std::pow ((up - 0.10f) / 0.035f, 2.0f))
              - 0.35f * std::exp (-std::pow ((up - 0.34f) / 0.05f, 2.0f))
              - 0.45f * std::exp (-std::pow ((up + 0.45f) / 0.06f, 2.0f));
    V3 c { v * 0.98f, v, v * 1.03f };
    // overhead softbox, right strip light, left warm fill
    const float sb = box (sx, -0.55f, 0.55f, 0.10f) * box (up, 0.45f, 0.98f, 0.07f);
    const float rs = box (sx, 0.50f, 0.78f, 0.05f) * box (up, -0.35f, 0.65f, 0.08f);
    const float ls = box (sx, -0.85f, -0.60f, 0.06f) * box (up, -0.25f, 0.55f, 0.10f);
    c.x += 2.6f * sb + 1.5f * rs + 0.8f * ls;
    c.y += 2.7f * sb + 1.5f * rs + 0.7f * ls;
    c.z += 2.9f * sb + 1.6f * rs + 0.55f * ls;
    return c;
}

float valueNoise (float x, float y, std::uint32_t seed) noexcept
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = x - (float) xi, fy = y - (float) yi;
    const float ux = fx * fx * (3.0f - 2.0f * fx), uy = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash2 (xi, yi, seed), b = hash2 (xi + 1, yi, seed);
    const float c = hash2 (xi, yi + 1, seed), d = hash2 (xi + 1, yi + 1, seed);
    return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uy;
}

float fbm (float x, float y, std::uint32_t seed, int octaves) noexcept
{
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    for (int o = 0; o < octaves; ++o)
    {
        sum += amp * valueNoise (x, y, seed + (std::uint32_t) o * 101U);
        norm += amp;
        x *= 2.03f; y *= 2.03f; amp *= 0.5f;
    }
    return sum / norm;
}

float sdRoundRect (float px, float py, juce::Rectangle<float> r, float rad) noexcept
{
    const float qx = std::abs (px - r.getCentreX()) - (r.getWidth() * 0.5f - rad);
    const float qy = std::abs (py - r.getCentreY()) - (r.getHeight() * 0.5f - rad);
    const float ox = std::max (qx, 0.0f), oy = std::max (qy, 0.0f);
    return std::sqrt (ox * ox + oy * oy) + std::min (std::max (qx, qy), 0.0f) - rad;
}

void addBrushed (Surface& sf, float amp, std::uint32_t seed)
{
    for (int y = 0; y < sf.h; ++y)
        for (int x = 0; x < sf.w; ++x)
        {
            const auto i = sf.idx (x, y);
            if (sf.mat[i] != Chrome && sf.mat[i] != Satin) continue;
            // long horizontal streaks: stretched along x, fine along y
            const float ux = (float) x / sf.s, uy = (float) y / sf.s;
            const float n = valueNoise (ux * 0.035f, uy * 3.2f, seed) - 0.5f
                          + 0.5f * (valueNoise (ux * 0.09f, uy * 7.5f, seed + 7) - 0.5f);
            sf.height[i] += amp * n;
        }
}

void addScratches (Surface& sf, int count, float depth, std::uint32_t seed)
{
    juce::Random rnd ((juce::int64) seed);
    for (int k = 0; k < count; ++k)
    {
        const float x0 = rnd.nextFloat() * (float) sf.w, y0 = rnd.nextFloat() * (float) sf.h;
        // mostly short hairlines, some long curved swirls from polishing
        const bool swirl = rnd.nextFloat() < 0.35f;
        const float len = (swirl ? 20.0f + 60.0f * rnd.nextFloat() : 3.0f + 22.0f * rnd.nextFloat()) * sf.s;
        float ang = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
        const float curve = swirl ? (rnd.nextFloat() - 0.5f) * 0.08f / sf.s : 0.0f;
        const float d = depth * (0.3f + 0.7f * rnd.nextFloat());
        float x = x0, y = y0;
        const int steps = (int) len;
        for (int st = 0; st < steps; ++st)
        {
            const int xi = (int) x, yi = (int) y;
            if (xi >= 0 && yi >= 0 && xi < sf.w && yi < sf.h)
            {
                const auto i = sf.idx (xi, yi);
                if (sf.mat[i] == Chrome)
                {
                    const float fade = std::sin (juce::MathConstants<float>::pi * (float) st / (float) steps);
                    sf.height[i] -= d * fade;
                }
            }
            x += std::cos (ang); y += std::sin (ang);
            ang += curve;
        }
    }
}

void addPatina (Surface& sf, float amount, std::uint32_t seed)
{
    for (int y = 0; y < sf.h; ++y)
        for (int x = 0; x < sf.w; ++x)
        {
            const auto i = sf.idx (x, y);
            if (sf.mat[i] != Chrome) continue;
            const float ux = (float) x / sf.s, uy = (float) y / sf.s;
            const float n = fbm (ux * 0.012f, uy * 0.012f, seed, 4);
            const float spots = smooth (0.72f, 0.95f, fbm (ux * 0.08f, uy * 0.08f, seed + 33, 3));
            sf.tint[i] += amount * (smooth (0.45f, 0.85f, n) * 0.6f + spots * 0.5f);
        }
}

//==============================================================================
juce::Image shade (const Surface& sf, const ShadeOptions& o)
{
    juce::Image img (juce::Image::ARGB, sf.w, sf.h, true);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);

    // AO: cavity = blurred height - height (concave => occluded)
    std::vector<float> blurred = sf.height;
    const int aoR = std::max (1, (int) (o.aoRadius * sf.s));
    boxBlur (blurred, sf.w, sf.h, aoR);
    boxBlur (blurred, sf.w, sf.h, aoR);

    const float camX = o.camera.x * (float) sf.w, camY = o.camera.y * (float) sf.h;
    const float camD = o.cameraDistance * (float) sf.w;
    const V3 light = norm ({ -0.35f, -0.75f, 0.55f });

    auto H = [&] (int x, int y) { return sf.height[sf.idx (std::clamp (x, 0, sf.w - 1), std::clamp (y, 0, sf.h - 1))]; };

    for (int y = 0; y < sf.h; ++y)
    {
        for (int x = 0; x < sf.w; ++x)
        {
            const auto i = sf.idx (x, y);
            const float a = sf.alpha[i];
            if (a <= 0.0f || sf.mat[i] == None) continue;

            // normal (heights are in UI units, pixel spacing is 1/s units)
            const float dx = (H (x + 1, y) - H (x - 1, y)) * 0.5f * sf.s;
            const float dy = (H (x, y + 1) - H (x, y - 1)) * 0.5f * sf.s;
            const V3 n = norm ({ -dx, -dy, 1.0f });
            const V3 v = norm ({ camX - (float) x, camY - (float) y, camD });
            const float ndv = n.x * v.x + n.y * v.y + n.z * v.z;
            const V3 r { 2.0f * ndv * n.x - v.x, 2.0f * ndv * n.y - v.y, 2.0f * ndv * n.z - v.z };
            const V3 e = env (r);

            const float cav = blurred[i] - sf.height[i];
            const float ao = clampf (1.0f - o.aoStrength * cav * 0.22f, 0.25f, 1.0f);
            const float spec = std::pow (std::max (0.0f, (light.x + v.x) * n.x * 0.5f + (light.y + v.y) * n.y * 0.5f + (light.z + v.z) * n.z * 0.5f), 90.0f);
            const float diff = std::max (0.0f, n.x * light.x + n.y * light.y + n.z * light.z);

            float cr = 0, cg = 0, cb = 0;
            switch (sf.mat[i])
            {
                case Chrome:
                {
                    // polished chrome: mirror of the studio, faintly cool
                    // contrast curve: polished chrome mirrors darks as near-black
                    auto tm = [] (float val) { return 1.0f - std::exp (-1.25f * std::pow (std::max (0.0f, val), 1.45f)); };
                    cr = tm (e.x * 0.99f);
                    cg = tm (e.y * 0.995f);
                    cb = tm (e.z * 1.0f);
                    cr += 0.25f * spec; cg += 0.25f * spec; cb += 0.25f * spec;
                    break;
                }
                case Satin:
                {
                    const float k = 0.7f;
                    const V3 eb { 0.35f + 0.25f * e.x, 0.35f + 0.25f * e.y, 0.36f + 0.25f * e.z };
                    cr = 1.0f - std::exp (-k * eb.x); cg = 1.0f - std::exp (-k * eb.y); cb = 1.0f - std::exp (-k * eb.z);
                    cr = cr * 0.75f + 0.18f * diff; cg = cg * 0.75f + 0.18f * diff; cb = cb * 0.75f + 0.19f * diff;
                    break;
                }
                case BlackGloss:
                case BlackMatte:
                {
                    const bool gloss = sf.mat[i] == BlackGloss;
                    const float f0 = gloss ? 0.045f : 0.025f;
                    const float fr = f0 + (1.0f - f0) * std::pow (1.0f - clampf (ndv, 0.0f, 1.0f), 5.0f);
                    const float boost = gloss ? 3.6f : 0.8f;
                    const float base = gloss ? 0.018f : 0.03f;
                    // clear-coat: only bright parts of the room show up in black plastic
                    cr = base + 0.02f * diff + (1.0f - std::exp (-boost * fr * e.x * e.x * 0.6f));
                    cg = base + 0.02f * diff + (1.0f - std::exp (-boost * fr * e.y * e.y * 0.6f));
                    cb = base + 0.022f * diff + (1.0f - std::exp (-boost * fr * e.z * e.z * 0.6f));
                    if (gloss)
                    {
                        const float broad = 0.10f * std::pow (spec, 0.22f);
                        cr += 1.1f * spec + broad; cg += 1.1f * spec + broad; cb += 1.1f * spec + broad;
                    }
                    break;
                }
                default: break;
            }

            const float grime = clampf (sf.tint[i], 0.0f, 0.6f);
            cr *= ao * (1.0f - grime * 0.9f);
            cg *= ao * (1.0f - grime * 0.95f);
            cb *= ao * (1.0f - grime * 1.05f);

            const auto to8 = [] (float c) { return (juce::uint8) juce::jlimit (0, 255, (int) (std::pow (clampf (c, 0.0f, 1.0f), 0.8f) * 255.0f + 0.5f)); };
            // premultiplied ARGB
            const auto A = (juce::uint8) juce::jlimit (0, 255, (int) (a * 255.0f + 0.5f));
            juce::PixelARGB px (A, (juce::uint8) (to8 (cr) * a), (juce::uint8) (to8 (cg) * a), (juce::uint8) (to8 (cb) * a));
            *reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x, y)) = px;
        }
    }
    return img;
}

//==============================================================================
namespace
{
    // knob / dome renders: radial profile parts
    // Knob seen slightly from the front-left: the black bakelite bulb sits
    // up-left of its knurled chrome skirt, so a crescent of chrome shows on
    // the lower right like the real thing. Height = max of the two solids.
    juce::Image renderKnob (float diameter, bool big, float scale)
    {
        const float pad = 2.0f;
        const int px = (int) std::ceil ((diameter + pad * 2.0f) * scale);
        Surface sf (px, px, scale);
        const float c = (float) px * 0.5f, R = diameter * 0.5f * scale;
        const float skirtR = R * 0.93f, capR = R * (big ? 0.84f : 0.82f);
        const float sx = c + R * 0.07f, sy = c + R * 0.05f;      // skirt centre
        const float cx = c - R * 0.06f, cy = c - R * 0.05f;      // cap centre
        const float capH = diameter * (big ? 0.34f : 0.28f), skH = diameter * 0.14f;
        for (int y = 0; y < px; ++y)
            for (int x = 0; x < px; ++x)
            {
                const float fx = (float) x + 0.5f, fy = (float) y + 0.5f;
                const auto i = sf.idx (x, y);
                const float ds = std::hypot (fx - sx, fy - sy), dc = std::hypot (fx - cx, fy - cy);
                const float aS = clampf ((skirtR - ds) + 0.5f, 0.0f, 1.0f), aC = clampf ((capR - dc) + 0.5f, 0.0f, 1.0f);
                sf.alpha[i] = std::max (aS, aC);
                if (sf.alpha[i] <= 0.0f) continue;

                float hs = -1.0f, hc = -1.0f;
                if (aS > 0.0f)
                {
                    // knurled chrome skirt: rounded top edge, fine vertical knurl
                    const float rho = ds / skirtR, th = std::atan2 (fy - sy, fx - sx);
                    const float edge = clampf ((1.0f - rho) / 0.12f, 0.0f, 1.0f);
                    hs = skH * std::sqrt (1.0f - (1.0f - edge) * (1.0f - edge));
                    hs += skH * 0.05f * std::cos (th * (big ? 120.0f : 80.0f)) * smooth (0.75f, 0.9f, rho);
                }
                if (aC > 0.0f)
                {
                    const float rc = dc / capR, th = std::atan2 (fy - cy, fx - cx);
                    // bulb: one smooth dome profile (no slope breaks -> clean highlights)
                    hc = capH * std::pow (std::max (0.0f, 1.0f - std::pow (rc, 2.4f)), 0.42f) + skH * 0.5f;
                    if (rc > 0.86f) hc += capH * 0.01f * std::cos (th * 36.0f) * smooth (0.86f, 0.95f, rc);
                }
                if (hc >= hs) { sf.height[i] = hc; sf.mat[i] = BlackGloss; }
                else          { sf.height[i] = hs; sf.mat[i] = Chrome; }
            }
        addScratches (sf, big ? 10 : 4, 0.006f * diameter, (std::uint32_t) (diameter * 13.0f));
        ShadeOptions o;
        o.aoRadius = diameter * 0.03f;
        o.aoStrength = 1.2f;
        o.cameraDistance = 4.0f;
        o.camera = { 0.45f, 0.25f };
        return shade (sf, o);
    }

    juce::Image renderPushKey (float w, float h, bool pressed, float scale)
    {
        const int pw = (int) std::ceil (w * scale), ph = (int) std::ceil (h * scale);
        Surface sf (pw, ph, scale);
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, w, h);
        const float bevel = pressed ? 3.0f : 5.0f, keyH = pressed ? 4.0f : 7.0f;
        for (int y = 0; y < ph; ++y)
            for (int x = 0; x < pw; ++x)
            {
                const float ux = ((float) x + 0.5f) / scale, uy = ((float) y + 0.5f) / scale;
                const float d = sdRoundRect (ux, uy, r, 6.0f);
                const auto i = sf.idx (x, y);
                sf.alpha[i] = clampf (0.5f - d * scale, 0.0f, 1.0f);
                if (sf.alpha[i] <= 0.0f) continue;
                const float e = clampf (-d / bevel, 0.0f, 1.0f);
                // slightly concave finger face
                const float face = 0.6f * (1.0f - std::pow ((uy / h) * 2.0f - 1.0f, 2.0f));
                sf.height[i] = keyH * std::sqrt (1.0f - (1.0f - e) * (1.0f - e)) - face * e;
                sf.mat[i] = BlackGloss;
            }
        ShadeOptions o;
        o.aoRadius = 3.0f;
        o.cameraDistance = 5.0f;
        return shade (sf, o);
    }

    juce::Image renderDome (float diameter, bool pressed, float scale)
    {
        const int px = (int) std::ceil ((diameter + 2.0f) * scale);
        Surface sf (px, px, scale);
        const float c = (float) px * 0.5f, R = diameter * 0.5f * scale;
        for (int y = 0; y < px; ++y)
            for (int x = 0; x < px; ++x)
            {
                const float ddx = (float) x + 0.5f - c, ddy = (float) y + 0.5f - c;
                const float d = std::sqrt (ddx * ddx + ddy * ddy), rho = d / R;
                const auto i = sf.idx (x, y);
                sf.alpha[i] = clampf ((R - d) + 0.5f, 0.0f, 1.0f);
                if (sf.alpha[i] <= 0.0f) continue;
                if (rho > 0.78f)
                {
                    const float t = (rho - 0.78f) / 0.22f;
                    sf.height[i] = diameter * 0.08f * std::sqrt (std::max (0.0f, 1.0f - std::pow (2.0f * t - 1.0f, 2.0f)));
                    sf.mat[i] = Chrome;
                }
                else
                {
                    const float rc = rho / 0.78f;
                    sf.height[i] = diameter * (pressed ? 0.06f : 0.14f) * std::sqrt (std::max (0.0f, 1.0f - rc * rc));
                    sf.mat[i] = Satin;
                }
            }
        ShadeOptions o;
        o.aoRadius = diameter * 0.05f;
        o.cameraDistance = 6.0f;
        return shade (sf, o);
    }
}

const juce::Image& knob (float diameter, bool big, float scale)
{
    static std::map<std::tuple<int, bool, int>, juce::Image> cache;
    auto key = std::make_tuple ((int) (diameter * 4.0f), big, (int) (scale * 4.0f));
    auto it = cache.find (key);
    if (it == cache.end()) it = cache.emplace (key, renderKnob (diameter, big, scale)).first;
    return it->second;
}

const juce::Image& pushKey (float w, float h, bool pressed, float scale)
{
    static std::map<std::tuple<int, int, bool, int>, juce::Image> cache;
    auto key = std::make_tuple ((int) (w * 4.0f), (int) (h * 4.0f), pressed, (int) (scale * 4.0f));
    auto it = cache.find (key);
    if (it == cache.end()) it = cache.emplace (key, renderPushKey (w, h, pressed, scale)).first;
    return it->second;
}

const juce::Image& domeButton (float diameter, bool pressed, float scale)
{
    static std::map<std::tuple<int, bool, int>, juce::Image> cache;
    auto key = std::make_tuple ((int) (diameter * 4.0f), pressed, (int) (scale * 4.0f));
    auto it = cache.find (key);
    if (it == cache.end()) it = cache.emplace (key, renderDome (diameter, pressed, scale)).first;
    return it->second;
}

juce::Image chromeText (const juce::String& text, const juce::Font& font, juce::Rectangle<float> boxArea, float scale)
{
    const int pw = (int) std::ceil (boxArea.getWidth() * scale), ph = (int) std::ceil (boxArea.getHeight() * scale);
    // 1) coverage mask of the lettering
    juce::Image mask (juce::Image::SingleChannel, pw, ph, true);
    {
        juce::Graphics g (mask);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.setColour (juce::Colours::white);
        g.setFont (font);
        g.drawText (text, juce::Rectangle<float> (0.0f, 0.0f, boxArea.getWidth(), boxArea.getHeight()), juce::Justification::centred, false);
    }
    Surface sf (pw, ph, scale);
    std::vector<float> cov ((size_t) (pw * ph));
    {
        juce::Image::BitmapData md (mask, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < ph; ++y)
            for (int x = 0; x < pw; ++x)
                cov[(size_t) y * (size_t) pw + (size_t) x] = (float) *md.getPixelPointer (x, y) / 255.0f;
    }
    // 2) bevel: blurred coverage becomes a rounded, cast-metal letter profile
    std::vector<float> hb = cov;
    const int br = std::max (1, (int) (font.getHeight() * 0.035f * scale));
    boxBlur (hb, pw, ph, br);
    boxBlur (hb, pw, ph, br);
    for (size_t i = 0; i < cov.size(); ++i)
    {
        sf.alpha[i] = cov[i];
        if (cov[i] <= 0.0f) continue;
        sf.mat[i] = Chrome;
        sf.height[i] = std::sqrt (std::max (0.0f, hb[i])) * font.getHeight() * 0.09f;
    }
    ShadeOptions o;
    o.aoRadius = 1.5f;
    o.aoStrength = 0.4f;
    o.cameraDistance = 3.0f;
    return shade (sf, o);
}
} // namespace cb::ui::render
