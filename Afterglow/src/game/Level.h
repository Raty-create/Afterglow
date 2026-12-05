#pragma once

#include "core/Config.h"
#include "game/ExitDoor.h"
#include "game/Footstep.h"

#include <array>
#include <vector>

namespace ag
{
    enum class SurfaceKind
    {
        // 기본 표면과 시작방 책상
        Plain,
        Baseboard,
        DeskWorktop,
        DeskFrame,

        // 개별 조명 판정용 전등 확산판. 나열 순서가 조명 인덱스와 일치한다.
        MainCorridorDiffuser,
        ServiceCorridorDiffuser,
        InstrumentationDiffuser,
        WorkshopDiffuser,
        LobbyLinkDiffuser,
        DiningDiffuser,
        ExhibitionDiffuser,
        StartRoomDiffuser,

        // 기록실 책상과 연구실·준비실 작업대. 여기부터 재질 배열의 레이어 순서와 일치한다.
        RecordsDeskWorktop,
        RecordsDeskFrame,
        ResearchWorkbenchWorktop,
        ResearchWorkbenchFrame,
        PrepWorkbenchWorktop,
        PrepWorkbenchFrame,

        // 기록실·준비실·장비실·자재 창고의 수납장
        RecordsCabinetBody,
        RecordsCabinetFront,
        PrepCabinetBody,
        PrepCabinetFront,
        EquipmentCabinetBody,
        EquipmentCabinetFront,
        StorageCabinetBody,
        StorageCabinetWideFront,
        StorageCabinetCompactFront,

        // 전산실 책상·모니터·수납장
        ComputingDeskWorktop,
        ComputingDeskFrame,
        ComputingMonitorCase,
        ComputingMonitorScreen,
        ComputingCabinetBody,
        ComputingCabinetFront,

        // 광학 실험실 작업대와 계측 장치
        OpticsWorkbenchWorktop,
        OpticsWorkbenchFrame,
        OpticsInstrumentCase,
        OpticsInstrumentScreen,
        OpticsInstrumentDial,

        // 정비실 수납장
        WorkshopCabinetBody,
        WorkshopCabinetFront,

        // 설비실 장비와 천장 배관
        UtilitiesEquipmentBody,
        UtilitiesEquipmentNarrowFront,
        UtilitiesEquipmentWideFront,
        UtilitiesOverheadDuct,
        UtilitiesOverheadRaceway,

        // 주방 조리대
        KitchenCounterBody,
        KitchenCounterFront,
        KitchenCounterWorktop,

        // 식당 테이블과 전시실 전시대
        DiningTableBody,
        DiningTableWorktop,
        ExhibitionDisplayPedestal,
        ExhibitionDisplayGlass,

        // 메인 로비 정문·가구·기둥·계단·난간
        LobbyExitDoorLeaf,
        LobbyExitDoorFrame,
        LobbyReceptionDeskBody,
        LobbyReceptionDeskWorktop,
        LobbySofaUpholstery,
        LobbyLowTable,
        LobbyColumnStone,
        LobbyCeilingBeam,
        LobbyStairStone,
        LobbyRailing,
        LobbyBalconyFloor,

        // 계측실 작업대와 계측 장치
        InstrumentationWorkbenchWorktop,
        InstrumentationWorkbenchFrame,
        InstrumentationInstrumentCase,
        InstrumentationInstrumentScreen,
        InstrumentationInstrumentDial,

        // 정비실 작업대
        WorkshopWorkbenchWorktop,
        WorkshopWorkbenchFrame,

        // 연결로 바닥·벽·천장
        ConnectorFloor,
        ConnectorWall,
        ConnectorCeiling,

        // 천장 전등 공용 재질
        CeilingFixtureHousing,
        CeilingFixtureDiffuser,

        // 레버·힌트 메모·배터리
        LeverHousing,
        LeverFaceplate,
        LeverShaft,
        LeverGrip,
        HintNotePaper,
        BatteryBody,
        BatteryCap,
        BatteryTerminal,

        // 재질 범위의 끝을 나타내는 값
        FurnitureMaterialEnd
    };

    struct Wall
    {
        glm::vec3 center;
        glm::vec3 size;
        glm::vec3 color{ 1.0f };
        SurfaceKind kind = SurfaceKind::Plain;
        SurfaceKind frontKind = SurfaceKind::Plain;
        glm::vec3 frontNormal{ 0.0f };
        SurfaceKind topKind = SurfaceKind::Plain;
        int frontPanelCount = 1;
        bool useFrontMaterialOnBack = false;
    };

