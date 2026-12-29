#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "kxui/backends/OpenGlRenderer.h"

#ifdef _WIN32
#define KXUI_GL_CALL __stdcall
#else
#define KXUI_GL_CALL
#endif

namespace kxui::details
{
    using GLenum = uint32_t;
    using GLuint = uint32_t;
    using GLint = int32_t;
    using GLsizei = int32_t;
    using GLboolean = uint8_t;
    using GLbitfield = uint32_t;

    constexpr GLenum kGlTriangles{0x0004};
    constexpr GLenum kGlSrcAlpha{0x0302};
    constexpr GLenum kGlOneMinusSrcAlpha{0x0303};
    constexpr GLenum kGlOne{1};
    constexpr GLenum kGlFuncAdd{0x8006};
    constexpr GLenum kGlFrontAndBack{0x0408};
    constexpr GLenum kGlPolygonMode{0x0B40};
    constexpr GLenum kGlFill{0x1B02};
    constexpr GLenum kGlCullFace{0x0B44};
    constexpr GLenum kGlDepthTest{0x0B71};
    constexpr GLenum kGlStencilTest{0x0B90};
    constexpr GLenum kGlViewport{0x0BA2};
    constexpr GLenum kGlBlend{0x0BE2};
    constexpr GLenum kGlScissorBox{0x0C10};
    constexpr GLenum kGlScissorTest{0x0C11};
    constexpr GLenum kGlColorWriteMask{0x0C23};
    constexpr GLenum kGlUnpackSwapBytes{0x0CF0};
    constexpr GLenum kGlUnpackRowLength{0x0CF2};
    constexpr GLenum kGlUnpackSkipRows{0x0CF3};
    constexpr GLenum kGlUnpackSkipPixels{0x0CF4};
    constexpr GLenum kGlUnpackAlignment{0x0CF5};
    constexpr GLenum kGlTexture2d{0x0DE1};
    constexpr GLenum kGlUnsignedByte{0x1401};
    constexpr GLenum kGlUnsignedInt{0x1405};
    constexpr GLenum kGlFloat{0x1406};
    constexpr GLenum kGlRed{0x1903};
    constexpr GLenum kGlRgba{0x1908};
    constexpr GLenum kGlRgba8{0x8058};
    constexpr GLenum kGlR8{0x8229};
    constexpr GLenum kGlLinear{0x2601};
    constexpr GLenum kGlTextureMagFilter{0x2800};
    constexpr GLenum kGlTextureMinFilter{0x2801};
    constexpr GLenum kGlTextureWrapS{0x2802};
    constexpr GLenum kGlTextureWrapT{0x2803};
    constexpr GLenum kGlTextureMaxLevel{0x813D};
    constexpr GLenum kGlTextureSwizzleRgba{0x8E46};
    constexpr GLenum kGlClampToEdge{0x812F};
    constexpr GLenum kGlTextureBinding2d{0x8069};
    constexpr GLenum kGlBlendDstRgb{0x80C8};
    constexpr GLenum kGlBlendSrcRgb{0x80C9};
    constexpr GLenum kGlBlendDstAlpha{0x80CA};
    constexpr GLenum kGlBlendSrcAlpha{0x80CB};
    constexpr GLenum kGlBlendEquationRgb{0x8009};
    constexpr GLenum kGlBlendEquationAlpha{0x883D};
    constexpr GLenum kGlMajorVersion{0x821B};
    constexpr GLenum kGlMinorVersion{0x821C};
    constexpr GLenum kGlTexture0{0x84C0};
    constexpr GLenum kGlActiveTexture{0x84E0};
    constexpr GLenum kGlVertexArrayBinding{0x85B5};
    constexpr GLenum kGlArrayBuffer{0x8892};
    constexpr GLenum kGlElementArrayBuffer{0x8893};
    constexpr GLenum kGlArrayBufferBinding{0x8894};
    constexpr GLenum kGlPixelUnpackBuffer{0x88EC};
    constexpr GLenum kGlPixelUnpackBufferBinding{0x88EF};
    constexpr GLenum kGlStreamDraw{0x88E0};
    constexpr GLenum kGlFragmentShader{0x8B30};
    constexpr GLenum kGlVertexShader{0x8B31};
    constexpr GLenum kGlCompileStatus{0x8B81};
    constexpr GLenum kGlLinkStatus{0x8B82};
    constexpr GLenum kGlCurrentProgram{0x8B8D};
    constexpr GLenum kGlSamplerBinding{0x8919};
    constexpr GLenum kGlFramebufferSrgb{0x8DB9};
    constexpr GLenum kGlDrawFramebuffer{0x8CA9};
    constexpr GLenum kGlPrimitiveRestart{0x8F9D};
    constexpr GLenum kGlRasterizerDiscard{0x8C89};
    constexpr GLbitfield kGlColorBufferBit{0x4000};

