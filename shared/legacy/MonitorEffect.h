#pragma once

// CRT / monitor look for the whole KLANG page (MONITOR option, CPU path).
//
// Implemented as a JUCE ImageEffectFilter: JUCE renders the component and all
// of its children into an image, then calls applyEffect(). We never touch the
// component hierarchy, so hitboxes and the layout stay exactly as they are.
//
// Pipeline:
//   1. composite the source over the page background into a flat RGB buffer
//      at full resolution
//   2. bright pass + small box blur on that buffer (quarter resolution) -> glow
//   3. barrel warp with bilinear sampling: bulge, vignette, rounded bezel,
//      glow (all off at CURVATURE 0)
//   4. draw horizontal scanlines
//
// The effect is only installed while the MONITOR switch is on, so the default
// UI keeps its plain rendering path.

#include <juce_graphics/juce_graphics.h>

#include <cmath>
#include <vector>

namespace polyui
{

class MonitorEffect final : public juce::ImageEffectFilter
{
public:
    void setEnabled(bool shouldBeEnabled) noexcept
    {
        enabled = shouldBeEnabled;
    }

    bool isEnabled() const noexcept
    {
        return enabled;
    }

    // Colour the content is composited over. The editor paints the same colour
    // behind the content, so transparent areas stay correct.
    void setBackgroundColour(juce::Colour colour)
    {
        bgR = (float) colour.getRed();
        bgG = (float) colour.getGreen();
        bgB = (float) colour.getBlue();
    }

    void setBezelColour(juce::Colour colour)
    {
        bezelR = (float) colour.getRed();
        bezelG = (float) colour.getGreen();
        bezelB = (float) colour.getBlue();
    }

    // Strengths in 0..1: curvature, scanline depth, glow.
    void setAmounts(float curveAmount, float scanAmount, float glowAmount)
    {
        curve = juce::jlimit(0.0f, 1.0f, curveAmount);
        scan = juce::jlimit(0.0f, 1.0f, scanAmount);
        glow = juce::jlimit(0.0f, 1.0f, glowAmount);
    }

    void applyEffect(juce::Image& sourceImage,
                     juce::Graphics& destContext,
                     float scaleFactor,
                     float alpha) override
    {
        const int w = sourceImage.getWidth();
        const int h = sourceImage.getHeight();

        if (! enabled || w < 8 || h < 8)
        {
            destContext.drawImageAt(sourceImage, 0, 0);
            return;
        }

        juce::Graphics::ScopedSaveState saveState(destContext);

        if (alpha < 0.999f)
            destContext.beginTransparencyLayer(alpha);

        const juce::Image::BitmapData src(sourceImage,
                                          juce::Image::BitmapData::readOnly);

        // Always full resolution: even half resolution makes the value
        // readouts unreadable while dragging.
        constexpr int ds = 1;
        const int hw = (w + ds - 1) / ds;
        const int hh = (h + ds - 1) / ds;

        buildBuffer(src, w, h, hw, hh, ds);
        buildGlow(hw, hh, ds);

        if (warp.getWidth() != hw || warp.getHeight() != hh)
            warp = juce::Image(juce::Image::RGB, hw, hh, false);

        renderWarp(hw, hh, ds);

        if constexpr (ds == 1)
        {
            destContext.drawImageAt(warp, 0, 0);
        }
        else
        {
            destContext.setImageResamplingQuality(
                juce::Graphics::mediumResamplingQuality);
            destContext.drawImage(warp, 0, 0, w, h, 0, 0, hw, hh, false);
        }

        drawScanlines(destContext, w, h, scaleFactor);

        if (alpha < 0.999f)
            destContext.endTransparencyLayer();
    }

private:
    struct Pixel
    {
        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
    };

    // Fast divide by 255 for values below 65536.
    static inline int div255(int value)
    {
        return (value * 0x8081) >> 23;
    }

