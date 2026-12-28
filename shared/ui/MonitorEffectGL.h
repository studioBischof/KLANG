#pragma once

// GPU (OpenGL) variant of the CRT look used by the editor's MONITOR option.
//
// The editor's whole component tree (page plus overlays) is rendered by JUCE's
// incremental GL component renderer into an off-screen framebuffer, which is
// only repainted in the areas that actually changed. This class installs a
// post-process hook on the context: once per needed frame the hook runs a
// single full-screen fragment shader that reads that framebuffer texture and
// writes the warped/scanlined result to the window. No snapshots, no
// per-component buffering, no timer.
//
// Rendering is strictly on demand. Continuous repainting made the render thread
// present a frame at every display refresh even when the UI was idle; that
// extra work competed with vblank-synchronised scope updates (the GL render
// thread was usually blocked in swapBuffers when the scope invalidation
// arrived), adding frame-to-frame jitter and latency. Component repaints
// already trigger the render thread; uniform-only animations (film intro,
// dropdown halo) call triggerRepaint() through the setters below.

#include <juce_opengl/juce_opengl.h>

#include <atomic>
#include <memory>
#include <vector>

#include "FilmEffect.h"

namespace polyui
{

class MonitorEffectGL final : private juce::OpenGLRenderer
{
public:
    explicit MonitorEffectGL(juce::Component& targetIn)
        : target(targetIn)
    {
        const auto grainTile = createFilmGrainTile();
        if (grainTile.isValid() && grainTile.getWidth() > 0
            && grainTile.getHeight() > 0)
        {
            const int tw = grainTile.getWidth();
            const int th = grainTile.getHeight();
            grainBytes.resize(256 * 256 * 3);

            for (int y = 0; y < 256; ++y)
            {
                for (int x = 0; x < 256; ++x)
                {
                    const auto c = grainTile.getPixelAt(x % tw, y % th);
                    const size_t idx =
                        ((size_t) y * 256u + (size_t) x) * 3u;
                    grainBytes[idx] = (juce::uint8) c.getRed();
                    grainBytes[idx + 1] = (juce::uint8) c.getGreen();
                    grainBytes[idx + 2] = (juce::uint8) c.getBlue();
                }
            }
        }

        context.setRenderer(this);
        context.setComponentPaintingEnabled(true);
        context.setMultisamplingEnabled(false);
        context.setContinuousRepainting(false);

        // Must be installed before attachTo(); it runs on the GL thread.
        context.postProcessComponentRender =
            [this](const juce::OpenGLContext::ComponentRenderPostProcessArgs& args)
            {
                return postProcess(args);
            };

        context.attachTo(target);
        // Attachment normally invalidates, but an explicit request also covers
        // hosts that attach without a repaint (e.g. hidden-then-shown peer
        // windows) so the first frame is presented promptly.
        context.triggerRepaint();
    }

    ~MonitorEffectGL() override
    {
        context.postProcessComponentRender = nullptr;
        context.detach();
    }

