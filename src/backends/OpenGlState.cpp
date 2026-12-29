#include "OpenGlState.h"

namespace kxui::details
{
    OpenGlState::OpenGlState(const OpenGlFunctions& gl)
        : mGl(gl),
          mActiveTexture(GetName(kGlActiveTexture)),
          mProgram(GetName(kGlCurrentProgram)),
          mVertexArray(GetName(kGlVertexArrayBinding)),
          mArrayBuffer(GetName(kGlArrayBufferBinding)),
          mUnpackBuffer(GetName(kGlPixelUnpackBufferBinding)),
          mBlendFunctions{
              GetName(kGlBlendSrcRgb), GetName(kGlBlendDstRgb), GetName(kGlBlendSrcAlpha), GetName(kGlBlendDstAlpha)
          },
          mBlendEquations{GetName(kGlBlendEquationRgb), GetName(kGlBlendEquationAlpha)}
    {
        // The renderer only uses the first texture unit.
        mGl.activeTexture(kGlTexture0);
        mTexture = GetName(kGlTextureBinding2d);
        mSampler = GetName(kGlSamplerBinding);

        mGl.getIntegerv(kGlViewport, mViewport.data());
        mGl.getIntegerv(kGlScissorBox, mScissor.data());
        mGl.getIntegerv(kGlPolygonMode, mPolygonMode.data());
        mGl.getBooleanv(kGlColorWriteMask, mColorMask.data());

        constexpr std::array capabilities{
            kGlBlend, kGlCullFace, kGlDepthTest, kGlStencilTest, kGlScissorTest, kGlFramebufferSrgb, kGlPrimitiveRestart,
            kGlRasterizerDiscard
        };
        for (size_t i{}; i < capabilities.size(); ++i)
            mCapabilities[i] = {capabilities[i], mGl.isEnabled(capabilities[i]) != 0};

        constexpr std::array unpack{
            kGlUnpackAlignment, kGlUnpackRowLength, kGlUnpackSkipRows, kGlUnpackSkipPixels, kGlUnpackSwapBytes
        };
        for (size_t i{}; i < unpack.size(); ++i)
        {
            mUnpack[i].first = unpack[i];
            mGl.getIntegerv(unpack[i], &mUnpack[i].second);
        }
    }

    OpenGlState::~OpenGlState()
    {
        for (const auto& [name, value] : mUnpack)
            mGl.pixelStorei(name, value);
        for (const auto& [name, enabled] : mCapabilities)
            enabled ? mGl.enable(name) : mGl.disable(name);

        mGl.blendEquationSeparate(mBlendEquations[0], mBlendEquations[1]);
        mGl.blendFuncSeparate(mBlendFunctions[0], mBlendFunctions[1], mBlendFunctions[2], mBlendFunctions[3]);
        mGl.colorMask(mColorMask[0], mColorMask[1], mColorMask[2], mColorMask[3]);
        mGl.polygonMode(kGlFrontAndBack, static_cast<GLenum>(mPolygonMode[0]));
        mGl.scissor(mScissor[0], mScissor[1], mScissor[2], mScissor[3]);
        mGl.viewport(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);

        mGl.bindBuffer(kGlPixelUnpackBuffer, mUnpackBuffer);
        mGl.bindVertexArray(mVertexArray);
        mGl.bindBuffer(kGlArrayBuffer, mArrayBuffer);
        mGl.useProgram(mProgram);
        mGl.bindTexture(kGlTexture2d, mTexture);
        mGl.bindSampler(0, mSampler);
        mGl.activeTexture(mActiveTexture);
    }

    GLuint OpenGlState::GetName(GLenum name) const
    {
        GLint value{};
        mGl.getIntegerv(name, &value);
        return static_cast<GLuint>(value);
    }
}
