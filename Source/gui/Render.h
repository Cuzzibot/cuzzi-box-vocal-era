#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include <cstdint>

// Procedural "photographed hardware" render pipeline (our own).
//
// Every metal / plastic part is described as a height field + material map,
// lit per pixel: normals from the height field, reflection vector against an
// HDR studio environment (softboxes, strip lights, dark flags, floor bounce),
// Fresnel for the plastics, ambient occlusion from a blurred-height cavity
// term, and noise-based brushing, micro-scratches and patina on the chrome.
// Parts are rendered once into cached images (never on the audio thread).
namespace cb::ui::render
{
struct V3 { float x = 0, y = 0, z = 0; };

enum Mat : std::uint8_t { None = 0, Chrome, BlackGloss, BlackMatte, Satin };

struct Surface
{
    Surface (int w, int h, float pixelsPerUnit);
    int w, h;
    float s;                        // pixels per UI unit
    std::vector<float> height;      // in UI units
    std::vector<float> alpha;       // coverage 0..1
    std::vector<std::uint8_t> mat;
    std::vector<float> tint;        // 0..1 extra darkening (patina/grime)

    size_t idx (int x, int y) const noexcept { return (size_t) y * (size_t) w + (size_t) x; }
};

// HDR studio environment, r = unit reflection vector (x right, y down, z toward viewer)
V3 env (V3 r) noexcept;

float valueNoise (float x, float y, std::uint32_t seed) noexcept;
float fbm (float x, float y, std::uint32_t seed, int octaves = 4) noexcept;
float sdRoundRect (float px, float py, juce::Rectangle<float> r, float radius) noexcept;

void addBrushed (Surface&, float amplitude, std::uint32_t seed);
void addScratches (Surface&, int count, float depth, std::uint32_t seed);
void addPatina (Surface&, float amount, std::uint32_t seed);

struct ShadeOptions
{
    float aoRadius = 6.0f;      // UI units
    float aoStrength = 0.9f;
    juce::Point<float> camera { 0.5f, 0.35f }; // normalised over the surface
    float cameraDistance = 2.2f;               // x surface width
};
juce::Image shade (const Surface&, const ShadeOptions& = {});

// Cached part renders (sizes in UI units, rendered at `scale` px per unit)
const juce::Image& knob (float diameter, bool big, float scale);
const juce::Image& pushKey (float w, float h, bool pressed, float scale);
const juce::Image& domeButton (float diameter, bool pressed, float scale);
juce::Image chromeText (const juce::String& text, const juce::Font& font, juce::Rectangle<float> box, float scale);
} // namespace cb::ui::render