    // These touch atomics from the message thread: safe for the GL thread,
    // and request exactly one frame when a value actually changes.
    void setEnabled(bool shouldBeEnabled) noexcept
    {
        if (enabled.exchange(shouldBeEnabled, std::memory_order_relaxed)
            != shouldBeEnabled)
            context.triggerRepaint();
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

    // True once the GL surface has actually presented an opaque frame
    // (shader compiled + layered window shown). The context-ready flag
    // alone fires long before anything is visible.
    bool hasPresentedFrame() const noexcept
    {
        return context.hasPresentedFirstFrame();
    }

    // Number of successfully shader-processed frames since context
    // creation (incremented on the GL thread per presented frame).
    int getPresentedFrameCount() const noexcept
    {
        return presentedFrames.load(std::memory_order_relaxed);
    }

    // True once any frame was presented through this object. Survives a GL
    // context loss, so the editor can distinguish "never came up" from
    // "worked, then lost the context" and retry instead of giving up.
    bool hasEverPresentedFrame() const noexcept
    {
        return everPresented.load(std::memory_order_relaxed);
    }

    bool hasLostContext() const noexcept
    {
        return everPresented.load(std::memory_order_relaxed)
               && ! contextCreated.load(std::memory_order_relaxed);
    }

    // Message-thread recovery after a context loss (driver reset, host
    // reparenting). Detach/attach gives JUCE a fresh context and renderer
    // callbacks; the next frame recreates shaders and buffers.
    void reconnect()
    {
        context.detach();
        context.attachTo(target);
        context.triggerRepaint();
    }

    void setBackgroundColour(juce::Colour colour) noexcept
    {
        const auto r = (float) colour.getRed() / 255.0f;
        const auto g = (float) colour.getGreen() / 255.0f;
        const auto b = (float) colour.getBlue() / 255.0f;

        if (bgR.load(std::memory_order_relaxed) != r
            || bgG.load(std::memory_order_relaxed) != g
            || bgB.load(std::memory_order_relaxed) != b)
        {
            bgR.store(r, std::memory_order_relaxed);
            bgG.store(g, std::memory_order_relaxed);
            bgB.store(b, std::memory_order_relaxed);
            context.triggerRepaint();
        }
    }

    void setAmounts(float curveAmount, float scanAmount,
                    float glowAmount) noexcept
    {
        const float c = juce::jlimit(0.0f, 1.0f, curveAmount);
        const float s = juce::jlimit(0.0f, 1.0f, scanAmount);
        const float g = juce::jlimit(0.0f, 1.0f, glowAmount);

        if (curve.load(std::memory_order_relaxed) != c
            || scan.load(std::memory_order_relaxed) != s
            || glow.load(std::memory_order_relaxed) != g)
        {
            curve.store(c, std::memory_order_relaxed);
            scan.store(s, std::memory_order_relaxed);
            glow.store(g, std::memory_order_relaxed);
            context.triggerRepaint();
        }
    }

    // Film theme mode: replaces the CRT pipeline with the film bloom + static
    // grain pass (white-ink defaults). Set film=false for the regular CRT.
    void setFilmParameters(bool shouldUseFilm, float grainOpacity,
                           float whiteGlowFactor) noexcept
    {
        const float grain = juce::jlimit(0.0f, 0.25f, grainOpacity);
        const float glow = juce::jlimit(0.0f,
                                        klangtheme::film::glow::whiteMax,
                                        whiteGlowFactor);

        if (filmMode.load(std::memory_order_relaxed) != shouldUseFilm
            || filmGrain.load(std::memory_order_relaxed) != grain
            || filmGlow.load(std::memory_order_relaxed) != glow)
        {
            filmMode.store(shouldUseFilm, std::memory_order_relaxed);
            filmGrain.store(grain, std::memory_order_relaxed);
            filmGlow.store(glow, std::memory_order_relaxed);
            context.triggerRepaint();
        }
    }

    // Size of the UI in design coordinates for the current target (usually
    // 1388 x 748, but wider when the tutorial is docked). Bloom radii and
    // grain tiling are defined in these design pixels, not in raw texture
    // pixels.
    void setFilmDesignSize(float width, float height) noexcept
    {
        const float w = juce::jmax(1.0f, width);
        const float h = juce::jmax(1.0f, height);

        if (filmDesignW.load(std::memory_order_relaxed) != w
            || filmDesignH.load(std::memory_order_relaxed) != h)
        {
            // Store only: a resize/layout pass that changes this already
            // repaints; never trigger a GL frame from inside resized().
            filmDesignW.store(w, std::memory_order_relaxed);
            filmDesignH.store(h, std::memory_order_relaxed);
        }
    }

    // Film opening animation progress (0 = #141517, 1 = full image).
    void setFilmIntro(float progress) noexcept
    {
        const float p = juce::jlimit(0.0f, 1.0f, progress);

        if (filmIntro.load(std::memory_order_relaxed) != p)
        {
            filmIntro.store(p, std::memory_order_relaxed);
            context.triggerRepaint();
        }
    }

    // Dropdown backdrop halo (prototype rules): rect in film design
    // coordinates (1388 x 748), amount 0..1. Pixels outside the rect
    // within 26 design px get blurred + warm-glowed in the shader.
    void setFilmHalo(juce::Rectangle<int> designRect,
                     juce::Rectangle<int> designRect2, float amount) noexcept
    {
        const float x = (float) designRect.getX();
        const float y = (float) designRect.getY();
        const float w = (float) designRect.getWidth();
        const float h = (float) designRect.getHeight();
        const float x2 = (float) designRect2.getX();
        const float y2 = (float) designRect2.getY();
        const float w2 = (float) designRect2.getWidth();
        const float h2 = (float) designRect2.getHeight();
        const float a = juce::jlimit(0.0f, 1.0f, amount);

        if (filmHaloX.load(std::memory_order_relaxed) == x
            && filmHaloY.load(std::memory_order_relaxed) == y
            && filmHaloW.load(std::memory_order_relaxed) == w
            && filmHaloH.load(std::memory_order_relaxed) == h
            && filmHaloX2.load(std::memory_order_relaxed) == x2
            && filmHaloY2.load(std::memory_order_relaxed) == y2
            && filmHaloW2.load(std::memory_order_relaxed) == w2
            && filmHaloH2.load(std::memory_order_relaxed) == h2
            && filmHaloAmount.load(std::memory_order_relaxed) == a)
            return;

        filmHaloX.store(x, std::memory_order_relaxed);
        filmHaloY.store(y, std::memory_order_relaxed);
        filmHaloW.store(w, std::memory_order_relaxed);
        filmHaloH.store(h, std::memory_order_relaxed);
        filmHaloX2.store(x2, std::memory_order_relaxed);
        filmHaloY2.store(y2, std::memory_order_relaxed);
        filmHaloW2.store(w2, std::memory_order_relaxed);
        filmHaloH2.store(h2, std::memory_order_relaxed);
        filmHaloAmount.store(a, std::memory_order_relaxed);
        context.triggerRepaint();
    }

private:
    juce::LowLevelGraphicsContext* ensureFullscreenContext(int w, int h)
    {
        if (fullscreenContext == nullptr
            || fullscreenContextW != w || fullscreenContextH != h)
        {
            fullscreenContext = juce::createOpenGLGraphicsContext(context, w, h);
            fullscreenContextW = w;
            fullscreenContextH = h;
        }

        return fullscreenContext.get();
    }

    bool ensureBloomBuffers(int w, int h)
    {
        const int bw = juce::jmax(1, (w + 1) / 2);
        const int bh = juce::jmax(1, (h + 1) / 2);

        if (bloomA.isValid() && bloomB.isValid()
            && bloomA.getWidth() == bw && bloomA.getHeight() == bh
            && bloomB.getWidth() == bw && bloomB.getHeight() == bh)
            return true;

        unbindBloomTextureUnit();
        bloomA.release();
        bloomB.release();

        if (! bloomA.initialise(context, bw, bh)
            || ! bloomB.initialise(context, bw, bh))
        {
            bloomA.release();
            bloomB.release();
            return false;
        }

        return true;
    }

    void unbindBloomTextureUnit()
    {
        if (context.extensions.glActiveTexture != nullptr)
        {
            context.extensions.glActiveTexture(juce::gl::GL_TEXTURE2);
            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D, 0);
            context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);
        }
    }

