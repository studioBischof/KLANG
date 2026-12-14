#pragma once

// GPU (OpenGL) variant of the CRT look used by the editor's MONITOR option.
//
// The editor's whole component tree (page plus overlays) is rendered by JUCE's
// incremental GL component renderer into an off-screen framebuffer, which is
// only repainted in the areas that actually changed. This class installs a
// post-process hook on the context: once per frame the hook runs a single
// full-screen fragment shader that reads that framebuffer texture and writes
// the warped/scanlined result to the window. No snapshots, no per-component
// buffering, no timer.

#include <juce_opengl/juce_opengl.h>

#include <atomic>
#include <memory>

namespace polyui
{

class MonitorEffectGL final : private juce::OpenGLRenderer
{
public:
    explicit MonitorEffectGL(juce::Component& targetIn)
        : target(targetIn)
    {
        context.setRenderer(this);
        context.setComponentPaintingEnabled(true);
        context.setMultisamplingEnabled(false);
        context.setContinuousRepainting(true);

        // Must be installed before attachTo(); it runs on the GL thread.
        context.postProcessComponentRender =
            [this](const juce::OpenGLContext::ComponentRenderPostProcessArgs& args)
            {
                return postProcess(args);
            };

        context.attachTo(target);
    }

    ~MonitorEffectGL() override
    {
        context.postProcessComponentRender = nullptr;
        context.detach();
    }

    // These only touch atomics: safe from any thread, no repaint needed (the
    // context repaints continuously).
    void setEnabled(bool shouldBeEnabled) noexcept
    {
        enabled.store(shouldBeEnabled, std::memory_order_relaxed);
    }

    bool isEnabled() const noexcept
    {
        return enabled.load(std::memory_order_relaxed);
    }

    bool isContextReady() const noexcept
    {
        return contextCreated.load(std::memory_order_relaxed)
               && ! shaderFailed.load(std::memory_order_relaxed);
    }

    void setBackgroundColour(juce::Colour colour) noexcept
    {
        bgR.store((float) colour.getRed() / 255.0f, std::memory_order_relaxed);
        bgG.store((float) colour.getGreen() / 255.0f,
                  std::memory_order_relaxed);
        bgB.store((float) colour.getBlue() / 255.0f, std::memory_order_relaxed);
    }

    void setAmounts(float curveAmount, float scanAmount,
                    float glowAmount) noexcept
    {
        curve.store(juce::jlimit(0.0f, 1.0f, curveAmount),
                    std::memory_order_relaxed);
        scan.store(juce::jlimit(0.0f, 1.0f, scanAmount),
                   std::memory_order_relaxed);
        glow.store(juce::jlimit(0.0f, 1.0f, glowAmount),
                   std::memory_order_relaxed);
    }

private:
    bool postProcess(const juce::OpenGLContext::ComponentRenderPostProcessArgs& args)
    {
        // All of this runs on the GL render thread, which is also where the
        // shader is created and destroyed, so no locking is needed here.
        if (! enabled.load(std::memory_order_relaxed) || shader == nullptr)
            return false;

        const int w = args.targetWidth;
        const int h = args.targetHeight;

        if (args.sourceTextureID == 0 || w <= 0 || h <= 0
            || args.sourceWidth <= 0 || args.sourceHeight <= 0)
            return false;

        sourceTexture = args.sourceTextureID;
        sourceWidth = args.sourceWidth;
        sourceHeight = args.sourceHeight;

        juce::gl::glViewport(0, 0, w, h);

        auto out = juce::createOpenGLGraphicsContext(context, w, h);
        out->clipToRectangle(juce::Rectangle<int>(0, 0, w, h));

        if (! compileChecked)
        {
            compileChecked = true;

            // A broken program would silently draw nothing; report it as "not
            // ready" so the editor falls back to the CPU path.
            if (! shader->checkCompilation(*out).wasOk())
            {
                shaderFailed.store(true, std::memory_order_relaxed);
                return false;
            }
        }

        if (shaderFailed.load(std::memory_order_relaxed))
            return false;

        shader->fillRect(*out, juce::Rectangle<int>(0, 0, w, h));

        return true;
    }