    template<typename Signature>
    struct GlPointer;

    template<typename Return, typename... Args>
    struct GlPointer<Return(Args...)>
    {
        using Type = Return (KXUI_GL_CALL*)(Args...);
    };

    // The functions of OpenGL 3.3 that the renderer uses, loaded at runtime so that nothing has to be linked.
    struct OpenGlFunctions
    {
        template<typename Signature>
        using Pointer = typename GlPointer<Signature>::Type;

        Pointer<void(GLenum)>                                                 activeTexture{};
        Pointer<void(GLuint, GLuint)>                                         attachShader{};
        Pointer<void(GLenum, GLuint)>                                         bindBuffer{};
        Pointer<void(GLenum, GLuint)>                                         bindFramebuffer{};
        Pointer<void(GLuint, GLuint)>                                         bindSampler{};
        Pointer<void(GLenum, GLuint)>                                         bindTexture{};
        Pointer<void(GLuint)>                                                 bindVertexArray{};
        Pointer<void(GLenum, GLenum)>                                         blendEquationSeparate{};
        Pointer<void(GLenum, GLenum, GLenum, GLenum)>                         blendFuncSeparate{};
        Pointer<void(GLenum, std::ptrdiff_t, const void*, GLenum)>            bufferData{};
        Pointer<void(GLbitfield)>                                             clear{};
        Pointer<void(float, float, float, float)>                             clearColor{};
        Pointer<void(GLboolean, GLboolean, GLboolean, GLboolean)>             colorMask{};
        Pointer<void(GLuint)>                                                 compileShader{};
        Pointer<GLuint()>                                                     createProgram{};
        Pointer<GLuint(GLenum)>                                               createShader{};
        Pointer<void(GLsizei, const GLuint*)>                                 deleteBuffers{};
        Pointer<void(GLuint)>                                                 deleteProgram{};
        Pointer<void(GLuint)>                                                 deleteShader{};
        Pointer<void(GLsizei, const GLuint*)>                                 deleteTextures{};
        Pointer<void(GLsizei, const GLuint*)>                                 deleteVertexArrays{};
        Pointer<void(GLuint, GLuint)>                                         detachShader{};
        Pointer<void(GLenum)>                                                 disable{};
        Pointer<void(GLenum, GLsizei, GLenum, const void*)>                   drawElements{};
        Pointer<void(GLenum)>                                                 enable{};
        Pointer<void(GLuint)>                                                 enableVertexAttribArray{};
        Pointer<void(GLsizei, GLuint*)>                                       genBuffers{};
        Pointer<void(GLsizei, GLuint*)>                                       genTextures{};
        Pointer<void(GLsizei, GLuint*)>                                       genVertexArrays{};
        Pointer<void(GLenum, GLboolean*)>                                     getBooleanv{};
        Pointer<void(GLenum, GLint*)>                                         getIntegerv{};
        Pointer<void(GLuint, GLsizei, GLsizei*, char*)>                       getProgramInfoLog{};
        Pointer<void(GLuint, GLenum, GLint*)>                                 getProgramiv{};
        Pointer<void(GLuint, GLsizei, GLsizei*, char*)>                       getShaderInfoLog{};
        Pointer<void(GLuint, GLenum, GLint*)>                                 getShaderiv{};
        Pointer<GLint(GLuint, const char*)>                                   getUniformLocation{};
        Pointer<GLboolean(GLenum)>                                            isEnabled{};
        Pointer<void(GLuint)>                                                 linkProgram{};
        Pointer<void(GLenum, GLint)>                                          pixelStorei{};
        Pointer<void(GLenum, GLenum)>                                         polygonMode{};
        Pointer<void(GLint, GLint, GLsizei, GLsizei)>                         scissor{};
        Pointer<void(GLuint, GLsizei, const char* const*, const GLint*)>      shaderSource{};
        Pointer<void(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)> texImage2D{};
        Pointer<void(GLenum, GLenum, GLint)>                                  texParameteri{};
        Pointer<void(GLenum, GLenum, const GLint*)>                           texParameteriv{};
        Pointer<void(GLint, GLint)>                                           uniform1i{};
        Pointer<void(GLint, float, float)>                                    uniform2f{};
        Pointer<void(GLuint)>                                                 useProgram{};
        Pointer<void(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)> vertexAttribPointer{};
        Pointer<void(GLint, GLint, GLsizei, GLsizei)>                         viewport{};

        // Returns the name of the first function that is missing.
        std::optional<std::string> Load(GlFunction (*getProcAddress)(const char*));
    };
}