    bool drawBloomPass(juce::OpenGLFrameBuffer& target,
                       juce::OpenGLGraphicsContextCustomShader& pass)
    {
        auto ctx = juce::createOpenGLGraphicsContext(context, target);

        if (ctx == nullptr)
            return false;

        const juce::Rectangle<int> area(0, 0, target.getWidth(),
                                        target.getHeight());
        ctx->clipToRectangle(area);
        pass.fillRect(*ctx, area);
        return true;
    }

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

        if (! compileChecked)
        {
            compileChecked = true;

            // A broken program would silently draw nothing; report it as "not
            // ready" so the editor falls back to the CPU path.
            auto probe = juce::createOpenGLGraphicsContext(context, 2, 2);
            const bool ok = probe != nullptr
                            && shader != nullptr && brightShader != nullptr
                            && blurShader != nullptr
                            && shader->checkCompilation(*probe).wasOk()
                            && brightShader->checkCompilation(*probe).wasOk()
                            && blurShader->checkCompilation(*probe).wasOk();

            if (! ok)
            {
                shaderFailed.store(true, std::memory_order_relaxed);
                return false;
            }
        }

        if (shaderFailed.load(std::memory_order_relaxed))
            return false;

        // Film glow is a real two-pass bloom: bright pass into a half-res
        // buffer, separable box/Gaussian blur H then V, then the final
        // composite samples that blurred texture instead of 24 full-res taps.
        // Capture the atomics once on the GL thread so needBloom and the
        // uniform values can never disagree inside one presented frame.
        filmModeForPass = filmMode.load(std::memory_order_relaxed) > 0.5f;
        filmGlowForPass = filmGlow.load(std::memory_order_relaxed);
        passHaloX = filmHaloX.load(std::memory_order_relaxed);
        passHaloY = filmHaloY.load(std::memory_order_relaxed);
        passHaloW = filmHaloW.load(std::memory_order_relaxed);
        passHaloH = filmHaloH.load(std::memory_order_relaxed);
        passHaloX2 = filmHaloX2.load(std::memory_order_relaxed);
        passHaloY2 = filmHaloY2.load(std::memory_order_relaxed);
        passHaloW2 = filmHaloW2.load(std::memory_order_relaxed);
        passHaloH2 = filmHaloH2.load(std::memory_order_relaxed);
        passHaloAmount = filmHaloAmount.load(std::memory_order_relaxed);
        const bool needBloom = filmModeForPass && filmGlowForPass > 0.001f;

