#include "kxui/backends/OpenGlRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>

#include "../Log.h"
#include "OpenGlFunctions.h"
#include "OpenGlState.h"

namespace kxui
{
    namespace details
    {
        constexpr std::string_view kGlslVertexShader{R"(#version 330 core
layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec4 inColor;

uniform vec2 displaySize;

out vec2 fragmentUv;
out vec4 fragmentColor;

void main()
{
    fragmentUv = inUv;
    fragmentColor = inColor;
    vec2 position = inPosition / displaySize * 2.0 - 1.0;
    gl_Position = vec4(position.x, -position.y, 0.0, 1.0);
}
)"};

        constexpr std::string_view kGlslFragmentShader{R"(#version 330 core
in vec2 fragmentUv;
in vec4 fragmentColor;

uniform sampler2D colorTexture;

layout(location = 0) out vec4 outColor;

void main()
{
    outColor = fragmentColor * texture(colorTexture, fragmentUv);
}
)"};

        struct GlTexture
        {
            GLuint name{};
            // False when the texture belongs to the host.
            bool   owned{};
        };
    }

    class OpenGlRenderer::Impl
    {
    public:
        explicit Impl(const OpenGlRendererInfo& info) : mInfo(info)
        {
        }

        ~Impl();

        Result<void> Initialize();

        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        Result<TextureId> AddTexture(const details::GlTexture& texture);
        Result<void>      RemoveTexture(TextureId texture);

        void Render(const DrawData& drawData);
        void RenderViewports(std::span<const Viewport> viewports);

    private:
        Result<details::GLuint> CompileShader(details::GLenum type, std::string_view source) const;
        Result<void>            CreateProgram();
        details::GLuint         CreateTextureObject() const;
        void                    PrepareUpload() const;
        void                    UploadFontTexture(const FontTexture& source);
        void                    PrepareDrawing(const DrawData& drawData, Vec2 framebuffer) const;

        OpenGlRendererInfo       mInfo;
        details::OpenGlFunctions mGl;
        details::GLuint          mProgram{};
        details::GLint           mDisplaySizeLocation{};
        details::GLuint          mVertexBuffer{};
        details::GLuint          mIndexBuffer{};
        details::GLuint          mFontTexture{};
        uint64_t                 mFontVersion{};
        uint64_t                 mNextTexture{1};

        std::unordered_map<TextureId, details::GlTexture> mTextures;
        // The version of the content that each viewport window shows.
        std::unordered_map<ViewportId, uint64_t>          mShownVersions;
    };

    OpenGlRenderer::Impl::~Impl()
    {
        // Without an address for every function, nothing was created.
        if (!mProgram)
            return;

        for (const auto& [id, texture] : mTextures)
            if (texture.owned)
                mGl.deleteTextures(1, &texture.name);
        mGl.deleteTextures(1, &mFontTexture);
        mGl.deleteBuffers(1, &mVertexBuffer);
        mGl.deleteBuffers(1, &mIndexBuffer);
        mGl.deleteProgram(mProgram);
    }

    Result<void> OpenGlRenderer::Impl::Initialize()
    {
        if (const auto missing{mGl.Load(mInfo.getProcAddress)})
            return std::unexpected(Error{
                ErrorCode::RendererFailure, std::format("{} is missing. Is an OpenGL 3.3 context current?", *missing)
            });

        details::GLint major{};
        details::GLint minor{};
        mGl.getIntegerv(details::kGlMajorVersion, &major);
        mGl.getIntegerv(details::kGlMinorVersion, &minor);
        if (major < 3 || (major == 3 && minor < 3))
            return std::unexpected(Error{
                ErrorCode::RendererFailure, std::format("OpenGL 3.3 is required, but the context is {}.{}", major, minor)
            });

        const details::OpenGlState state{mGl};
        return CreateProgram().transform([this]
        {
            mGl.genBuffers(1, &mVertexBuffer);
            mGl.genBuffers(1, &mIndexBuffer);
            mFontTexture = CreateTextureObject();
            // Coverage reads as white with alpha, so the shader treats both kinds of texture the same.
            constexpr std::array swizzle{
                static_cast<details::GLint>(details::kGlOne), static_cast<details::GLint>(details::kGlOne),
                static_cast<details::GLint>(details::kGlOne), static_cast<details::GLint>(details::kGlRed)
            };
            mGl.texParameteriv(details::kGlTexture2d, details::kGlTextureSwizzleRgba, swizzle.data());
        });
    }

