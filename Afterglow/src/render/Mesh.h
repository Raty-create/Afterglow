#pragma once

namespace ag
{
    // 정점과 인덱스 데이터를 OpenGL 버퍼에 올려 그리는 메시다.
    class Mesh
    {
    public:
        static constexpr int VertexFloatCount = 12; // 위치, 색상, 노멀, 표면 종류, 면 UV

        ~Mesh();

        // 생성한 정점과 인덱스를 GPU에 업로드
        void Upload(const std::vector<GLfloat>& verts, const std::vector<GLuint>& indices);

        // 박스 정점 생성 및 업로드
        void MakeBoxVerts(float w, float h, float d, const glm::vec3& color,
                          std::vector<GLfloat>& verts, std::vector<GLuint>& indices);
        bool CreateCube(float width, float height, float depth);

        // GPU 버퍼 해제
        void Destroy();

        // 그리기와 업로드 상태 조회
        void Draw(GLenum primitive = GL_TRIANGLES) const;

        bool IsValid() const { return m_vao != 0; }

    private:
        GLuint m_vao         = 0;
        GLuint m_vbo         = 0;
        GLuint m_ebo         = 0;

        // 업로드한 인덱스 개수
        GLuint m_indexCount  = 0;
    };
}