    // Bilinear sample from the flat full-resolution RGB buffer.
    static inline void sampleFlat(const std::vector<juce::uint8>& pixels,
                                  int width, int height,
                                  float x, float y, Pixel& out)
    {
        x = juce::jlimit(0.0f, (float) width - 1.001f, x);
        y = juce::jlimit(0.0f, (float) height - 1.001f, y);

        const int x0 = (int) x;
        const int y0 = (int) y;
        const int x1 = juce::jmin(x0 + 1, width - 1);
        const int y1 = juce::jmin(y0 + 1, height - 1);
        const int fx = (int) ((x - (float) x0) * 256.0f);
        const int fy = (int) ((y - (float) y0) * 256.0f);
        const int ifx = 256 - fx;
        const int ify = 256 - fy;

        const auto* r0 = pixels.data() + (size_t) y0 * (size_t) width * 3;
        const auto* r1 = pixels.data() + (size_t) y1 * (size_t) width * 3;
        const int i0 = x0 * 3;
        const int i1 = x1 * 3;

        const int topB = (r0[i0 + 0] * ifx + r0[i1 + 0] * fx) >> 8;
        const int topG = (r0[i0 + 1] * ifx + r0[i1 + 1] * fx) >> 8;
        const int topR = (r0[i0 + 2] * ifx + r0[i1 + 2] * fx) >> 8;
        const int botB = (r1[i0 + 0] * ifx + r1[i1 + 0] * fx) >> 8;
        const int botG = (r1[i0 + 1] * ifx + r1[i1 + 1] * fx) >> 8;
        const int botR = (r1[i0 + 2] * ifx + r1[i1 + 2] * fx) >> 8;

        out.b = (float) ((topB * ify + botB * fy) >> 8);
        out.g = (float) ((topG * ify + botG * fy) >> 8);
        out.r = (float) ((topR * ify + botR * fy) >> 8);
    }

    // Flat RGB buffer, composited over the page background. ds == 1 keeps the
    // full resolution; ds == 2 box-averages 2x2 for the fast drag path.
    void buildBuffer(const juce::Image::BitmapData& src, int w, int h,
                     int hw, int hh, int ds)
    {
        const auto size = (size_t) hw * (size_t) hh * 3;

        if (flat.size() != size)
            flat.resize(size);

        const bool hasAlpha = src.pixelStride >= 4;
        const int stride = src.pixelStride;
        const int bgRi = (int) bgR;
        const int bgGi = (int) bgG;
        const int bgBi = (int) bgB;

        if (ds == 1)
        {
            for (int y = 0; y < h; ++y)
            {
                const auto* row = src.getLinePointer(y);
                auto* dst = flat.data() + (size_t) y * (size_t) w * 3;

                for (int x = 0; x < w; ++x)
                {
                    const auto* p = row + x * stride;
                    const int a = hasAlpha ? p[3] : 255;
                    const int inv = 255 - a;

                    dst[x * 3 + 0] = (juce::uint8) juce::jmin(
                        255, p[0] + div255(bgBi * inv));
                    dst[x * 3 + 1] = (juce::uint8) juce::jmin(
                        255, p[1] + div255(bgGi * inv));
                    dst[x * 3 + 2] = (juce::uint8) juce::jmin(
                        255, p[2] + div255(bgRi * inv));
                }
            }

            return;
        }

        for (int y = 0; y < hh; ++y)
        {
            const int sy0 = juce::jmin(h - 1, y * 2);
            const int sy1 = juce::jmin(h - 1, y * 2 + 1);
            const auto* r0 = src.getLinePointer(sy0);
            const auto* r1 = src.getLinePointer(sy1);

            auto* dst = flat.data() + (size_t) y * (size_t) hw * 3;

            for (int x = 0; x < hw; ++x)
            {
                const int sx0 = juce::jmin(w - 1, x * 2);
                const int sx1 = juce::jmin(w - 1, x * 2 + 1);

                const auto* p00 = r0 + sx0 * stride;
                const auto* p10 = r0 + sx1 * stride;
                const auto* p01 = r1 + sx0 * stride;
                const auto* p11 = r1 + sx1 * stride;

                const int b = (p00[0] + p10[0] + p01[0] + p11[0] + 2) >> 2;
                const int g = (p00[1] + p10[1] + p01[1] + p11[1] + 2) >> 2;
                const int r = (p00[2] + p10[2] + p01[2] + p11[2] + 2) >> 2;
                const int a = hasAlpha
                                  ? (p00[3] + p10[3] + p01[3] + p11[3] + 2) >> 2
                                  : 255;
                const int inv = 255 - a;

                dst[x * 3 + 0] = (juce::uint8) juce::jmin(
                    255, b + div255(bgBi * inv));
                dst[x * 3 + 1] = (juce::uint8) juce::jmin(
                    255, g + div255(bgGi * inv));
                dst[x * 3 + 2] = (juce::uint8) juce::jmin(
                    255, r + div255(bgRi * inv));
            }
        }
    }

