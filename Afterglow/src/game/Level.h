#pragma once

#include "core/Config.h"
#include "game/ExitDoor.h"

#include <array>
#include <vector>

namespace ag
{
    enum class SurfaceKind
    {
        Plain, Baseboard, DeskWorktop, DeskFrame,
        MainCorridorDiffuser, ServiceCorridorDiffuser, InstrumentationDiffuser, WorkshopDiffuser,
        LobbyLinkDiffuser, DiningDiffuser, ExhibitionDiffuser, StartRoomDiffuser,
        RecordsDeskWorktop, RecordsDeskFrame, ResearchWorkbenchWorktop, ResearchWorkbenchFrame,
        PrepWorkbenchWorktop, PrepWorkbenchFrame, RecordsCabinetBody, RecordsCabinetFront,
        PrepCabinetBody, PrepCabinetFront, EquipmentCabinetBody, EquipmentCabinetFront,
        StorageCabinetBody, StorageCabinetWideFront, StorageCabinetCompactFront,
        ComputingDeskWorktop, ComputingDeskFrame, ComputingMonitorCase, ComputingMonitorScreen,
        ComputingCabinetBody, ComputingCabinetFront,
        OpticsWorkbenchWorktop, OpticsWorkbenchFrame, OpticsInstrumentCase, OpticsInstrumentScreen, OpticsInstrumentDial,
        WorkshopCabinetBody, WorkshopCabinetFront,
        UtilitiesEquipmentBody, UtilitiesEquipmentNarrowFront, UtilitiesEquipmentWideFront,
        UtilitiesOverheadDuct, UtilitiesOverheadRaceway,
        KitchenCounterBody, KitchenCounterFront, KitchenCounterWorktop,
        DiningTableBody, DiningTableWorktop,
        ExhibitionDisplayPedestal, ExhibitionDisplayGlass,
        LobbyExitDoorLeaf, LobbyExitDoorFrame, LobbyReceptionDeskBody, LobbyReceptionDeskWorktop,
        LobbySofaUpholstery, LobbyLowTable, LobbyColumnStone, LobbyCeilingBeam,
        LobbyStairStone, LobbyRailing, LobbyBalconyFloor,
        InstrumentationWorkbenchWorktop, InstrumentationWorkbenchFrame,
        InstrumentationInstrumentCase, InstrumentationInstrumentScreen, InstrumentationInstrumentDial,
        WorkshopWorkbenchWorktop, WorkshopWorkbenchFrame,
        ConnectorFloor, ConnectorWall, ConnectorCeiling,
        CeilingFixtureHousing, CeilingFixtureDiffuser,
        LeverHousing, LeverFaceplate, LeverShaft, LeverGrip,
        HintNotePaper,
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
    };

    // North: +Z, South: -Z, East: +X, West: -X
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

        static constexpr float WallThickness = 0.2f;
        static std::array<RoomBounds, 2> ResearchCorridorBounds();
        static constexpr std::size_t TexturedRoomCount = 15;
        static constexpr std::size_t ConnectorRoomIndex = TexturedRoomCount;
        static constexpr std::size_t LobbyBalconyIndex = ConnectorRoomIndex + 1;
        static constexpr std::size_t FurnitureMaterialCount =
            static_cast<int>(SurfaceKind::FurnitureMaterialEnd) - static_cast<int>(SurfaceKind::RecordsDeskWorktop);
        static std::array<RoomBounds, TexturedRoomCount> TexturedRoomBounds();
        static std::array<HorizontalDecal, 23> ResearchFloorDecals();
        static std::array<HorizontalDecal, 12> ResearchCeilingDecals();
        static std::array<WallDecal, 19> ResearchWallDecals();
        static std::array<HorizontalDecal, 7> StartRoomFloorDecals();
        static std::array<HorizontalDecal, 7> StartRoomCeilingDecals();
        static std::array<WallDecal, 11> StartRoomWallDecals();
        static std::array<RoomDecals, ConnectorRoomIndex + 1> RoomSurfaceDecals();

        void Initialize();
        bool IntersectsWall(const glm::vec3& center, const glm::vec3& halfSize) const;
        bool BlocksInteraction(const glm::vec3& from, const glm::vec3& to) const;
        bool TryGetFloor(glm::vec2 position, float currentY, float& floorY) const;
        bool ReachedExit(const glm::vec3& feet) const;
        const RoomDesc* CorridorAt(const glm::vec3& feet) const;
        const std::vector<Wall>& Walls() const { return m_walls; }
        const std::vector<Wall>& Surfaces() const { return m_surfaces; }
        const std::vector<Wall>& Fixtures() const { return m_fixtures; }
        const auto& WallSeams() const { return m_wallSeams; }
#if defined(_DEBUG)
        const std::vector<Wall>& CollisionOnlyBoxes() const { return m_collisionOnly; }
#endif
        const auto& CeilingLights() const { return m_ceilingLights; }
        const glm::vec3& SpawnPosition() const { return m_spawnPosition; }
        const auto& BatteryPositions() const { return m_batteryPositions; }
        const auto& LeverPositions() const { return m_leverPositions; }
        const auto& NotePositions() const { return m_notePositions; }
        void OpenExit() { m_exitDoor.Open(); }
        void ResetExit() { m_exitDoor.Reset(); }
        bool IsExitOpen() const { return m_exitDoor.IsOpen(); }
        glm::vec3 ExitDoorCenter() const;
        std::array<Wall, 2> ExitDoorPanels() const;

    private:
        struct WalkSurface
        {
            glm::vec2 min;
            glm::vec2 max;
            float southY;
            float northY;
        };

        std::vector<Wall> m_walls;
        // 바닥, 천장, 안내 표식은 수평 이동의 충돌 대상과 분리한다.
        std::vector<Wall> m_surfaces;
        std::vector<Wall> m_fixtures;
        std::vector<Wall> m_collisionOnly;
        std::vector<WalkSurface> m_walkSurfaces;
        std::vector<RoomDesc> m_corridors;
        std::array<RoomWallSeams, LobbyBalconyIndex + 1> m_wallSeams;
        std::array<CeilingLight, CeilingLightCount> m_ceilingLights{};
        glm::vec3 m_spawnPosition{ 0.0f, config::PlayerEyeHeight, -2.0f };
        std::array<glm::vec3, config::BatteryPickupCount> m_batteryPositions{};
        std::array<glm::vec3, config::LeverCount> m_leverPositions{};
        std::array<glm::vec3, config::NoteCount> m_notePositions{};

        ExitDoor m_exitDoor;

        void AddRoom(const RoomDesc& room, const std::vector<DoorwayDesc>& doors = {}, bool addWallTrim = false);
        void AddCorridor(const RoomDesc& room, const std::vector<DoorwayDesc>& doors, bool addWallTrim = false);
        void AddLobbyWing();
        void AddCeilingFixture(const RoomDesc& room, float zOffset = 0.0f, SurfaceKind diffuserKind = SurfaceKind::Plain,
                               const RoomDesc* adjoiningRoom = nullptr);
        void AddFloor(glm::vec2 min, glm::vec2 max, float y, const glm::vec3& color, SurfaceKind kind = SurfaceKind::Plain);
    };
}
