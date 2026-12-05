#include "render/Mesh.h"

namespace ag
{
    Mesh::~Mesh()
    {
        Destroy();
    }

    void Mesh::Upload(const std::vector<GLfloat>& verts, const std::vector<GLuint>& indices)
    {
        Destroy();

        glGenVertexArrays(1, &m_vao);
        glGenBuffers(1, &m_vbo);
        glGenBuffers(1, &m_ebo);

        glBindVertexArray(m_vao);

        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(GLfloat), verts.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);

        constexpr GLsizei stride = VertexFloatCount * sizeof(GLfloat);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(GLfloat)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(GLfloat)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(GLfloat)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, stride, (void*)(10 * sizeof(GLfloat)));
        glEnableVertexAttribArray(4);

        glBindVertexArray(0);

        m_indexCount  = (GLuint)indices.size();
    }

    // 육면체 지오메트리 생성 (원점 중심, 면마다 법선 1개)
    void Mesh::MakeBoxVerts(float w, float h, float d, const glm::vec3& color, std::vector<GLfloat>& verts, std::vector<GLuint>& indices)
    {
        const float hx = w * 0.5f, hy = h * 0.5f, hz = d * 0.5f;

        const glm::vec3 Face[6][4] =
        {
            { { -1,-1, 1 },{ 1,-1, 1 },{ 1, 1, 1 },{ -1, 1, 1 } },		// +z
            { { 1,-1,-1 },{ -1,-1,-1 },{ -1, 1,-1 },{ 1, 1,-1 } },		// -z
            { { 1,-1, 1 },{ 1,-1,-1 },{ 1, 1,-1 },{ 1, 1, 1 } },		// +x
            { { -1,-1,-1 },{ -1,-1, 1 },{ -1, 1, 1 },{ -1, 1,-1 } },	// -x
            { { -1, 1, 1 },{ 1, 1, 1 },{ 1, 1,-1 },{ -1, 1,-1 } },		// +y
            { { -1,-1,-1 },{ 1,-1,-1 },{ 1,-1, 1 },{ -1,-1, 1 } }		// -y
        };

        // Face[] 순서와 같은 면 법선
        const glm::vec3 FaceNormal[6] =
        {
            { 0,  0,  1 },	// +z
            { 0,  0, -1 },	// -z
            { 1,  0,  0 },	// +x
            { -1,  0,  0 },	// -x
            { 0,  1,  0 },	// +y
            { 0, -1,  0 }	// -y
        };

        verts.clear(); indices.clear();
        for (int f = 0; f < 6; ++f)
        {
            for (int v = 0; v < 4; ++v)
            {
                // 위치
                verts.push_back(Face[f][v].x * hx);
                verts.push_back(Face[f][v].y * hy);
                verts.push_back(Face[f][v].z * hz);
                // 색상
                verts.push_back(color.r);
                verts.push_back(color.g);
                verts.push_back(color.b);
                // 노멀
                verts.push_back(FaceNormal[f].x);
                verts.push_back(FaceNormal[f].y);
                verts.push_back(FaceNormal[f].z);
                verts.push_back(0.0f);
                verts.insert(verts.end(), { -1.0f, -1.0f });
            }
            const GLuint b = static_cast<GLuint>(f * 4);
            indices.insert(indices.end(), { b, b + 1, b + 2,   b, b + 2, b + 3 });
        }
    }

    // 24개 정점(면마다 노멀 분리) + 36개 인덱스로 큐브를 만든다.
    bool Mesh::CreateCube(float width, float height, float depth)
    {
        if (width <= 0.0f || height <= 0.0f || depth <= 0.0f)
            return false;

        std::vector<GLfloat> verts;
        std::vector<GLuint> indices;

        MakeBoxVerts(width, height, depth, glm::vec3(1.0f), verts, indices);
        Upload(verts, indices);
        return IsValid();
    }

    void Mesh::Destroy()
    {
        if (m_vao != 0)
        {
            glDeleteVertexArrays(1, &m_vao);
            glDeleteBuffers(1, &m_vbo);
            glDeleteBuffers(1, &m_ebo);
            m_vao = m_vbo = m_ebo = 0;
            m_indexCount = 0;
        }
    }

    void Mesh::Draw(GLenum primitive) const
    {
        if (!IsValid() || m_indexCount == 0)
            return;

        glBindVertexArray(m_vao);
        glDrawElements(primitive, static_cast<GLsizei>(m_indexCount), GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }
}