    void newOpenGLContextCreated() override
    {
        compileChecked = false;
        shaderFailed.store(false, std::memory_order_relaxed);

        shader = std::make_unique<juce::OpenGLGraphicsContextCustomShader>(
            shaderCode());

        shader->onShaderActivated = [this](juce::OpenGLShaderProgram& program)
        {
            const auto outW = (float) juce::jmax(1, sourceWidth);
            const auto outH = (float) juce::jmax(1, sourceHeight);

            program.setUniform("tex", 0);
            program.setUniform("resolution", outW, outH);
            program.setUniform("curve",
                               enabled.load(std::memory_order_relaxed)
                                   ? curve.load(std::memory_order_relaxed)
                                   : 0.0f);
            program.setUniform("scan",
                               enabled.load(std::memory_order_relaxed)
                                   ? scan.load(std::memory_order_relaxed)
                                   : 0.0f);
            program.setUniform("glow",
                               enabled.load(std::memory_order_relaxed)
                                   ? glow.load(std::memory_order_relaxed)
                                   : 0.0f);
            program.setUniform("bgColour",
                               bgR.load(std::memory_order_relaxed),
                               bgG.load(std::memory_order_relaxed),
                               bgB.load(std::memory_order_relaxed));

            if (context.extensions.glActiveTexture != nullptr)
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);

            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D, sourceTexture);
        };

        contextCreated.store(true, std::memory_order_relaxed);
    }

    void renderOpenGL() override
    {
        // Everything happens in the post-process hook; nothing to draw first.
    }

    void openGLContextClosing() override
    {
        contextCreated.store(false, std::memory_order_relaxed);
        compileChecked = false;
        shader.reset();
    }

    static juce::String shaderCode()
    {
        return R"(
            uniform sampler2D tex;
            uniform vec2 resolution;
            uniform float curve;
            uniform float scan;
            uniform float glow;
            uniform vec3 bgColour;

            vec3 sampleUi(vec2 uv)
            {
                return texture2D(tex, clamp(uv, vec2(0.0), vec2(1.0))).rgb;
            }

            void main()
            {
                // Use gl_FragCoord instead of the interpolated pixelPos
                // varying: the latter shows a 1px seam along the quad diagonal.
                vec2 uv = vec2(gl_FragCoord.x / resolution.x,
                               1.0 - gl_FragCoord.y / resolution.y);
                vec2 p = uv * 2.0 - 1.0;
                float r2 = dot(p, p);

                vec2 q = p * (1.0 + 0.084 * curve * r2);
                vec2 s = q * 0.5 + 0.5;
                s.y = 1.0 - s.y;

                vec3 base = sampleUi(s);

                if (glow > 0.001)
                {
                    vec2 d = vec2(1.5 + 4.0 * glow) / resolution;
                    vec3 b = vec3(0.0);

                    b += sampleUi(s + vec2(d.x, 0.0));
                    b += sampleUi(s - vec2(d.x, 0.0));
                    b += sampleUi(s + vec2(0.0, d.y));
                    b += sampleUi(s - vec2(0.0, d.y));
                    b += sampleUi(s + vec2(d.x, d.y));
                    b += sampleUi(s + vec2(d.x, -d.y));
                    b += sampleUi(s - vec2(d.x, d.y));
                    b += sampleUi(s - vec2(d.x, -d.y));

                    b += sampleUi(s + vec2(2.0 * d.x, 0.0));
                    b += sampleUi(s - vec2(2.0 * d.x, 0.0));
                    b += sampleUi(s + vec2(0.0, 2.0 * d.y));
                    b += sampleUi(s - vec2(0.0, 2.0 * d.y));

                    vec3 bright = max(b - vec3(0.28), vec3(0.0));
                    base += bright * (0.14 * glow);
                }

                float inside = step(abs(q.x), 1.0) * step(abs(q.y), 1.0);
                float vig = 1.0 - 0.40 * curve * clamp(r2 * 0.5, 0.0, 1.0);
                float line = 1.0 - 0.32 * scan
                                 * step(0.5, fract(gl_FragCoord.y / 3.0));

                vec3 shaded = base * vig * line;

                gl_FragColor = vec4(mix(bgColour, shaded, inside), 1.0);
            }
        )";
    }

    juce::Component& target;
    juce::OpenGLContext context;
    std::unique_ptr<juce::OpenGLGraphicsContextCustomShader> shader;

    // Set from the hook just before fillRect(), read from onShaderActivated
    // (same thread, same call).
    GLuint sourceTexture = 0;
    int sourceWidth = 0;
    int sourceHeight = 0;

    std::atomic<bool> contextCreated { false };
    std::atomic<bool> shaderFailed { false };
    bool compileChecked = false; // GL thread only
    std::atomic<bool> enabled { false };
    std::atomic<float> bgR { 0.1f };
    std::atomic<float> bgG { 0.11f };
    std::atomic<float> bgB { 0.13f };
    std::atomic<float> curve { 0.0f };
    std::atomic<float> scan { 0.45f };
    std::atomic<float> glow { 0.35f };
};

} // namespace polyui