        bloomTextureForFinal = 0;

        if (needBloom)
        {
            if (! ensureBloomBuffers(w, h))
            {
                shaderFailed.store(true, std::memory_order_relaxed);
                return false;
            }

            const int bw = bloomA.getWidth();
            const int bh = bloomA.getHeight();

            // Unbind last frame's bloom texture from unit 2 before rendering
            // into bloomA again (avoids any feedback/stale-sampler state).
            unbindBloomTextureUnit();

            // 1. Bright pass: source UI -> bloomA (half res, 2x2 threshold).
            if (! drawBloomPass(bloomA, *brightShader))
                return false;

            // 2. Horizontal separable blur: bloomA -> bloomB.
            blurStepX = 1.0f / (float) juce::jmax(1, bw);
            blurStepY = 0.0f;
            passInputTexture = bloomA.getTextureID();

            if (! drawBloomPass(bloomB, *blurShader))
                return false;

            // 3. Vertical separable blur: bloomB -> bloomA.
            blurStepX = 0.0f;
            blurStepY = 1.0f / (float) juce::jmax(1, bh);
            passInputTexture = bloomB.getTextureID();

            if (! drawBloomPass(bloomA, *blurShader))
                return false;

            bloomTextureForFinal = bloomA.getTextureID();
        }

        juce::gl::glViewport(0, 0, w, h);

        // Cached per size: a wrapper is only recreated when the target size
        // changes (and released on context close), avoiding a fresh GL state
        // object on every presented frame while staying resize-safe.
        auto* out = ensureFullscreenContext(w, h);

        if (out == nullptr)
            return false;

        const auto fullArea = juce::Rectangle<int>(0, 0, w, h);
        out->clipToRectangle(fullArea);
        shader->fillRect(*out, fullArea);

        // Dropdown halo in its own bounded pass: only the union of the
        // 26-design-px halo bands around the two open rects is rasterised,
        // instead of evaluating both rect SDFs and nine taps on every pixel.
        if (filmModeForPass && passHaloAmount > 0.001f && haloShaderOk
            && haloShader != nullptr)
        {
            const float designW = juce::jmax(
                1.0f, filmDesignW.load(std::memory_order_relaxed));
            const float designH = juce::jmax(
                1.0f, filmDesignH.load(std::memory_order_relaxed));
            const float sx = (float) w / designW;
            const float sy = (float) h / designH;
            constexpr float margin = 26.0f;
            bool hasRect = false;
            float minX = 0.0f, minY = 0.0f, maxX = 0.0f, maxY = 0.0f;

            const auto addHaloRect = [&](float rx, float ry, float rw,
                                         float rh)
            {
                if (rw < 0.5f || rh < 0.5f)
                    return;

                if (! hasRect)
                {
                    minX = rx - margin;
                    minY = ry - margin;
                    maxX = rx + rw + margin;
                    maxY = ry + rh + margin;
                    hasRect = true;
                }
                else
                {
                    minX = juce::jmin(minX, rx - margin);
                    minY = juce::jmin(minY, ry - margin);
                    maxX = juce::jmax(maxX, rx + rw + margin);
                    maxY = juce::jmax(maxY, ry + rh + margin);
                }
            };

            addHaloRect(passHaloX, passHaloY, passHaloW, passHaloH);
            addHaloRect(passHaloX2, passHaloY2, passHaloW2, passHaloH2);

            if (hasRect)
            {
                const int bx0 = juce::jlimit(
                    0, w, (int) std::floor(minX * sx));
                const int by0 = juce::jlimit(
                    0, h, (int) std::floor(minY * sy));
                const int bx1 = juce::jlimit(
                    0, w, (int) std::ceil(maxX * sx));
                const int by1 = juce::jlimit(
                    0, h, (int) std::ceil(maxY * sy));

                if (bx1 > bx0 && by1 > by0)
                {
                    const juce::Rectangle<int> haloBounds(
                        bx0, by0, bx1 - bx0, by1 - by0);
                    out->clipToRectangle(haloBounds);
                    juce::gl::glEnable(juce::gl::GL_BLEND);
                    juce::gl::glBlendFunc(juce::gl::GL_ONE,
                                          juce::gl::GL_ONE_MINUS_SRC_ALPHA);
                    haloShader->fillRect(*out, haloBounds);
                    juce::gl::glDisable(juce::gl::GL_BLEND);
                    out->clipToRectangle(fullArea);
                }
            }
        }

