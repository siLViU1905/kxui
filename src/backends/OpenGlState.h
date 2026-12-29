#pragma once

#include <array>
#include <utility>

#include "OpenGlFunctions.h"

namespace kxui::details
{
    // Saves the state that the renderer changes and restores it when it goes out of scope.
    class OpenGlState
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(OpenGlState)

        explicit OpenGlState(const OpenGlFunctions& gl);
        ~OpenGlState();

    private:
        GLuint GetName(GLenum name) const;

        const OpenGlFunctions& mGl;

        GLenum                                  mActiveTexture;
        GLuint                                  mTexture;
        GLuint                                  mSampler;
        GLuint                                  mProgram;
        GLuint                                  mVertexArray;
        GLuint                                  mArrayBuffer;
        GLuint                                  mUnpackBuffer;
        std::array<GLint, 4>                    mViewport{};
        std::array<GLint, 4>                    mScissor{};
        std::array<GLint, 2>                    mPolygonMode{};
        std::array<GLboolean, 4>                mColorMask{};
        std::array<GLenum, 4>                   mBlendFunctions;
        std::array<GLenum, 2>                   mBlendEquations;
        std::array<std::pair<GLenum, bool>, 8>  mCapabilities;
        std::array<std::pair<GLenum, GLint>, 5> mUnpack;
    };
}