    Result<details::GLuint> OpenGlRenderer::Impl::CompileShader(details::GLenum type, std::string_view source) const
    {
        const auto shader{mGl.createShader(type)};
        const char* const    text{source.data()};
        const details::GLint length{static_cast<details::GLint>(source.size())};
        mGl.shaderSource(shader, 1, &text, &length);
        mGl.compileShader(shader);

        details::GLint compiled{};
        mGl.getShaderiv(shader, details::kGlCompileStatus, &compiled);
        if (compiled)
            return shader;

        std::array<char, 1024> log{};
        mGl.getShaderInfoLog(shader, static_cast<details::GLsizei>(log.size()), nullptr, log.data());
        mGl.deleteShader(shader);
        return std::unexpected(Error{ErrorCode::RendererFailure, std::format("Cannot compile a shader: {}", log.data())});
    }

    Result<void> OpenGlRenderer::Impl::CreateProgram()
    {
        const auto vertexShader{CompileShader(details::kGlVertexShader, details::kGlslVertexShader)};
        if (!vertexShader)
            return std::unexpected(vertexShader.error());
        const auto fragmentShader{CompileShader(details::kGlFragmentShader, details::kGlslFragmentShader)};
        if (!fragmentShader)
        {
            mGl.deleteShader(*vertexShader);
            return std::unexpected(fragmentShader.error());
        }

        const auto program{mGl.createProgram()};
        for (const auto shader : {*vertexShader, *fragmentShader})
            mGl.attachShader(program, shader);
        mGl.linkProgram(program);
        for (const auto shader : {*vertexShader, *fragmentShader})
        {
            mGl.detachShader(program, shader);
            mGl.deleteShader(shader);
        }

        details::GLint linked{};
        mGl.getProgramiv(program, details::kGlLinkStatus, &linked);
        if (!linked)
        {
            std::array<char, 1024> log{};
            mGl.getProgramInfoLog(program, static_cast<details::GLsizei>(log.size()), nullptr, log.data());
            mGl.deleteProgram(program);
            return std::unexpected(Error{ErrorCode::RendererFailure, std::format("Cannot link the shaders: {}", log.data())});
        }

        mProgram = program;
        mDisplaySizeLocation = mGl.getUniformLocation(program, "displaySize");
        mGl.useProgram(program);
        mGl.uniform1i(mGl.getUniformLocation(program, "colorTexture"), 0);
        return {};
    }

    details::GLuint OpenGlRenderer::Impl::CreateTextureObject() const
    {
        const auto set{[this](details::GLenum name, details::GLenum value)
        {
            mGl.texParameteri(details::kGlTexture2d, name, static_cast<details::GLint>(value));
        }};

        details::GLuint texture{};
        mGl.genTextures(1, &texture);
        mGl.bindTexture(details::kGlTexture2d, texture);
        set(details::kGlTextureMinFilter, details::kGlLinear);
        set(details::kGlTextureMagFilter, details::kGlLinear);
        set(details::kGlTextureWrapS, details::kGlClampToEdge);
        set(details::kGlTextureWrapT, details::kGlClampToEdge);
        set(details::kGlTextureMaxLevel, 0);
        return texture;
    }

    void OpenGlRenderer::Impl::PrepareUpload() const
    {
        mGl.bindBuffer(details::kGlPixelUnpackBuffer, 0);
        mGl.pixelStorei(details::kGlUnpackAlignment, 1);
        for (const auto name : {
                 details::kGlUnpackRowLength, details::kGlUnpackSkipRows, details::kGlUnpackSkipPixels,
                 details::kGlUnpackSwapBytes
             })
            mGl.pixelStorei(name, 0);
    }

    void OpenGlRenderer::Impl::UploadFontTexture(const FontTexture& source)
    {
        PrepareUpload();
        mGl.bindTexture(details::kGlTexture2d, mFontTexture);
        mGl.texImage2D(details::kGlTexture2d, 0, static_cast<details::GLint>(details::kGlR8),
                       static_cast<details::GLsizei>(source.width), static_cast<details::GLsizei>(source.height), 0,
                       details::kGlRed, details::kGlUnsignedByte, source.pixels.data());
        mFontVersion = source.version;
    }