    struct RoomMaterials
    {
        SurfaceKind floor = SurfaceKind::Plain;
        SurfaceKind wall = SurfaceKind::Plain;
        SurfaceKind ceiling = SurfaceKind::Plain;
    };

    struct RoomDesc
    {
        glm::vec2 center;   // XZ 평면에서의 중심
        glm::vec2 size;     // 벽 중심선 기준 X축 너비, Z축 길이
        float height;
        glm::vec3 wallColor{ 0.55f, 0.62f, 0.65f };
        float floorY = 0.0f;
        RoomMaterials materials{};
        FootstepSurface footstepSurface = FootstepSurface::CoatedFloor;
    };

    // 북쪽: +Z, 남쪽: -Z, 동쪽: +X, 서쪽: -X
    enum class WallSide { North, South, East, West };

    struct DoorwayDesc
    {
        WallSide side;
        float offset;   // N/S벽에서는 +X, E/W벽에서는 +Z 방향이 양수
        float width;
        float height;
        float bottom = 0.0f; // 방 바닥으로부터 출입구까지의 높이
    };

    // 연구동과 지원 공간을 배치하고, 각 오브젝트의 위치를 제공한다.
    // 레벨 전용 수치(방 크기, 복도 길이)는 여기에만 둔다.
    class Level
    {
    public:
        // 방 경계와 전등의 조명 범위
        struct RoomBounds
        {
            glm::vec3 min;
            glm::vec3 max;
        };

        struct CeilingLight
        {
            glm::vec3 position;
            RoomBounds bounds;
            RoomBounds extension;
        };
        static constexpr std::size_t StartRoomLightIndex =
            static_cast<int>(SurfaceKind::StartRoomDiffuser) - static_cast<int>(SurfaceKind::MainCorridorDiffuser);
        static constexpr std::size_t CeilingLightCount = StartRoomLightIndex + 1;

        // 텍스처 배열의 레이어 순서와 일치한다.
        enum class DecalMaterial
        {
            Blood, Abrasion, Corrosion, Pitting, Ring, Runoff, WaterLeak, DampDiscoloration,
            WallGrime, WallGrimeLower, WallGrimeTrail, WallGrimeUpper,
            FloorGrimeEdge, FloorGrimePatch, FloorGrimeTrace, BloodLarge, Count
        };

        struct HorizontalDecal
        {
            glm::vec2 center; // XZ 평면
            glm::vec2 size;
            float rotationDegrees;
            float opacity;
            DecalMaterial material;
        };

        struct WallDecal
        {
            glm::vec3 center;
            glm::vec2 size; // 벽을 따라 가로, 세로
            float opacity;
            DecalMaterial material;
        };

        struct RoomDecal
        {
            glm::vec3 center;
            glm::vec2 size;
            float rotationDegrees;
            float opacity;
            DecalMaterial material;
            glm::vec2 wallNormal{}; // XZ 방향, 수평 면에서는 사용하지 않는다.
        };

        struct RoomDecals
        {
            std::vector<RoomDecal> floor;
            std::vector<RoomDecal> ceiling;
            std::vector<RoomDecal> walls;
        };

        struct RoomWallSeams
        {
            glm::vec2 heights{};
            std::vector<glm::vec4> floor;   // 벽을 따라 정렬한 두 XZ 끝점
            std::vector<glm::vec4> ceiling;
        };

        // 레벨 형상과 셰이더에서 공유하는 재질 인덱스
        static constexpr float WallThickness = 0.2f;
        static constexpr std::size_t TexturedRoomCount = 15;
        static constexpr std::size_t ConnectorRoomIndex = TexturedRoomCount;
        static constexpr std::size_t LobbyBalconyIndex = ConnectorRoomIndex + 1;
        static constexpr std::size_t FurnitureMaterialCount =
            static_cast<int>(SurfaceKind::FurnitureMaterialEnd) - static_cast<int>(SurfaceKind::RecordsDeskWorktop);

