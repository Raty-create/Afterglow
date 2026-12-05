#include "render/Shader.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace ag
{
    namespace
    {
        struct ShaderSource
        {
            std::string text;
            std::vector<std::filesystem::path> files;
        };

        std::string_view Trim(std::string_view text)
        {
            constexpr std::string_view whitespace = " \t\r";
            const auto first = text.find_first_not_of(whitespace);
            if (first == std::string_view::npos)
                return {};
            return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
        }

        void UpdateBlockComment(std::string_view line, bool& blockComment)
        {
            while (!line.empty())
            {
                const auto delimiter = line.find(blockComment ? "*/" : "/");
                if (delimiter == std::string_view::npos)
                    return;
                line.remove_prefix(delimiter);
                if (line.starts_with("//"))
                    return;

                if (blockComment || line.starts_with("/*"))
                {
                    blockComment = !blockComment;
                    line.remove_prefix(2);
                }
                else
                {
                    line.remove_prefix(1);
                }
            }
        }

        bool AppendSource(const std::filesystem::path& filename, ShaderSource& source,
            std::vector<std::filesystem::path>& activeFiles)
        {
            std::error_code error;
            const auto path = std::filesystem::weakly_canonical(filename, error);
            if (error)
            {
                std::cerr << "Cannot resolve shader file " << filename << ": " << error.message() << '\n';
                return false;
            }
            if (std::find(activeFiles.begin(), activeFiles.end(), path) != activeFiles.end())
            {
                std::cerr << "Circular shader include: " << path << '\n';
                return false;
            }

            std::ifstream file(path, std::ios::binary);
            if (!file)
            {
                std::cerr << "Cannot open shader file " << path;
                if (!activeFiles.empty())
                    std::cerr << " included from " << activeFiles.back();
                std::cerr << '\n';
                return false;
            }

            const std::size_t fileIndex = source.files.size();
            source.files.push_back(path);
            activeFiles.push_back(path);
            // 진입 파일의 #version 앞에는 지시문을 추가하지 않는다.
            if (fileIndex != 0)
                source.text += "#line 1 " + std::to_string(fileIndex) + '\n';

            std::string line;
            std::size_t lineNumber = 0;
            bool blockComment = false;
            constexpr std::string_view include = "#include";
            while (std::getline(file, line))
            {
                ++lineNumber;
                const std::string_view text = Trim(line);
                if (blockComment || !text.starts_with(include))
                {
                    UpdateBlockComment(line, blockComment);
                    source.text += line + '\n';
                    continue;
                }

                const auto argument = Trim(text.substr(include.size()));
                const auto endQuote = argument.find('"', 1);
                if (!argument.starts_with('"') || endQuote == std::string_view::npos || endQuote == 1)
                {
                    std::cerr << path << ':' << lineNumber << ": expected #include \"file.glsl\"\n";
                    return false;
                }
                const auto suffix = Trim(argument.substr(endQuote + 1));
                if (!suffix.empty() && !suffix.starts_with("//"))
                {
                    std::cerr << path << ':' << lineNumber << ": unexpected text after shader include\n";
                    return false;
                }
                if (!AppendSource(path.parent_path() / argument.substr(1, endQuote - 1), source, activeFiles))
                    return false;

                source.text += "#line " + std::to_string(lineNumber + 1) + ' ' + std::to_string(fileIndex) + '\n';
            }

            activeFiles.pop_back();
            if (lineNumber == 0 || file.bad())
            {
                std::cerr << "Shader file is empty or unreadable: " << path << '\n';
                return false;
            }
            return true;
        }

        void PrintSourceFiles(const char* stage, const ShaderSource& source)
        {
            std::cerr << stage << " shader source files:\n";
            for (std::size_t index = 0; index < source.files.size(); ++index)
                std::cerr << "  " << index << ": " << source.files[index] << '\n';
        }
    }

    Shader::~Shader()
    {
        Destroy();
    }

    bool Shader::LoadFromFiles(const char* vertexPath, const char* fragmentPath)
    {
        ShaderSource vertex;
        ShaderSource fragment;
        std::vector<std::filesystem::path> activeFiles;
        if (!AppendSource(vertexPath, vertex, activeFiles) || !AppendSource(fragmentPath, fragment, activeFiles))
            return false;

        if (Build(vertex.text.c_str(), fragment.text.c_str()))
            return true;

        PrintSourceFiles("Vertex", vertex);
        PrintSourceFiles("Fragment", fragment);
        return false;
    }

    void Shader::Destroy()
    {
        glDeleteProgram(m_shaderProgram);
        m_shaderProgram = 0;
    }

    void Shader::Use() const
    {
        glUseProgram(m_shaderProgram);
    }

    bool Shader::BindUniformBlock(const char* name, GLuint binding) const
    {
        const GLuint index = glGetUniformBlockIndex(m_shaderProgram, name);
        if (index == GL_INVALID_INDEX)
            return false;

        glUniformBlockBinding(m_shaderProgram, index, binding);
        return true;
    }

    void Shader::SetInt(const char* name, int value) const
    {
        const GLint location = glGetUniformLocation(m_shaderProgram, name);
        glUniform1i(location, value);
    }

    void Shader::SetFloat(const char* name, float value) const
    {
        const GLint location = glGetUniformLocation(m_shaderProgram, name);
        glUniform1f(location, value);
    }

    void Shader::SetVec3(const char* name, const glm::vec3& value) const
    {
        const GLint location = glGetUniformLocation(m_shaderProgram, name);
        glUniform3fv(location, 1, glm::value_ptr(value));
    }

    void Shader::SetMat4(const char* name, const glm::mat4& value) const
    {
        const GLint location = glGetUniformLocation(m_shaderProgram, name);
        glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(value));
    }

    void Shader::SetVec4(const char* name, const glm::vec4& value) const
    {
        const GLint location = glGetUniformLocation(m_shaderProgram, name);
        glUniform4fv(location, 1, glm::value_ptr(value));
    }

    bool Shader::Build(const char* vertexSource, const char* fragmentSource)
    {
        const GLuint vertex = Compile(GL_VERTEX_SHADER, vertexSource);
        if (vertex == 0)
        {
            return false;
        }

        const GLuint fragment = Compile(GL_FRAGMENT_SHADER, fragmentSource);
        if (fragment == 0)
        {
            glDeleteShader(vertex);
            return false;
        }

        const GLuint shaderProgram = glCreateProgram();
        if (shaderProgram == 0)
        {
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            return false;
        }

        glAttachShader(shaderProgram, vertex);
        glAttachShader(shaderProgram, fragment);
        glLinkProgram(shaderProgram);
        glDetachShader(shaderProgram, vertex);
        glDetachShader(shaderProgram, fragment);
        glDeleteShader(vertex);
        glDeleteShader(fragment);

        GLint linked = GL_FALSE;
        glGetProgramiv(shaderProgram, GL_LINK_STATUS, &linked);
        if (linked != GL_TRUE)
        {
            GLchar log[2048]{};
            glGetProgramInfoLog(shaderProgram, sizeof(log), nullptr, log);
            std::cerr << "Failed to Link Shader\n" << log << '\n';
            glDeleteProgram(shaderProgram);
            return false;
        }

        Destroy();
        m_shaderProgram = shaderProgram;
        return true;
    }

    GLuint Shader::Compile(unsigned int type, const char* source) const
    {
        const char* stage = (type == GL_VERTEX_SHADER) ? "vertex" : "fragment";

        const GLuint shader = glCreateShader(type);
        if (shader == 0)
        {
            std::cerr << "Failed to Create Shader Object\n";
            return 0;
        }

        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint compiled = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);

        if (compiled == GL_TRUE)
        {
            return shader;
        }

        GLchar log[2048]{};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "Failed to compile " << stage << " shader\n" << log << '\n';

        glDeleteShader(shader);
        return 0;
    }
}
