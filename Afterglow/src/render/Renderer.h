#pragma once

#include "render/Shader.h"
#include "render/Mesh.h"

#include <array>
#include <map>
#include <string>
#include <vector>
#include <optional>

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
        // 렌더러 초기화, 레벨 리소스 준비, 종료
        bool Initialize(int width, int height);
        bool PrepareLevel(const Level& level);
        void Shutdown();

        // 화면 크기 변경
        void SetViewport(int width, int height);

        // 뷰/투영 행렬과 랜턴(스포트라이트) 파라미터를 셰이더에 올린다.
        void BeginScene(const Camera& camera, const Lantern& lantern, const glm::vec3& lanternDirection,
            std::optional<glm::vec3> lightPosition = std::nullopt);
        void BeginScene(const Camera& camera, const glm::vec3& lightDirection,
            const glm::vec3& lightColor, float lightRange, float lightIntensity,
            std::optional<glm::vec3> lightPosition = std::nullopt);
        void BeginScene(const Camera& camera);

        // 타이틀 잔광과 천장 전등 점멸
        void SetTitleAfterglow(const glm::vec3& position, float power);
        void SetFlickeringLightTime(float elapsedSeconds) const;

        // 레벨 구조물과 상호작용 오브젝트 그리기
        void DrawLevel(bool useLevelTextures, const Level* level = nullptr);
        void DrawExitDoor(const Level& level);
        void DrawBatteryPickup(const BatteryPickup& battery, bool useLevelTextures);
        void DrawLever(const Lever& lever, bool useLevelTextures);
        void DrawNote(const Note& note, bool useLevelTextures);

        // 괴물, 플레이어 몸체와 손에 든 랜턴 그리기
        void DrawMonster(const Monster& monster, bool useLevelTextures = true);
        void DrawPlayerBody(const Player& player, const Lantern& lantern);
        void DrawHeldLantern(const Player& player, const Lantern& lantern, bool showHitboxes = false);

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        // 개발용 충돌 상자 표시
        void DrawDebugHitboxes(const Game& game);
#endif

        void DrawMesh(const Mesh& mesh, const glm::mat4& model, const glm::vec3& color);

        // HUD 같은 2D 요소를 그리기 전에 깊이 테스트를 끈다.
        void EndScene();

    private:
        // 레벨용 텍스처와 데칼 업로드
        bool LoadLevelMaterials();
        bool PrepareLevelMaterials(const Level& level);
        void BindLevelTextures() const;
        bool UploadRoomDecals(const Level& level);

        // 괴물 모델 로딩과 부위별 재질 선택
        bool LoadMonsterModel();

        enum class MonsterMaterial : GLint { Face, Torso, Limb, Joint, Count };
        static GLint MonsterMaterialLayer(MonsterMaterial material);

        // 모델 부위가 따르는 애니메이션과 회전축
        enum class MonsterMotion : std::size_t { Fixed, UpperBody, LeftArm, RightArm, LeftLeg, RightLeg, Count };
        static constexpr auto MonsterMotionCount = static_cast<std::size_t>(MonsterMotion::Count);

        struct MonsterPart
        {
            Mesh mesh;
            glm::vec3 color{ 1.0f };
            GLint materialLayer = 0;
            MonsterMotion motion = MonsterMotion::UpperBody;
            std::vector<glm::vec3> floorPoints;
        };

        // 장면 셰이더와 구조물·소품 메시
        Shader m_sceneShader;
        Mesh   m_cube;
        Mesh   m_levelMesh;
        Mesh   m_exitDoorMesh;
        Mesh   m_batteryMesh;
        Mesh   m_leverHousingMesh;
        Mesh   m_leverHandleMesh;
        Mesh   m_noteMesh;
        Mesh   m_heldLanternMesh;

        // 괴물 모델 부위와 움직임별 회전 중심
        std::map<std::string, MonsterPart> m_monsterParts;
        std::array<glm::vec3, MonsterMotionCount> m_monsterPivots{};

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        // 충돌 상자 메시와 렌더링 보조 함수
        void DrawHeldLanternHitbox(const glm::mat4& rightArm);
        void PrepareDebugHitboxes(const Level& level);
        void DrawDebugBox(const glm::mat4& transform, const glm::vec3& color);
        Mesh m_debugLevelHitboxes;
        Mesh m_debugUnitHitbox;
#endif

        // 레벨의 텍스처와 데칼 버퍼
        std::array<GLuint, 6> m_levelTextures{};
        GLuint m_roomDecalBuffer = 0;

        // 뷰포트 크기와 조명 적용 상태
        int    m_width  = 0;
        int    m_height = 0;
        bool   m_sceneUnlit = false;
    };
}
