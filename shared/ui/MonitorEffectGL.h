#pragma once

// GPU (OpenGL) variant of the CRT look, used by the KLANG_CRT test build.
//
// The OpenGL context is attached to the editor itself and component painting is
// disabled: renderOpenGL() draws the whole component tree into an FBO, then a
// fragment shader draws it back with barrel warp, vignette and scanlines.
//
// The shader gets the UI from the FBO texture, so there is no extra CPU
// snapshot and no z-order conflict with the software-painted components.

#include <juce_opengl/juce_opengl.h>

namespace polyui
{

class MonitorEffectGL final : private juce::OpenGLRenderer
{
public:
    explicit MonitorEffectGL(juce::Component& targetIn)
        : target(targetIn)
    {
        context.setRenderer(this);
        context.setComponentPaintingEnabled(false);
        context.attachTo(target);
    }

    ~MonitorEffectGL() override
    {
        context.detach();
    }

    void setEnabled(bool shouldBeEnabled)
    {
        enabled = shouldBeEnabled;
        context.triggerRepaint();
    }

    bool isEnabled() const noexcept
    {
        return enabled;
    }

    void setAmounts(float curveAmount, float scanAmount, float glowAmount)
    {
        curve = juce::jlimit(0.0f, 1.0f, curveAmount);
        scan = juce::jlimit(0.0f, 1.0f, scanAmount);
        glow = juce::jlimit(0.0f, 1.0f, glowAmount);
        context.triggerRepaint();
    }

private:
    void newOpenGLContextCreated() override
    {
        shader = std::make_unique<juce::OpenGLGraphicsContextCustomShader>(
            shaderCode());

        shader->onShaderActivated = [this](juce::OpenGLShaderProgram& program)
        {
            program.setUniform("tex", 0);
            program.setUniform("resolution", (float) texWidth, (float) texHeight);
            program.setUniform("curve", enabled ? curve : 0.0f);
            program.setUniform("scan", enabled ? scan : 0.0f);

            if (context.extensions.glActiveTexture != nullptr)
                context.extensions.glActiveTexture(juce::gl::GL_TEXTURE0);

            juce::gl::glBindTexture(juce::gl::GL_TEXTURE_2D,
                                    frameBuffer->getTextureID());
        };

        frameBuffer = std::make_unique<juce::OpenGLFrameBuffer>();
    }

    void renderOpenGL() override
    {
        const int w = target.getWidth();
        const int h = target.getHeight();

        if (w <= 0 || h <= 0 || frameBuffer == nullptr || shader == nullptr)
            return;

        const auto scale = juce::jmax(1.0f, (float) target.getDesktopScaleFactor());
        texWidth = juce::jmax(1, juce::roundToInt((float) w * scale));
        texHeight = juce::jmax(1, juce::roundToInt((float) h * scale));

        if (! frameBuffer->initialise(context, texWidth, texHeight))
            return;

        {
            auto frameContext =
                juce::createOpenGLGraphicsContext(context, *frameBuffer);
            juce::Graphics g(*frameContext);
            g.addTransform(juce::AffineTransform::scale(scale));
            target.paintEntireComponent(g, true);
        }

        auto out =
            juce::createOpenGLGraphicsContext(context, texWidth, texHeight);
        out->clipToRectangle(juce::Rectangle<int>(0, 0, texWidth, texHeight));
        shader->fillRect(*out,
                         juce::Rectangle<int>(0, 0, texWidth, texHeight));
    }

    void openGLContextClosing() override
    {
        shader.reset();
        frameBuffer.reset();
    }

    static juce::String shaderCode()
    {
        return R"(
            uniform sampler2D tex;
            uniform vec2 resolution;
            uniform float curve;
            uniform float scan;

            void main()
            {
                vec2 uv = pixelPos / resolution;
                vec2 p = uv * 2.0 - 1.0;
                float r2 = dot(p, p);

                vec2 q = p * (1.0 + 0.084 * curve * r2);
                vec2 s = q * 0.5 + 0.5;

                vec4 c = texture2D(tex, vec2(s.x, 1.0 - s.y));

                float inside = step(abs(q.x), 1.0) * step(abs(q.y), 1.0);
                float vig = 1.0 - 0.75 * curve * clamp(r2 * 0.5, 0.0, 1.0);
                float line = 1.0 - 0.32 * scan
                                 * step(0.5, fract(pixelPos.y / 3.0));

                gl_FragColor = vec4(c.rgb * vig * line * inside, 1.0);
            }
        )";
    }

    juce::Component& target;
    juce::OpenGLContext context;

    std::unique_ptr<juce::OpenGLFrameBuffer> frameBuffer;
    std::unique_ptr<juce::OpenGLGraphicsContextCustomShader> shader;

    int texWidth = 1;
    int texHeight = 1;
    bool enabled = false;
    float curve = 0.35f;
    float scan = 0.45f;
    float glow = 0.35f;
};

} // namespace polyui