    static void boxBlur(std::vector<float>& image, int width, int height,
                        int radius)
    {
        if (radius <= 0 || width <= 1 || height <= 1)
            return;

        const auto size = (size_t) width * (size_t) height * 3;
        std::vector<float> temp(size, 0.0f);

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                float sum[3] { 0.0f, 0.0f, 0.0f };
                int taps = 0;

                for (int dx = -radius; dx <= radius; ++dx)
                {
                    const int sx = juce::jlimit(0, width - 1, x + dx);
                    const size_t index =
                        ((size_t) y * (size_t) width + (size_t) sx) * 3;

                    for (int c = 0; c < 3; ++c)
                        sum[c] += image[index + (size_t) c];

                    ++taps;
                }

                const size_t index =
                    ((size_t) y * (size_t) width + (size_t) x) * 3;

                for (int c = 0; c < 3; ++c)
                    temp[index + (size_t) c] = sum[c] / (float) taps;
            }
        }

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                float sum[3] { 0.0f, 0.0f, 0.0f };
                int taps = 0;

                for (int dy = -radius; dy <= radius; ++dy)
                {
                    const int sy = juce::jlimit(0, height - 1, y + dy);
                    const size_t index =
                        ((size_t) sy * (size_t) width + (size_t) x) * 3;

                    for (int c = 0; c < 3; ++c)
                        sum[c] += temp[index + (size_t) c];

                    ++taps;
                }

                const size_t index =
                    ((size_t) y * (size_t) width + (size_t) x) * 3;

