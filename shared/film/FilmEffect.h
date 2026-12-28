#pragma once

// Film theme post-process (CPU / snapshot path).
//
// Full-canvas ImageEffectFilter matching the NeuerLook prototype white-ink
// pipeline:
//   1. global bloom over every bright pixel (text, logo, readout, curve,
//      slider thumbs) - GLOW WHITE scales the halo strength
//   2. deterministic 256x256 monochrome grain tile added uniformly to RGB
//      (static tile, no grain animation)
//
// Defaults are the baked prototype values: GRAIN 0.04, GLOW WHITE 0.20x.
// Only white-ink mode is implemented.

#include <juce_graphics/juce_graphics.h>
#include <juce_opengl/juce_opengl.h>

#include <array>
#include <cmath>
#include <vector>
#include "KlangTheme.h"

namespace polyui
{

// Deterministic tileable monochrome film grain (same seed/algorithm as the
// prototype and the GPU path).
inline juce::Image createFilmGrainTile()
{
    const int size = klangtheme::film::grain::tileSize;
    juce::Image tile(juce::Image::RGB, size, size, false);
    juce::Random random((juce::int64) klangtheme::film::grain::seed);
    juce::Image::BitmapData data(tile, juce::Image::BitmapData::writeOnly);

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float sum = random.nextFloat() + random.nextFloat()
                              + random.nextFloat();
            const float n = ((sum / 3.0f) - 0.5f) * 2.0f;
            const int v = juce::jlimit(
                0, 255, juce::roundToInt(127.5f + 127.5f * n));
            data.setPixelColour(x, y, juce::Colour::fromRGB(
                                          (juce::uint8) v, (juce::uint8) v,
                                          (juce::uint8) v));
        }
    }

    return tile;
}

class FilmEffect final : public juce::ImageEffectFilter
{
public:
    FilmEffect() = default;

    void setEnabled(bool shouldBeEnabled) noexcept
    {
        enabled = shouldBeEnabled;
    }

    bool isEnabled() const noexcept { return enabled; }

    void setGrainOpacity(float opacity) noexcept
    {
        grainAmount = juce::jlimit(0.0f, 0.25f, opacity);
    }

    void setWhiteGlow(float factor) noexcept
    {
        whiteGlow = juce::jlimit(0.0f, klangtheme::film::glow::whiteMax,
                                 factor);
    }

    // 0 = canvas background, 1 = full image (150 ms ease-out intro in editor).
    void setIntroProgress(float progress) noexcept
    {
        introProgress = juce::jlimit(0.0f, 1.0f, progress);
    }

    float getIntroProgress() const noexcept { return introProgress; }

    // Dropdown backdrop halo (prototype rules): rects in film design
    // coordinates (1388 x 748), amount 0..1 (0.9 * glow * fade). Pixels
    // outside both rects within 26 design px get blurred + warm-glowed.
    // Two rects so the halo follows the visible list boxes (main list +
    // submenu) instead of their union (which would miss the inner edge
    // at the transparent notch below the main list).
    void setDropdownHalo(juce::Rectangle<int> rect,
                         juce::Rectangle<int> rect2, float amount) noexcept
    {
        haloRect = rect;
        haloRect2 = rect2;
        haloAmount = juce::jlimit(0.0f, 1.0f, amount);
    }

    float getGrainOpacity() const noexcept { return grainAmount; }
    float getWhiteGlow() const noexcept { return whiteGlow; }

    void setGrainTile(const juce::Image& tile)
    {
        if (! tile.isValid())
            return;

        const int tw = tile.getWidth();
        const int th = tile.getHeight();

        if (tw <= 0 || th <= 0)
            return;

        noise.resize((size_t) grainTileSize * (size_t) grainTileSize);

        for (int y = 0; y < grainTileSize; ++y)
        {
            for (int x = 0; x < grainTileSize; ++x)
            {
                const auto pixel = tile.getPixelAt(x % tw, y % th);
                noise[(size_t) y * (size_t) grainTileSize + (size_t) x] =
                    ((float) pixel.getRed() - 127.5f) / 127.5f;
            }
        }

        hasNoise = true;
    }

