#pragma once

#include "render/Shader.h"
#include "render/Mesh.h"

#include <array>

namespace ag
{
    class BatteryPickup;
    class Camera;
    class Game;
    class Lantern;
    class Lever;
    class Mesh;
    class Level;
    class Monster;
    struct Note;
    class Player;

    // OpenGL 렌더링 진입점.
    // 씬 셰이더 하나로 불을 받는 모든 지오메트리(벽/바닥/괴물/소품)를 그린다.
    class Renderer
    {
    public:
        bool Initialize(int width, int height);
        bool PrepareLevel(const Level& level);
        void Shutdown();

        void SetViewport(int width, int height);

        // 뷰/투영 행렬과 랜턴(스포트라이트) 파라미터를 셰이더에 올린다.
        void BeginScene(const Camera& camera, const Lantern& lantern, const glm::vec3& lanternDirection);
        void BeginScene(const Camera& camera, const glm::vec3& lightDirection,
                        const glm::vec3& lightColor, float lightRange, float lightIntensity);
        void BeginScene(const Camera& camera);
        void SetFlickeringLightTime(float elapsedSeconds) const;
        void DrawLevel(bool useLevelTextures, const Level* level = nullptr);
        void DrawExitDoor(const Level& level);
        void DrawBatteryPickup(const BatteryPickup& battery);
        void DrawLever(const Lever& lever, bool useLevelTextures);
        void DrawNote(const Note& note, bool useLevelTextures);
        void DrawMonster(const Monster& monster);
        void DrawPlayerBody(const Player& player, const Lantern& lantern);
        void DrawHeldLantern(const Lantern& lantern, bool showHitboxes = false);
#if defined(_DEBUG)
        void DrawDebugHitboxes(const Game& game);
#endif

        void DrawMesh(const Mesh& mesh, const glm::mat4& model, const glm::vec3& color);

        // HUD 같은 2D 요소를 그리기 전에 깊이 테스트를 끈다.
        void EndScene();

    private:
        void BindLevelTextures() const;
        bool UploadRoomDecals(const Level& level);

        Shader m_sceneShader;
        Mesh   m_cube;
        Mesh   m_levelMesh;
        Mesh   m_exitDoorMesh;
        Mesh   m_batteryMesh;
        Mesh   m_leverHousingMesh;
        Mesh   m_leverHandleMesh;
        Mesh   m_noteMesh;
        Mesh   m_heldLanternMesh;
#if defined(_DEBUG)
        void PrepareDebugHitboxes(const Level& level);
        void DrawDebugBox(const glm::mat4& transform, const glm::vec3& color);
        Mesh m_debugLevelHitboxes;
        Mesh m_debugUnitHitbox;
#endif
        std::array<GLuint, 6> m_levelTextures{};
        GLuint m_roomDecalBuffer = 0;
        int    m_width  = 0;
        int    m_height = 0;
        bool   m_sceneUnlit = false;
    };
}
