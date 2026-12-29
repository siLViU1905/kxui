#include "OpenGlFunctions.h"

#include <type_traits>

namespace kxui::details
{
    std::optional<std::string> OpenGlFunctions::Load(GlFunction (*getProcAddress)(const char*))
    {
        std::optional<std::string> missing;
        const auto                 load{[&](const char* name, auto& function)
        {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(getProcAddress(name));
            if (!function && !missing)
                missing = name;
        }};

        load("glActiveTexture", activeTexture);
        load("glAttachShader", attachShader);
        load("glBindBuffer", bindBuffer);
        load("glBindFramebuffer", bindFramebuffer);
        load("glBindSampler", bindSampler);
        load("glBindTexture", bindTexture);
        load("glBindVertexArray", bindVertexArray);
        load("glBlendEquationSeparate", blendEquationSeparate);
        load("glBlendFuncSeparate", blendFuncSeparate);
        load("glBufferData", bufferData);
        load("glClear", clear);
        load("glClearColor", clearColor);
        load("glColorMask", colorMask);
        load("glCompileShader", compileShader);
        load("glCreateProgram", createProgram);
        load("glCreateShader", createShader);
        load("glDeleteBuffers", deleteBuffers);
        load("glDeleteProgram", deleteProgram);
        load("glDeleteShader", deleteShader);
        load("glDeleteTextures", deleteTextures);
        load("glDeleteVertexArrays", deleteVertexArrays);
        load("glDetachShader", detachShader);
        load("glDisable", disable);
        load("glDrawElements", drawElements);
        load("glEnable", enable);
        load("glEnableVertexAttribArray", enableVertexAttribArray);
        load("glGenBuffers", genBuffers);
        load("glGenTextures", genTextures);
        load("glGenVertexArrays", genVertexArrays);
        load("glGetBooleanv", getBooleanv);
        load("glGetIntegerv", getIntegerv);
        load("glGetProgramInfoLog", getProgramInfoLog);
        load("glGetProgramiv", getProgramiv);
        load("glGetShaderInfoLog", getShaderInfoLog);
        load("glGetShaderiv", getShaderiv);
        load("glGetUniformLocation", getUniformLocation);
        load("glIsEnabled", isEnabled);
        load("glLinkProgram", linkProgram);
        load("glPixelStorei", pixelStorei);
        load("glPolygonMode", polygonMode);
        load("glScissor", scissor);
        load("glShaderSource", shaderSource);
        load("glTexImage2D", texImage2D);
        load("glTexParameteri", texParameteri);
        load("glTexParameteriv", texParameteriv);
        load("glUniform1i", uniform1i);
        load("glUniform2f", uniform2f);
        load("glUseProgram", useProgram);
        load("glVertexAttribPointer", vertexAttribPointer);
        load("glViewport", viewport);
        return missing;
    }
}