        // 복도와 방의 경계, 표면에 배치할 데칼
        static std::array<RoomBounds, 2> ResearchCorridorBounds();
        static std::array<RoomBounds, TexturedRoomCount> TexturedRoomBounds();
        static std::array<HorizontalDecal, 23> ResearchFloorDecals();
        static std::array<HorizontalDecal, 12> ResearchCeilingDecals();
        static std::array<WallDecal, 19> ResearchWallDecals();
        static std::array<HorizontalDecal, 7> StartRoomFloorDecals();
        static std::array<HorizontalDecal, 7> StartRoomCeilingDecals();
        static std::array<WallDecal, 11> StartRoomWallDecals();
        static std::array<RoomDecals, ConnectorRoomIndex + 1> RoomSurfaceDecals();

        void Initialize();

        // 충돌, 상호작용 차폐, 이동 가능한 바닥과 복도 조회
        bool IntersectsWall(const glm::vec3& center, const glm::vec3& halfSize) const;
        bool BlocksInteraction(const glm::vec3& from, const glm::vec3& to) const;
        bool TryGetFloor(glm::vec2 position, float currentY, float& floorY, FootstepSurface* footstepSurface = nullptr) const;
        const RoomDesc* CorridorAt(const glm::vec3& feet) const;

        // 렌더링에 쓰는 구조물, 벽 이음부, 전등
        const std::vector<Wall>& Walls() const { return m_walls; }
        const std::vector<Wall>& Surfaces() const { return m_surfaces; }
        const std::vector<Wall>& Fixtures() const { return m_fixtures; }
        const auto& WallSeams() const { return m_wallSeams; }
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        const std::vector<Wall>& CollisionOnlyBoxes() const { return m_collisionOnly; }
#endif
        const auto& CeilingLights() const { return m_ceilingLights; }

        // 플레이어 스폰과 상호작용 오브젝트 배치 좌표
        const glm::vec3& SpawnPosition() const { return m_spawnPosition; }
        const auto& BatteryPositions() const { return m_batteryPositions; }
        const auto& LeverPositions() const { return m_leverPositions; }
        const auto& NotePositions() const { return m_notePositions; }

        // 탈출문 상태, 형상, 탈출 완료 판정
        bool ReachedExit(const glm::vec3& feet) const;
        void OpenExit() { m_exitDoor.Open(); }
        void ResetExit() { m_exitDoor.Reset(); }
        bool IsExitOpen() const { return m_exitDoor.IsOpen(); }
        glm::vec3 ExitDoorCenter() const;
        std::array<Wall, 2> ExitDoorPanels() const;

    private:
        // XZ 범위와 남북 끝의 높이로 평지와 계단의 경사를 표현한다.
        struct WalkSurface
        {
            glm::vec2 min;
            glm::vec2 max;
            float southY;
            float northY;
            FootstepSurface footstepSurface = FootstepSurface::CoatedFloor;
        };

        // 벽과 구조물 형상. 바닥, 천장, 안내 표식은 수평 이동 충돌에서 제외한다.
        std::vector<Wall> m_walls;
        std::vector<Wall> m_surfaces;
        std::vector<Wall> m_fixtures;

        // 이동 판정에 쓰는 충돌 상자와 바닥, 복도 영역
        std::vector<Wall> m_collisionOnly;
        std::vector<WalkSurface> m_walkSurfaces;
        std::vector<RoomDesc> m_corridors;

        // 벽 이음부와 전등 배치 데이터
        std::array<RoomWallSeams, LobbyBalconyIndex + 1> m_wallSeams;
        std::array<CeilingLight, CeilingLightCount> m_ceilingLights{};

        // 스폰 위치와 오브젝트 배치 좌표
        glm::vec3 m_spawnPosition{ 0.0f, config::PlayerEyeHeight, -2.0f };
        std::array<glm::vec3, config::BatteryPickupCount> m_batteryPositions{};
        std::array<glm::vec3, config::LeverCount> m_leverPositions{};
        std::array<glm::vec3, config::NoteCount> m_notePositions{};

        ExitDoor m_exitDoor;

        // 레벨 형상과 조명 배치
        void AddRoom(const RoomDesc& room, const std::vector<DoorwayDesc>& doors = {}, bool addWallTrim = false);
        void AddCorridor(const RoomDesc& room, const std::vector<DoorwayDesc>& doors, bool addWallTrim = false);
        void AddLobbyWing();
        void AddCeilingFixture(const RoomDesc& room, float zOffset = 0.0f, SurfaceKind diffuserKind = SurfaceKind::Plain,
                               const RoomDesc* adjoiningRoom = nullptr);
        void AddFloor(glm::vec2 min, glm::vec2 max, float y, const glm::vec3& color, SurfaceKind kind,
                      FootstepSurface footstepSurface);
    };
}