    void applyEffect(juce::Image& sourceImage, juce::Graphics& destContext,
                     float scaleFactor, float alpha) override
    {
        // Painting into the GL framebuffer: the GPU shader applies the
        // whole film pass (incl. intro mix) — pass the raw image through
        // here to avoid double processing at the CPU->GL hand-over.
        if (juce::OpenGLContext::getCurrentContext() != nullptr)
        {
            destContext.drawImageAt(sourceImage, 0, 0);
            return;
        }

        const int w = sourceImage.getWidth();
        const int h = sourceImage.getHeight();

        // Lazily build the deterministic grain tile only when the film effect
        // is actually enabled (keeps normal KLANG theme instances untouched).
        if (enabled && ! hasNoise && grainAmount > 0.0001f)
            setGrainTile(createFilmGrainTile());

        if (! enabled || w <= 0 || h <= 0
            || (whiteGlow <= 0.0001f
                && (grainAmount <= 0.0001f || ! hasNoise)
                && haloAmount <= 0.0001f))
        {
            destContext.drawImageAt(sourceImage, 0, 0);
            return;
        }

        const float safeScale = juce::jmax(0.01f, scaleFactor);
        const juce::Image::BitmapData srcData(
            sourceImage, juce::Image::BitmapData::readOnly);

        // ---- 1. Global bloom pass (quarter resolution, two box blurs) ------
        constexpr int down = 4;
        const int sw = juce::jmax(1, (w + down - 1) / down);
        const int sh = juce::jmax(1, (h + down - 1) / down);
        const bool hasBloom = whiteGlow > 0.0001f;
        auto& bloom = bloomBuffer;

        if (hasBloom)
        {
            bloom.resize((size_t) sw * (size_t) sh * 3u);
            constexpr float threshold = 0.55f;

            for (int sy = 0; sy < sh; ++sy)
            {
                const int y0 = sy * down;
                const int y1 = juce::jmin(h, y0 + down);

                for (int sx = 0; sx < sw; ++sx)
                {
                    const int x0 = sx * down;
                    const int x1 = juce::jmin(w, x0 + down);
                    float r = 0.0f, g = 0.0f, b = 0.0f;
                    int count = 0;

                    for (int yy = y0; yy < y1; ++yy)
                    {
                        for (int xx = x0; xx < x1; ++xx)
                        {
                            const auto* p =
                                reinterpret_cast<const juce::PixelARGB*>(
                                    srcData.getPixelPointer(xx, yy));
                            r += (float) p->getRed();
                            g += (float) p->getGreen();
                            b += (float) p->getBlue();
                            ++count;
                        }
                    }

                    if (count <= 0)
                        continue;

                    const float inv = 1.0f / (255.0f * (float) count);
                    r *= inv;
                    g *= inv;
                    b *= inv;
                    const float luma = 0.299f * r + 0.587f * g + 0.114f * b;
                    const float t = juce::jlimit(
                        0.0f, 1.0f, (luma - threshold) / 0.35f);
                    const size_t idx =
                        ((size_t) sy * (size_t) sw + (size_t) sx) * 3u;
                    bloom[idx] = r * t;
                    bloom[idx + 1] = g * t;
                    bloom[idx + 2] = b * t;
                }
            }

            auto& scratch = bloomScratch;
            const int blurRadius = juce::jmax(1, juce::roundToInt(safeScale));

            for (int pass = 0; pass < 2; ++pass)
            {
                boxBlur(bloom, scratch, sw, sh, blurRadius, true);
                boxBlur(scratch, bloom, sw, sh, blurRadius, false);
            }
        }

        // ---- 2. Composite bloom + luminance grain mask ---------------------
        const auto format = sourceImage.getFormat() == juce::Image::ARGB
                                ? juce::Image::ARGB
                                : juce::Image::RGB;

        if (! resultImage.isValid() || resultImage.getWidth() != w
            || resultImage.getHeight() != h
            || resultImage.getFormat() != format)
            resultImage = juce::Image(format, w, h, true);

        const juce::Image::BitmapData outData(
            resultImage, juce::Image::BitmapData::writeOnly);

        const float bloomStrength = 0.38f * whiteGlow;
        const float grainAmplitude = grainAmount;
        const float invScale = 1.0f / safeScale;
        const bool useGrain = hasNoise && grainAmount > 0.0001f;

        for (int y = 0; y < h; ++y)
        {
            const int ty = useGrain
                               ? (((int) std::floor((float) y * invScale))
                                  & (grainTileSize - 1))
                               : 0;

            for (int x = 0; x < w; ++x)
            {
                const auto* sp = reinterpret_cast<const juce::PixelARGB*>(
                    srcData.getPixelPointer(x, y));

                float r = (float) sp->getRed() / 255.0f;
                float g = (float) sp->getGreen() / 255.0f;
                float b = (float) sp->getBlue() / 255.0f;

                if (hasBloom)
                {
                    const float fx = juce::jlimit(
                        0.0f, (float) (sw - 1),
                        ((float) x + 0.5f) / (float) down - 0.5f);
                    const float fy = juce::jlimit(
                        0.0f, (float) (sh - 1),
                        ((float) y + 0.5f) / (float) down - 0.5f);
                    const int x0 = (int) std::floor(fx);
                    const int y0 = (int) std::floor(fy);
                    const int x1 = juce::jmin(sw - 1, x0 + 1);
                    const int y1 = juce::jmin(sh - 1, y0 + 1);
                    const float ax = fx - (float) x0;
                    const float ay = fy - (float) y0;

                    const auto sample = [&](int channel)
                    {
                        const auto at = [&](int px, int py)
                        {
                            return bloom[((size_t) py * (size_t) sw
                                          + (size_t) px)
                                             * 3u
                                         + (size_t) channel];
                        };
                        const float top = at(x0, y0)
                                          + (at(x1, y0) - at(x0, y0)) * ax;
                        const float bot = at(x0, y1)
                                          + (at(x1, y1) - at(x0, y1)) * ax;
                        return top + (bot - top) * ay;
                    };

                    float glowR = sample(0);
                    float glowG = sample(1);
                    float glowB = sample(2);
                    const float glowLuma =
                        0.299f * glowR + 0.587f * glowG + 0.114f * glowB;

                    if (glowLuma > 0.0001f)
                    {
                        const float boost = std::pow(glowLuma, 0.55f)
                                            / glowLuma;
                        glowR *= boost;
                        glowG *= boost;
                        glowB *= boost;
                    }

                    r = juce::jlimit(0.0f, 1.0f, r + glowR * bloomStrength);
                    g = juce::jlimit(0.0f, 1.0f, g + glowG * bloomStrength);
                    b = juce::jlimit(0.0f, 1.0f, b + glowB * bloomStrength);
                }

                if (useGrain)
                {
                    const float cap = 1.0f - grainAmplitude;
                    r = juce::jmin(r, cap);
                    g = juce::jmin(g, cap);
                    b = juce::jmin(b, cap);
                    const int tx = ((int) std::floor((float) x * invScale))
                                   & (grainTileSize - 1);
                    const float n =
                        noise[(size_t) ty * (size_t) grainTileSize
                              + (size_t) tx]
                        * grainAmplitude;
                    r += n;
                    g += n;
                    b += n;
                }

                if (haloAmount > 0.0001f
                    && (! haloRect.isEmpty() || ! haloRect2.isEmpty()))
                {
                    // Dropdown backdrop: blur + warm glow in a feathered
                    // halo around the open list(s) (prototype formula).
                    const float designX = (float) x * invScale;
                    const float designY = (float) y * invScale;
                    const auto rectDist = [&](const juce::Rectangle<int>& rr)
                    {
                        const float left = (float) rr.getX();
                        const float right = (float) rr.getRight();
                        const float top = (float) rr.getY();
                        const float bottom = (float) rr.getBottom();
                        const bool inside =
                            designX >= left && designX < right
                            && designY >= top && designY < bottom;
                        const float dx = juce::jmax(
                            0.0f, juce::jmax(left - designX, designX - right));
                        const float dy = juce::jmax(
                            0.0f, juce::jmax(top - designY, designY - bottom));
                        return inside ? -1.0f : std::sqrt(dx * dx + dy * dy);
                    };

                    float dist = 1.0e9f;

                    if (! haloRect.isEmpty())
                        dist = juce::jmin(dist, rectDist(haloRect));

                    if (! haloRect2.isEmpty())
                    {
                        const float d2 = rectDist(haloRect2);
                        dist = d2 < 0.0f ? -1.0f : juce::jmin(dist, d2);
                    }

                    if (dist >= 0.0f && dist < 26.0f)
                    {
                            float wgt = 1.0f - dist / 26.0f;
                            wgt = wgt * wgt * (3.0f - 2.0f * wgt) * haloAmount;

                            const int rad = juce::jmax(
                                1, juce::roundToInt(4.0f * safeScale));
                            const int drad = juce::jmax(
                                1, juce::roundToInt(2.83f * safeScale));
                            const auto sampleAt = [&](int xx, int yy,
                                                      float& sr, float& sg,
                                                      float& sb)
                            {
                                xx = juce::jlimit(0, w - 1, xx);
                                yy = juce::jlimit(0, h - 1, yy);
                                const auto* q =
                                    reinterpret_cast<const juce::PixelARGB*>(
                                        srcData.getPixelPointer(xx, yy));
                                sr = (float) q->getRed() / 255.0f;
                                sg = (float) q->getGreen() / 255.0f;
                                sb = (float) q->getBlue() / 255.0f;
                            };

                            float c0r, c0g, c0b;
                            float r1, g1, b1, r2, g2, b2, r3, g3, b3;
                            float r4, g4, b4, r5, g5, b5, r6, g6, b6;
                            float r7, g7, b7, r8, g8, b8;
                            sampleAt(x, y, c0r, c0g, c0b);
                            sampleAt(x + rad, y, r1, g1, b1);
                            sampleAt(x - rad, y, r2, g2, b2);
                            sampleAt(x, y + rad, r3, g3, b3);
                            sampleAt(x, y - rad, r4, g4, b4);
                            sampleAt(x + drad, y + drad, r5, g5, b5);
                            sampleAt(x - drad, y + drad, r6, g6, b6);
                            sampleAt(x + drad, y - drad, r7, g7, b7);
                            sampleAt(x - drad, y - drad, r8, g8, b8);

                            const float br = (c0r * 4.0f
                                              + (r1 + r2 + r3 + r4) * 2.0f
                                              + r5 + r6 + r7 + r8) / 16.0f;
                            const float bg2 = (c0g * 4.0f
                                               + (g1 + g2 + g3 + g4) * 2.0f
                                               + g5 + g6 + g7 + g8) / 16.0f;
                            const float bb = (c0b * 4.0f
                                              + (b1 + b2 + b3 + b4) * 2.0f
                                              + b5 + b6 + b7 + b8) / 16.0f;

                            r += (br - r) * (wgt * 0.45f);
                            g += (bg2 - g) * (wgt * 0.45f);
                            b += (bb - b) * (wgt * 0.45f);

                            r += (1.0f - r) * (wgt * 0.12f);
                            g += (0.957f - g) * (wgt * 0.12f);
                            b += (0.894f - b) * (wgt * 0.12f);
                        }
                }

                if (introProgress < 0.999f)
                {
                    // Intro fade-in from the canvas background colour (#141517).
                    constexpr float bgR = 20.0f / 255.0f;
                    constexpr float bgG = 21.0f / 255.0f;
                    constexpr float bgB = 23.0f / 255.0f;
                    r = bgR + (juce::jlimit(0.0f, 1.0f, r) - bgR)
                                 * introProgress;
                    g = bgG + (juce::jlimit(0.0f, 1.0f, g) - bgG)
                                 * introProgress;
                    b = bgB + (juce::jlimit(0.0f, 1.0f, b) - bgB)
                                 * introProgress;
                }

                auto* dp = reinterpret_cast<juce::PixelARGB*>(
                    outData.getPixelPointer(x, y));
                dp->setARGB(
                    sp->getAlpha(),
                    (juce::uint8) juce::jlimit(
                        0, 255, juce::roundToInt(r * 255.0f)),
                    (juce::uint8) juce::jlimit(
                        0, 255, juce::roundToInt(g * 255.0f)),
                    (juce::uint8) juce::jlimit(
                        0, 255, juce::roundToInt(b * 255.0f)));
            }
        }

        juce::Graphics::ScopedSaveState saveState(destContext);
        destContext.setOpacity(alpha);
        destContext.drawImageAt(resultImage, 0, 0);
    }

private:
    static constexpr int grainTileSize = 256;