        presentedFrames.fetch_add(1, std::memory_order_relaxed);
        everPresented.store(true, std::memory_order_relaxed);

        return true;
    }

    void newOpenGLContextCreated() override
    {
        compileChecked = false;
        shaderFailed.store(false, std::memory_order_relaxed);

        if (! grainBytes.empty())
        {
            juce::gl::glGenTextures(1, &grainTexture);
            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D, grainTexture);
            juce::gl::glTexParameteri(juce::gl::GL_TEXTURE_2D,
                                      juce::gl::GL_TEXTURE_MIN_FILTER,
                                      juce::gl::GL_NEAREST);
            juce::gl::glTexParameteri(juce::gl::GL_TEXTURE_2D,
                                      juce::gl::GL_TEXTURE_MAG_FILTER,
                                      juce::gl::GL_NEAREST);
            juce::gl::glTexParameteri(juce::gl::GL_TEXTURE_2D,
                                      juce::gl::GL_TEXTURE_WRAP_S,
                                      juce::gl::GL_REPEAT);
            juce::gl::glTexParameteri(juce::gl::GL_TEXTURE_2D,
                                      juce::gl::GL_TEXTURE_WRAP_T,
                                      juce::gl::GL_REPEAT);
            juce::gl::glTexImage2D(juce::gl::GL_TEXTURE_2D, 0,
                                   juce::gl::GL_RGB, 256, 256, 0,
                                   juce::gl::GL_RGB, juce::gl::GL_UNSIGNED_BYTE,
                                   grainBytes.data());
        }

        shader = std::make_unique<juce::OpenGLGraphicsContextCustomShader>(
            shaderCode());
        brightShader = std::make_unique<juce::OpenGLGraphicsContextCustomShader>(
            brightPassShaderCode());
        blurShader = std::make_unique<juce::OpenGLGraphicsContextCustomShader>(
            blurPassShaderCode());
        haloShader = std::make_unique<juce::OpenGLGraphicsContextCustomShader>(
            haloShaderCode());
        haloShaderOk = false;

        haloShader->onShaderActivated =
            [this](juce::OpenGLShaderProgram& program)
        {
            program.setUniform("tex", 0);
            program.setUniform("resolution",
                               (float) juce::jmax(1, sourceWidth),
                               (float) juce::jmax(1, sourceHeight));
            program.setUniform(
                "designSize",
                filmDesignW.load(std::memory_order_relaxed),
                filmDesignH.load(std::memory_order_relaxed));
            program.setUniform("filmHaloRect", passHaloX, passHaloY,
                               passHaloW, passHaloH);
            program.setUniform("filmHaloRect2", passHaloX2, passHaloY2,
                               passHaloW2, passHaloH2);
            program.setUniform("filmHaloAmount", passHaloAmount);

            if (context.extensions.glActiveTexture != nullptr)
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);

            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D, sourceTexture);
        };

        brightShader->onShaderActivated =
            [this](juce::OpenGLShaderProgram& program)
        {
            program.setUniform("tex", 0);
            program.setUniform(
                "resolution",
                (float) juce::jmax(1, bloomA.getWidth()),
                (float) juce::jmax(1, bloomA.getHeight()));
            program.setUniform(
                "sourceTexel",
                1.0f / (float) juce::jmax(1, sourceWidth),
                1.0f / (float) juce::jmax(1, sourceHeight));

            if (context.extensions.glActiveTexture != nullptr)
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);

            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D, sourceTexture);
        };

        blurShader->onShaderActivated =
            [this](juce::OpenGLShaderProgram& program)
        {
            program.setUniform("tex", 0);
            program.setUniform(
                "resolution",
                (float) juce::jmax(1, bloomA.getWidth()),
                (float) juce::jmax(1, bloomA.getHeight()));
            program.setUniform("stepTexel", blurStepX, blurStepY);

            if (context.extensions.glActiveTexture != nullptr)
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);

            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D, passInputTexture);
        };

        // Pre-compile/link all programs now (context is active on this
        // thread) so the first presented frame does not pay the compile
        // latency in postProcess. A broken shader reports "not ready" so
        // the editor falls back to the CPU path.
        {
            auto out = juce::createOpenGLGraphicsContext(context, 2, 2);

            if (out != nullptr)
            {
                compileChecked = true;

                if (! shader->checkCompilation(*out).wasOk()
                    || ! brightShader->checkCompilation(*out).wasOk()
                    || ! blurShader->checkCompilation(*out).wasOk())
                    shaderFailed.store(true, std::memory_order_relaxed);

                // The halo is optional: if it fails to compile the main film
                // pass still runs without it.
                haloShaderOk = haloShader->checkCompilation(*out).wasOk();
            }
        }

        shader->onShaderActivated = [this](juce::OpenGLShaderProgram& program)
        {
            const auto outW = (float) juce::jmax(1, sourceWidth);
            const auto outH = (float) juce::jmax(1, sourceHeight);

            program.setUniform("tex", 0);
            program.setUniform("grainTex", 1);
            program.setUniform("bloomTex", 2);
            program.setUniform("resolution", outW, outH);
            program.setUniform("designSize",
                               filmDesignW.load(std::memory_order_relaxed),
                               filmDesignH.load(std::memory_order_relaxed));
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
            program.setUniform("filmMode", filmModeForPass ? 1.0f : 0.0f);
            program.setUniform("filmGrain",
                               filmGrain.load(std::memory_order_relaxed));
            program.setUniform("filmGlow", filmGlowForPass);
            program.setUniform("filmIntro",
                               filmIntro.load(std::memory_order_relaxed));

            if (context.extensions.glActiveTexture != nullptr)
            {
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE2);
                juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D,
                                        bloomTextureForFinal);
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE1);
                juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D,
                                        grainTexture);
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);
            }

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
        haloShaderOk = false;
        bloomTextureForFinal = 0;
        passInputTexture = 0;

        fullscreenContext.reset();
        fullscreenContextW = 0;
        fullscreenContextH = 0;

        unbindBloomTextureUnit();
        bloomA.release();
        bloomB.release();

        if (grainTexture != 0)
        {
            juce::gl::glDeleteTextures(1, &grainTexture);
            grainTexture = 0;
        }

        haloShader.reset();
        brightShader.reset();
        blurShader.reset();
        shader.reset();
    }

    static juce::String brightPassShaderCode()
    {
        return R"(
            uniform sampler2D tex;
            uniform vec2 resolution;
            uniform vec2 sourceTexel;

            float luma(vec3 c)
            {
                return dot(c, vec3(0.299, 0.587, 0.114));
            }

            vec3 brightSample(vec2 uv)
            {
                vec3 c = texture2D(tex, clamp(uv, vec2(0.0), vec2(1.0))).rgb;
                float l = luma(c);
                float t = clamp((l - 0.55) / 0.35, 0.0, 1.0);
                return c * t;
            }

            void main()
            {
                vec2 uv = gl_FragCoord.xy / resolution;
                // 2x2 source coverage of one half-res bloom texel, with the
                // same per-sample contrast threshold as the reference glow.
                vec3 sum = brightSample(uv + vec2(-0.5, -0.5) * sourceTexel);
                sum += brightSample(uv + vec2( 0.5, -0.5) * sourceTexel);
                sum += brightSample(uv + vec2(-0.5,  0.5) * sourceTexel);
                sum += brightSample(uv + vec2( 0.5,  0.5) * sourceTexel);
                gl_FragColor = vec4(sum * 0.25, 1.0);
            }
        )";
    }

    static juce::String blurPassShaderCode()
    {
        return R"(
            uniform sampler2D tex;
            uniform vec2 resolution;
            uniform vec2 stepTexel;

            vec3 sampleAt(vec2 uv)
            {
                return texture2D(tex, clamp(uv, vec2(0.0), vec2(1.0))).rgb;
            }

            void main()
            {
                vec2 uv = gl_FragCoord.xy / resolution;
                // 9-tap separable Gaussian-like kernel at half resolution;
                // support of 4 bloom texels = 8 design px on the 1388 canvas.
                vec3 c = sampleAt(uv) * 0.224;
                c += (sampleAt(uv + stepTexel)
                      + sampleAt(uv - stepTexel)) * 0.192;
                c += (sampleAt(uv + 2.0 * stepTexel)
                      + sampleAt(uv - 2.0 * stepTexel)) * 0.121;
                c += (sampleAt(uv + 3.0 * stepTexel)
                      + sampleAt(uv - 3.0 * stepTexel)) * 0.056;
                c += (sampleAt(uv + 4.0 * stepTexel)
                      + sampleAt(uv - 4.0 * stepTexel)) * 0.019;
                gl_FragColor = vec4(c, 1.0);
            }
        )";
    }

    static juce::String haloShaderCode()
    {
        return R"(
            uniform sampler2D tex;
            uniform vec2 resolution;
            uniform vec2 designSize;
            uniform vec4 filmHaloRect;
            uniform vec4 filmHaloRect2;
            uniform float filmHaloAmount;

            void main()
            {
                vec2 fuv = vec2(gl_FragCoord.x / resolution.x,
                                gl_FragCoord.y / resolution.y);
                vec2 dp = vec2(fuv.x * designSize.x,
                               (1.0 - fuv.y) * designSize.y);
                float haloDist = 1e9;

                for (int ri = 0; ri < 2; ++ri)
                {
                    vec4 hr = ri == 0 ? filmHaloRect : filmHaloRect2;
                    if (hr.z < 0.5) continue;
                    bool insideR = dp.x >= hr.x && dp.x < hr.x + hr.z
                                   && dp.y >= hr.y && dp.y < hr.y + hr.w;
                    if (insideR) { haloDist = -1.0; break; }
                    float dxr = max(max(hr.x - dp.x, dp.x - (hr.x + hr.z)), 0.0);
                    float dyr = max(max(hr.y - dp.y, dp.y - (hr.y + hr.w)), 0.0);
                    haloDist = min(haloDist, length(vec2(dxr, dyr)));
                }

                if (haloDist < 0.0 || haloDist >= 26.0)
                {
                    gl_FragColor = vec4(0.0);
                    return;
                }

                float wgt = 1.0 - haloDist / 26.0;
                wgt = wgt * wgt * (3.0 - 2.0 * wgt) * filmHaloAmount;
                vec2 rad = vec2(4.0) / designSize;
                vec2 drad = vec2(2.83) / designSize;
                vec3 c0 = texture2D(tex, fuv).rgb;
                vec3 r1 = texture2D(tex, fuv + vec2( rad.x, 0.0)).rgb;
                vec3 r2 = texture2D(tex, fuv + vec2(-rad.x, 0.0)).rgb;
                vec3 r3 = texture2D(tex, fuv + vec2(0.0,  rad.y)).rgb;
                vec3 r4 = texture2D(tex, fuv + vec2(0.0, -rad.y)).rgb;
                vec3 r5 = texture2D(tex, fuv + drad).rgb;
                vec3 r6 = texture2D(tex, fuv + vec2(-drad.x,  drad.y)).rgb;
                vec3 r7 = texture2D(tex, fuv + vec2( drad.x, -drad.y)).rgb;
                vec3 r8 = texture2D(tex, fuv - drad).rgb;
                vec3 blurred = (c0 * 4.0 + (r1 + r2 + r3 + r4) * 2.0
                                + r5 + r6 + r7 + r8) / 16.0;

                // Premultiplied-alpha form of the original two mixes:
                // mix(base, blurred, wgt*0.45) then mix(..., warm, wgt*0.12).
                float a = wgt * 0.45;
                float b = wgt * 0.12;
                float alpha = a * (1.0 - b) + b;
                vec3 rgb = blurred * (a * (1.0 - b))
                           + vec3(1.0, 0.957, 0.894) * b;
                gl_FragColor = vec4(rgb, alpha);
            }
        )";
    }

    static juce::String shaderCode()
    {
        return R"(
            uniform sampler2D tex;
            uniform sampler2D grainTex;
            uniform sampler2D bloomTex;
            uniform vec2 resolution;
            uniform vec2 designSize;
            uniform float curve;
            uniform float scan;
            uniform float glow;
            uniform vec3 bgColour;
            uniform float filmMode;
            uniform float filmGrain;
            uniform float filmGlow;
            uniform float filmIntro;

            float luma(vec3 c)
            {
                return dot(c, vec3(0.299, 0.587, 0.114));
            }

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

                if (filmMode > 0.5)
                {
                    vec2 fuv = vec2(gl_FragCoord.x / resolution.x,
                                    gl_FragCoord.y / resolution.y);
                    vec3 base = texture2D(tex, fuv).rgb;

                    if (filmGlow > 0.001)
                    {
                        vec3 glowRgb = texture2D(bloomTex, fuv).rgb;
                        float gl = luma(glowRgb);
                        if (gl > 0.0001)
                            glowRgb *= pow(gl, 0.55) / gl;
                        base = clamp(base + glowRgb * (filmGlow * 0.38), 0.0, 1.0);
                    }

                    if (filmGrain > 0.0001)
                    {
                        vec2 gcoord = fuv * designSize / 256.0;
                        float n = texture2D(grainTex, gcoord).r * 2.0 - 1.0;
                        float cap = 1.0 - filmGrain;
                        base = min(base, vec3(cap));
                        base += vec3(n * filmGrain);
                    }

                    vec3 finalFilm = clamp(base, 0.0, 1.0);
                    vec3 filmBg = vec3(20.0 / 255.0, 21.0 / 255.0,
                                       23.0 / 255.0);
                    gl_FragColor = vec4(
                        mix(filmBg, finalFilm, filmIntro), 1.0);
                    return;
                }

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
    std::unique_ptr<juce::OpenGLGraphicsContextCustomShader> brightShader;
    std::unique_ptr<juce::OpenGLGraphicsContextCustomShader> blurShader;
    std::unique_ptr<juce::OpenGLGraphicsContextCustomShader> haloShader;
    bool haloShaderOk = false; // GL thread only
    std::unique_ptr<juce::LowLevelGraphicsContext> fullscreenContext;
    int fullscreenContextW = 0;
    int fullscreenContextH = 0;
    juce::OpenGLFrameBuffer bloomA;
    juce::OpenGLFrameBuffer bloomB;
    std::vector<juce::uint8> grainBytes;

    // Set from the hook just before fillRect(), read from onShaderActivated
    // (same thread, same call).
    GLuint sourceTexture = 0;
    GLuint grainTexture = 0;
    GLuint passInputTexture = 0;
    GLuint bloomTextureForFinal = 0;
    bool filmModeForPass = false;
    float filmGlowForPass = 0.0f;
    float blurStepX = 0.0f;
    float blurStepY = 0.0f;
    int sourceWidth = 0;
    int sourceHeight = 0;

    std::atomic<bool> contextCreated { false };
    std::atomic<bool> everPresented { false };
    std::atomic<bool> shaderFailed { false };
    // Snapshot of the halo state captured once per GL frame, used by the
    // halo shader activation (GL thread only).
    float passHaloX = 0.0f, passHaloY = 0.0f, passHaloW = 0.0f, passHaloH = 0.0f;
    float passHaloX2 = 0.0f, passHaloY2 = 0.0f, passHaloW2 = 0.0f,
          passHaloH2 = 0.0f;
    float passHaloAmount = 0.0f;
    bool compileChecked = false; // GL thread only
    std::atomic<bool> enabled { false };
    std::atomic<float> bgR { 0.1f };
    std::atomic<float> bgG { 0.11f };
    std::atomic<float> bgB { 0.13f };
    std::atomic<float> curve { 0.0f };
    std::atomic<float> scan { 0.45f };
    std::atomic<float> glow { 0.35f };
    std::atomic<bool> filmMode { false };
    std::atomic<float> filmGrain { klangtheme::film::grain::opacity };
    std::atomic<float> filmGlow {
        klangtheme::film::glow::defaultWhiteFactor };
    std::atomic<float> filmIntro { 1.0f };
    std::atomic<float> filmDesignW { 1388.0f };
    std::atomic<float> filmDesignH { 748.0f };
    std::atomic<int> presentedFrames { 0 };
    std::atomic<float> filmHaloX { 0.0f };
    std::atomic<float> filmHaloY { 0.0f };
    std::atomic<float> filmHaloW { 0.0f };
    std::atomic<float> filmHaloH { 0.0f };
    std::atomic<float> filmHaloAmount { 0.0f };
    std::atomic<float> filmHaloX2 { 0.0f };
    std::atomic<float> filmHaloY2 { 0.0f };
    std::atomic<float> filmHaloW2 { 0.0f };
    std::atomic<float> filmHaloH2 { 0.0f };
};

} // namespace polyui