    Result<TextureId> OpenGlRenderer::Impl::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        if (!width || !height || pixels.size() != size_t{width} * height * 4)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Texture pixels do not match width x height x 4"});

        const details::OpenGlState state{mGl};
        const auto                 texture{CreateTextureObject()};
        PrepareUpload();
        mGl.texImage2D(details::kGlTexture2d, 0, static_cast<details::GLint>(details::kGlRgba8),
                       static_cast<details::GLsizei>(width), static_cast<details::GLsizei>(height), 0, details::kGlRgba,
                       details::kGlUnsignedByte, pixels.data());
        return AddTexture({texture, true});
    }

    Result<TextureId> OpenGlRenderer::Impl::AddTexture(const details::GlTexture& texture)
    {
        if (!texture.name)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The texture name is 0"});

        const TextureId id{mNextTexture++};
        mTextures.emplace(id, texture);
        return id;
    }

    Result<void> OpenGlRenderer::Impl::RemoveTexture(TextureId texture)
    {
        const auto found{mTextures.find(texture)};
        if (found == mTextures.end())
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Unknown texture"});

        if (found->second.owned)
            mGl.deleteTextures(1, &found->second.name);
        mTextures.erase(found);
        return {};
    }

    void OpenGlRenderer::Impl::PrepareDrawing(const DrawData& drawData, Vec2 framebuffer) const
    {
        for (const auto capability : {
                 details::kGlCullFace, details::kGlDepthTest, details::kGlStencilTest, details::kGlFramebufferSrgb,
                 details::kGlPrimitiveRestart, details::kGlRasterizerDiscard
             })
            mGl.disable(capability);
        mGl.enable(details::kGlBlend);
        mGl.enable(details::kGlScissorTest);
        mGl.blendEquationSeparate(details::kGlFuncAdd, details::kGlFuncAdd);
        mGl.blendFuncSeparate(details::kGlSrcAlpha, details::kGlOneMinusSrcAlpha, details::kGlOne,
                              details::kGlOneMinusSrcAlpha);
        mGl.colorMask(1, 1, 1, 1);
        mGl.polygonMode(details::kGlFrontAndBack, details::kGlFill);
        mGl.viewport(0, 0, static_cast<details::GLsizei>(framebuffer.x), static_cast<details::GLsizei>(framebuffer.y));

        mGl.useProgram(mProgram);
        mGl.uniform2f(mDisplaySizeLocation, drawData.displaySize.x, drawData.displaySize.y);
        mGl.bindSampler(0, 0);

        mGl.bindBuffer(details::kGlArrayBuffer, mVertexBuffer);
        mGl.bufferData(details::kGlArrayBuffer, static_cast<std::ptrdiff_t>(drawData.vertices.size() * sizeof(DrawVertex)),
                       drawData.vertices.data(), details::kGlStreamDraw);
        mGl.bindBuffer(details::kGlElementArrayBuffer, mIndexBuffer);
        mGl.bufferData(details::kGlElementArrayBuffer, static_cast<std::ptrdiff_t>(drawData.indices.size() * sizeof(uint32_t)),
                       drawData.indices.data(), details::kGlStreamDraw);

        const auto attribute{[this](details::GLuint index, details::GLint count, details::GLenum type, bool normalized, size_t offset)
        {
            mGl.enableVertexAttribArray(index);
            mGl.vertexAttribPointer(index, count, type, normalized, sizeof(DrawVertex), reinterpret_cast<const void*>(offset));
        }};
        attribute(0, 2, details::kGlFloat, false, offsetof(DrawVertex, position));
        attribute(1, 2, details::kGlFloat, false, offsetof(DrawVertex, uv));
        attribute(2, 4, details::kGlUnsignedByte, true, offsetof(DrawVertex, color));
    }

    void OpenGlRenderer::Impl::Render(const DrawData& drawData)
    {
        const Vec2 framebuffer{
            std::round(drawData.displaySize.x * drawData.scale), std::round(drawData.displaySize.y * drawData.scale)
        };
        if (drawData.commands.empty() || framebuffer.x < 1.f || framebuffer.y < 1.f)
            return;

        const details::OpenGlState state{mGl};
        if (mFontVersion != drawData.fontTexture.version)
            UploadFontTexture(drawData.fontTexture);

        // Vertex arrays are not shared between contexts, and viewports have their own.
        details::GLuint vertexArray{};
        mGl.genVertexArrays(1, &vertexArray);
        mGl.bindVertexArray(vertexArray);
        PrepareDrawing(drawData, framebuffer);

        for (const auto& command : drawData.commands)
        {
            const auto toPixel{[&](float value, float limit)
            {
                return static_cast<details::GLint>(std::round(std::clamp(value * drawData.scale, 0.f, limit)));
            }};
            const auto& clip{command.clipRect};
            const auto  left{toPixel(clip.x, framebuffer.x)};
            const auto  top{toPixel(clip.y, framebuffer.y)};
            const auto  right{toPixel(clip.x + clip.width, framebuffer.x)};
            const auto  bottom{toPixel(clip.y + clip.height, framebuffer.y)};
            if (right <= left || bottom <= top || !command.indexCount)
                continue;

            auto texture{mFontTexture};
            if (command.texture != TextureId::FontAtlas)
            {
                const auto found{mTextures.find(command.texture)};
                if (found == mTextures.end())
                    continue;
                texture = found->second.name;
            }

            // The origin of OpenGL is the bottom left corner.
            mGl.scissor(left, static_cast<details::GLint>(framebuffer.y) - bottom, right - left, bottom - top);
            mGl.bindTexture(details::kGlTexture2d, texture);
            mGl.drawElements(details::kGlTriangles, static_cast<details::GLsizei>(command.indexCount), details::kGlUnsignedInt,
                             reinterpret_cast<const void*>(size_t{command.indexOffset} * sizeof(uint32_t)));
        }
        mGl.deleteVertexArrays(1, &vertexArray);
    }

    void OpenGlRenderer::Impl::RenderViewports(std::span<const Viewport> viewports)
    {
        if (!mInfo.makeCurrent || !mInfo.swapBuffers)
            return;

        std::erase_if(mShownVersions, [viewports](const auto& entry)
        {
            return !std::ranges::contains(viewports, entry.first, &Viewport::id);
        });

        bool switched{};
        for (const auto& [id, kind, rect, background, drawData] : viewports)
        {
            auto& shownVersion{mShownVersions[id]};
            if (shownVersion == drawData.version)
                continue;

            mInfo.makeCurrent(id);
            switched = true;
            const auto channel{[](uint8_t value) { return static_cast<float>(value) / 255.f; }};
            mGl.bindFramebuffer(details::kGlDrawFramebuffer, 0);
            mGl.clearColor(channel(background.r), channel(background.g), channel(background.b), 1.f);
            mGl.clear(details::kGlColorBufferBit);
            Render(drawData);
            mInfo.swapBuffers(id);
            shownVersion = drawData.version;
        }
        if (switched)
            mInfo.makeCurrent(ViewportId::Main);
    }

    OpenGlRenderer::OpenGlRenderer(std::unique_ptr<Impl> impl) : mImpl(std::move(impl))
    {
    }

    OpenGlRenderer::~OpenGlRenderer() = default;

    Result<std::unique_ptr<OpenGlRenderer>> OpenGlRenderer::create(const OpenGlRendererInfo& info)
    {
        if (!info.getProcAddress)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "OpenGlRendererInfo::getProcAddress is not set"});

        auto impl{std::make_unique<Impl>(info)};
        if (auto result{impl->Initialize()}; !result)
            return std::unexpected(std::move(result.error()));
        KXUI_LOG(Info, "renderer", "OpenGL is ready");
        return std::unique_ptr<OpenGlRenderer>{new OpenGlRenderer(std::move(impl))};
    }

    Result<TextureId> OpenGlRenderer::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        return mImpl->CreateTexture(pixels, width, height);
    }

    Result<TextureId> OpenGlRenderer::AddTexture(uint32_t name)
    {
        return mImpl->AddTexture({name, false});
    }

    Result<void> OpenGlRenderer::RemoveTexture(TextureId texture)
    {
        return mImpl->RemoveTexture(texture);
    }

    void OpenGlRenderer::RenderDrawData(const DrawData& drawData)
    {
        mImpl->Render(drawData);
    }

    void OpenGlRenderer::RenderViewports(std::span<const Viewport> viewports)
    {
        mImpl->RenderViewports(viewports);
    }
}