                for (int c = 0; c < 3; ++c)
                    image[index + (size_t) c] = sum[c] / (float) taps;
            }
        }
    }

    void buildGlow(int hw, int hh, int ds)
    {
        if (glow <= 0.001f)
        {
            glowData.clear();
            return;
        }

        const int step = juce::jmax(1, 4 / ds);
        const int bw = juce::jmax(1, (hw + step - 1) / step);
        const int bh = juce::jmax(1, (hh + step - 1) / step);
        const auto size = (size_t) bw * (size_t) bh * 3;

        if (glowData.size() != size)
            glowData.assign(size, 0.0f);

        constexpr float threshold = 0.58f;

        for (int y = 0; y < bh; ++y)
        {
            const int sy = juce::jmin(hh - 1, y * step);
            const auto* srcRow = flat.data() + (size_t) sy * (size_t) hw * 3;
            auto* dst = glowData.data() + (size_t) y * (size_t) bw * 3;

            for (int x = 0; x < bw; ++x)
            {
                const int sx = juce::jmin(hw - 1, x * step);
                const auto* p = srcRow + sx * 3;

                const float luma =
                    ((float) p[2] + (float) p[1] + (float) p[0]) / 3.0f / 255.0f;
                const float t = juce::jlimit(
                    0.0f, 1.0f, (luma - threshold) / (1.0f - threshold));

                dst[x * 3 + 0] = (float) p[0] * t;
                dst[x * 3 + 1] = (float) p[1] * t;
                dst[x * 3 + 2] = (float) p[2] * t;
            }
        }

        boxBlur(glowData, bw, bh, 2);
        boxBlur(glowData, bw, bh, 3);
    }

    void renderWarp(int hw, int hh, int ds)
    {
        juce::Image::BitmapData dst(warp, juce::Image::BitmapData::writeOnly);

        // At CURVATURE 0 there is no geometric distortion at all: no bulge,
        // no vignette and no rounded bezel. Scanlines and glow stay.
        const float k = 0.084f * curve;
        const float vignette = 0.75f * curve;
        const float cornerRadius =
            juce::jmax(0.0f, 0.049f * curve * (float) hh);
        const float glowGain = 0.85f * glow;

        const int step = juce::jmax(1, 4 / ds);
        const int bw = juce::jmax(1, (hw + step - 1) / step);
        const int bh = juce::jmax(1, (hh + step - 1) / step);

        const float halfW = (float) hw * 0.5f;
        const float halfH = (float) hh * 0.5f;
        const float innerW = halfW - cornerRadius;
        const float innerH = halfH - cornerRadius;

        for (int y = 0; y < hh; ++y)
        {
            auto* row = dst.getLinePointer(y);
            const float v = 2.0f * ((float) y + 0.5f) / (float) hh - 1.0f;
            const float dy = std::abs((float) y + 0.5f - halfH) - innerH;

            for (int x = 0; x < hw; ++x)
            {
                auto* out = row + x * 3;

                const float u = 2.0f * ((float) x + 0.5f) / (float) hw - 1.0f;
                const float r2 = u * u + v * v;
                const float bulge = 1.0f + k * r2;
                const float su = u * bulge;
                const float sv = v * bulge;

                const float dx = std::abs((float) x + 0.5f - halfW) - innerW;
                const float q = (dx > 0.0f && dy > 0.0f)
                                    ? std::sqrt(dx * dx + dy * dy)
                                    : juce::jmax(dx, dy);

                if (std::abs(su) > 1.0f || std::abs(sv) > 1.0f
                    || q > cornerRadius)
                {
                    // Outside the glass: keep the page background colour
                    // instead of a black bezel.
                    out[0] = (juce::uint8) juce::jlimit(0, 255, (int) bezelB);
                    out[1] = (juce::uint8) juce::jlimit(0, 255, (int) bezelG);
                    out[2] = (juce::uint8) juce::jlimit(0, 255, (int) bezelR);
                    continue;
                }

                const float sx = (su * 0.5f + 0.5f) * (float) hw - 0.5f;
                const float sy = (sv * 0.5f + 0.5f) * (float) hh - 0.5f;

                Pixel p;
                sampleFlat(flat, hw, hh, sx, sy, p);

                const float dim =
                    1.0f - vignette * juce::jlimit(0.0f, 1.0f, r2 * 0.5f);

                float r = p.r * dim;
                float g = p.g * dim;
                float b = p.b * dim;

                // Soft inner edge of the bezel.
                const float edge = juce::jlimit(
                    0.35f, 1.0f, 0.35f + 0.65f * (cornerRadius - q) / 4.0f);
                r *= edge;
                g *= edge;
                b *= edge;

                if (glowGain > 0.001f && ! glowData.empty())
                {
                    // Nearest is enough: the glow is already blurred.
                    const int gx = juce::jmin(bw - 1,
                                             (int) ((float) x * (float) ds * 0.25f));
                    const int gy = juce::jmin(bh - 1,
                                             (int) ((float) y * (float) ds * 0.25f));
                    const size_t gi =
                        ((size_t) gy * (size_t) bw + (size_t) gx) * 3;

                    b += glowData[gi + 0] * glowGain;
                    g += glowData[gi + 1] * glowGain;
                    r += glowData[gi + 2] * glowGain;
                }

                out[0] = (juce::uint8) juce::jlimit(0, 255, (int) (b + 0.5f));
                out[1] = (juce::uint8) juce::jlimit(0, 255, (int) (g + 0.5f));
                out[2] = (juce::uint8) juce::jlimit(0, 255, (int) (r + 0.5f));
            }
        }

    }

    void drawScanlines(juce::Graphics& g, int w, int h, float scaleFactor)
    {
        const float strength = 0.32f * scan;

        if (strength <= 0.003f)
            return;

        const int period = juce::jmax(2, juce::roundToInt(3.0f * scaleFactor));
        const int thickness =
            juce::jmax(1, juce::roundToInt(1.0f * scaleFactor));

        g.setColour(juce::Colours::black.withAlpha(strength));

        for (int y = period - thickness; y < h; y += period)
            g.fillRect(0, y, w, thickness);
    }

    bool enabled = false;
    float curve = 0.35f;
    float scan = 0.25f;
    float glow = 0.35f;
    float bgR = 27.0f;
    float bgG = 29.0f;
    float bgB = 34.0f;
    float bezelR = 27.0f;
    float bezelG = 29.0f;
    float bezelB = 34.0f;

    juce::Image warp;
    std::vector<juce::uint8> flat;
    std::vector<float> glowData;
};

} // namespace polyui