    void boxBlur(const std::vector<float>& in,
                 std::vector<float>& out, int w, int h, int radius,
                 bool horizontal)
    {
        out.resize(in.size());

        if (horizontal)
        {
            auto& prefix = blurPrefix;
            prefix.resize((size_t) w + 1u);

            for (int y = 0; y < h; ++y)
            {
                for (int c = 0; c < 3; ++c)
                {
                    prefix[0] = 0.0f;

                    for (int x = 0; x < w; ++x)
                        prefix[(size_t) x + 1u] =
                            prefix[(size_t) x]
                            + in[((size_t) y * (size_t) w + (size_t) x) * 3u
                                 + (size_t) c];

                    for (int x = 0; x < w; ++x)
                    {
                        const int x0 = juce::jmax(0, x - radius);
                        const int x1 = juce::jmin(w - 1, x + radius);
                        const float sum = prefix[(size_t) x1 + 1u]
                                          - prefix[(size_t) x0];
                        out[((size_t) y * (size_t) w + (size_t) x) * 3u
                            + (size_t) c] =
                            sum / (float) (x1 - x0 + 1);
                    }
                }
            }
        }
        else
        {
            auto& prefix = blurPrefix;
            prefix.resize((size_t) h + 1u);

            for (int x = 0; x < w; ++x)
            {
                for (int c = 0; c < 3; ++c)
                {
                    prefix[0] = 0.0f;

                    for (int y = 0; y < h; ++y)
                        prefix[(size_t) y + 1u] =
                            prefix[(size_t) y]
                            + in[((size_t) y * (size_t) w + (size_t) x) * 3u
                                 + (size_t) c];

                    for (int y = 0; y < h; ++y)
                    {
                        const int y0 = juce::jmax(0, y - radius);
                        const int y1 = juce::jmin(h - 1, y + radius);
                        const float sum = prefix[(size_t) y1 + 1u]
                                          - prefix[(size_t) y0];
                        out[((size_t) y * (size_t) w + (size_t) x) * 3u
                            + (size_t) c] =
                            sum / (float) (y1 - y0 + 1);
                    }
                }
            }
        }
    }

    std::vector<float> noise;
    std::vector<float> bloomBuffer;
    std::vector<float> bloomScratch;
    std::vector<float> blurPrefix;
    juce::Image resultImage;
    bool hasNoise = false;
    bool enabled = false;
    float grainAmount = klangtheme::film::grain::opacity;
    float whiteGlow = klangtheme::film::glow::defaultWhiteFactor;
    float introProgress = 1.0f;
    juce::Rectangle<int> haloRect;
    juce::Rectangle<int> haloRect2;
    float haloAmount = 0.0f;
};

} // namespace polyui
