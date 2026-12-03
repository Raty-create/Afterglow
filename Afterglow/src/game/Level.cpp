#include "game/Level.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ag
{
    namespace
    {
        constexpr float ResearchWallHeight = 3.0f;
        constexpr float LobbyFloorY = -4.2f; // 기존 연구동 높이 Y=0은 2층이다.
        constexpr float FrontDoorX = 4.5f;
        constexpr float FrontDoorZ = -25.0f;
        constexpr float FrontDoorWidth = 4.0f;
        constexpr float FrontDoorHeight = 3.15f;
        constexpr float LobbyWest = -8.0f;
        constexpr float LobbyEast = 17.0f;
        constexpr float LobbyNorth = -3.0f;
        constexpr float LobbyHeight = 8.75f;
        constexpr float LobbyBalconyY = 0.0f;
        constexpr float LobbyBalconyRearZ = -21.8f;
        const glm::vec3 FloorColor{ 0.24f, 0.28f, 0.30f };
        const glm::vec3 CeilingColor{ 0.68f, 0.70f, 0.69f };
        const glm::vec3 BaseboardColor{ 0.13f, 0.14f, 0.15f };
        constexpr float BaseboardHeight = 0.10f;
        constexpr float BaseboardDepth = 0.02f;
        const glm::vec3 CeilingMoldingColor{ 0.22f, 0.235f, 0.25f };
        constexpr float CeilingMoldingHeight = 0.06f;
        constexpr float CeilingMoldingDepth = 0.025f;
        const RoomDesc MainHall{ { 0.0f, 24.0f }, { 3.0f, 42.0f }, ResearchWallHeight, { 0.42f, 0.49f, 0.51f } };
        const RoomDesc ServiceHall{ { 12.75f, 24.0f }, { 2.5f, 42.0f }, ResearchWallHeight, { 0.33f, 0.38f, 0.40f } };
        const RoomDesc StartRoom{ { 0.0f, 0.0f }, { 6.0f, 6.0f }, ResearchWallHeight };
        const RoomDesc MaterialStorage{ { 18.0f, 18.0f }, { 8.0f, 10.0f }, ResearchWallHeight, { 0.47f, 0.44f, 0.37f } };
        const RoomDesc Instrumentation{ { 18.0f, 29.5f }, { 8.0f, 13.0f }, ResearchWallHeight, { 0.50f, 0.57f, 0.55f } };
        const RoomDesc ResearchLab{ { 6.5f, 9.0f }, { 10.0f, 8.0f }, ResearchWallHeight, { 0.57f, 0.63f, 0.60f } };
        const RoomDesc EquipmentRoom{ { 6.5f, 21.5f }, { 10.0f, 7.0f }, ResearchWallHeight, { 0.46f, 0.45f, 0.41f } };
        const RoomDesc OpticsLab{ { 6.5f, 31.5f }, { 10.0f, 7.0f }, ResearchWallHeight, { 0.45f, 0.49f, 0.53f } };
        const RoomDesc UtilitiesRoom{ { 6.5f, 41.0f }, { 10.0f, 6.0f }, ResearchWallHeight, { 0.42f, 0.43f, 0.39f } };
        const RoomDesc RecordsRoom{ { -5.0f, 11.5f }, { 7.0f, 7.0f }, ResearchWallHeight, { 0.51f, 0.47f, 0.40f } };
        const RoomDesc PrepRoom{ { -5.0f, 21.0f }, { 7.0f, 6.0f }, ResearchWallHeight, { 0.43f, 0.51f, 0.54f } };
        const RoomDesc ComputingRoom{ { -5.0f, 31.5f }, { 7.0f, 9.0f }, ResearchWallHeight, { 0.45f, 0.48f, 0.54f } };
        const RoomDesc Workshop{ { -5.0f, 40.5f }, { 7.0f, 9.0f }, ResearchWallHeight, { 0.50f, 0.47f, 0.40f } };
        const RoomDesc DiningRoom{ { 22.0f, -7.0f }, { 10.0f, 20.0f }, 3.0f, { 0.58f, 0.59f, 0.49f } };
        const RoomDesc ExhibitionRoom{ { -14.0f, -12.5f }, { 12.0f, 15.0f }, 3.0f, { 0.58f, 0.54f, 0.47f } };
        const RoomDesc Kitchen{ { 19.0f, 7.75f }, { 10.0f, 9.5f }, 3.0f, { 0.50f, 0.56f, 0.55f } };
        const RoomDesc MainLobby{ { FrontDoorX, (FrontDoorZ + LobbyNorth) * 0.5f },
            { LobbyEast - LobbyWest, LobbyNorth - FrontDoorZ }, LobbyHeight, { 0.62f, 0.61f, 0.55f }, LobbyFloorY };
        constexpr RoomMaterials ConnectorMaterials{ SurfaceKind::ConnectorFloor, SurfaceKind::ConnectorWall, SurfaceKind::ConnectorCeiling };
        const RoomDesc LobbyLink{ { 5.5f, 0.0f }, { 4.0f, 6.0f }, 3.0f, { 0.48f, 0.53f, 0.52f }, 0.0f, ConnectorMaterials };
        const RoomDesc MainHallLink{ { 4.5f, 4.0f }, { 6.0f, 2.0f }, 3.0f, LobbyLink.wallColor, 0.0f, ConnectorMaterials };
        const std::array<const RoomDesc*, Level::TexturedRoomCount> TexturedRooms{
            &StartRoom, &MaterialStorage, &Instrumentation, &ResearchLab, &EquipmentRoom, &OpticsLab, &UtilitiesRoom,
            &RecordsRoom, &PrepRoom, &ComputingRoom, &Workshop, &DiningRoom, &ExhibitionRoom, &Kitchen, &MainLobby
        };

        std::size_t TexturedRoomIndex(const RoomDesc& room)
        {
            // 연결로의 두 구간은 같은 데칼과 벽 접합부를 공유한다.
            const auto entry = std::find(TexturedRooms.begin(), TexturedRooms.end(), &room);
            return static_cast<std::size_t>(entry - TexturedRooms.begin());
        }

        glm::vec3 LeverOnNorthWall(const RoomDesc& room, float x)
        {
            constexpr float mountHeight = 1.25f;
            constexpr float mountDepth = 0.12f;
            constexpr float faceOffset = Level::WallThickness * 0.5f + mountDepth;
            return { x, room.floorY + mountHeight, room.center.y + room.size.y * 0.5f - faceOffset };
        }

        bool IsPositive(float value)
        {
            return std::isfinite(value) && value > 0.0f;
        }

        Level::RoomBounds BoundsOf(const RoomDesc& room)
        {
            const glm::vec2 min = room.center - room.size * 0.5f;
            const glm::vec2 max = room.center + room.size * 0.5f;
            return { { min.x, room.floorY, min.y }, { max.x, room.floorY + room.height, max.y } };
        }
    }

    std::array<Level::RoomBounds, 2> Level::ResearchCorridorBounds()
    {
        return { BoundsOf(MainHall), BoundsOf(ServiceHall) };
    }

    std::array<Level::RoomBounds, Level::TexturedRoomCount> Level::TexturedRoomBounds()
    {
        // 재질 배열의 방 순서와 일치한다.
        std::array<RoomBounds, TexturedRoomCount> bounds;
        std::transform(TexturedRooms.begin(), TexturedRooms.end(), bounds.begin(),
            [](const RoomDesc* room) { return BoundsOf(*room); });
        return bounds;
    }

    std::array<Level::HorizontalDecal, 23> Level::ResearchFloorDecals()
    {
        using Material = DecalMaterial;
        return {{
            { { 0.30f, 4.65f }, { 1.70f, 1.10f }, 68.0f, 0.63f, Material::Abrasion },
            { { -0.35f, 19.0f }, { 1.85f, 1.20f }, 82.0f, 0.65f, Material::Abrasion },
            { { 0.25f, 26.7f }, { 1.30f, 0.95f }, 63.0f, 0.56f, Material::Abrasion },
            { { 1.00f, 33.6f }, { 0.69f, 0.69f }, -25.0f, 0.61f, Material::Ring },
            { { -0.91f, 42.4f }, { 0.96f, 0.85f }, -22.0f, 0.70f, Material::Pitting },
            { { 12.65f, 10.8f }, { 1.50f, 1.08f }, 77.0f, 0.67f, Material::Abrasion },
            { { 12.61f, 21.0f }, { 1.65f, 1.12f }, -65.0f, 0.73f, Material::Abrasion },
            { { 13.29f, 34.7f }, { 1.27f, 1.46f }, 9.0f, 0.84f, Material::Corrosion },
            { { 12.15f, 37.6f }, { 1.48f, 1.17f }, 119.0f, 0.77f, Material::Runoff },
            { { 0.33f, 7.1f }, { 1.60f, 1.25f }, -18.0f, 0.86f, Material::Blood },
            { { -0.47f, 23.6f }, { 0.90f, 0.74f }, 48.0f, 0.68f, Material::Blood },
            { { 0.20f, 38.3f }, { 1.70f, 1.15f }, -63.0f, 0.82f, Material::Blood },
            { { 12.62f, 13.9f }, { 1.40f, 1.10f }, 60.0f, 0.86f, Material::Blood },
            { { 13.10f, 27.2f }, { 0.90f, 0.70f }, -28.0f, 0.72f, Material::Blood },
            { { 12.55f, 40.7f }, { 1.70f, 1.35f }, 20.0f, 0.88f, Material::Blood },
            { { -1.22f, 29.0f }, { 2.45f, 0.95f }, -90.0f, 0.58f, Material::FloorGrimeEdge },
            { { -0.83f, 15.8f }, { 1.10f, 1.28f }, 24.0f, 0.48f, Material::FloorGrimePatch },
            { { 0.12f, 13.6f }, { 1.30f, 1.60f }, 129.0f, 0.60f, Material::FloorGrimeTrace },
            { { 13.72f, 32.4f }, { 2.65f, 0.88f }, 90.0f, 0.70f, Material::FloorGrimeEdge },
            { { 13.26f, 43.1f }, { 1.18f, 1.52f }, -22.0f, 0.70f, Material::FloorGrimePatch },
            { { 12.58f, 18.4f }, { 1.05f, 1.65f }, 140.0f, 0.56f, Material::FloorGrimeTrace },
            { { -1.21f, 5.65f }, { 1.90f, 0.81f }, -88.0f, 0.66f, Material::FloorGrimeEdge },
            { { 11.78f, 17.05f }, { 2.15f, 0.89f }, -97.0f, 0.72f, Material::FloorGrimeEdge }
        }};
    }

    std::array<Level::HorizontalDecal, 12> Level::ResearchCeilingDecals()
    {
        using Material = DecalMaterial;
        const auto alongWall = [](const RoomDesc& room, float side, float z, glm::vec2 size, float opacity)
        {
            constexpr float darkEdgeV = 0.26f;
            const float inset = (0.5f - darkEdgeV) * size.y;
            const float x = room.center.x + side * ((room.size.x - WallThickness) * 0.5f - inset);
            return HorizontalDecal{ { x, z }, size, -side * 90.0f, opacity, Material::WallGrimeUpper };
        };

        return {{
            alongWall(MainHall, -1.0f,  6.6f, { 2.45f, 0.95f }, 0.53f),
            alongWall(MainHall,  1.0f,  6.7f, { 1.63f, 0.81f }, 0.52f),
            alongWall(MainHall, -1.0f, 15.6f, { 2.14f, 0.80f }, 0.49f),
            alongWall(MainHall,  1.0f, 36.6f, { 1.86f, 0.92f }, 0.47f),
            alongWall(ServiceHall,  1.0f, 10.4f, { 2.30f, 0.89f }, 0.59f),
            alongWall(ServiceHall, -1.0f, 17.8f, { 2.66f, 0.97f }, 0.67f),
            alongWall(ServiceHall, -1.0f, 24.6f, { 1.86f, 0.88f }, 0.65f),
            alongWall(ServiceHall,  1.0f, 38.7f, { 2.52f, 1.06f }, 0.72f),
            { { -0.16f, 11.86f }, { 1.68f, 1.36f }, 49.0f, 0.36f, Material::DampDiscoloration },
            { {  0.26f, 26.98f }, { 1.35f, 1.64f }, -32.0f, 0.34f, Material::WallGrime },
            { { 12.81f, 24.34f }, { 1.43f, 1.75f }, 14.0f, 0.45f, Material::WallGrime },
            { { 12.76f, 41.69f }, { 1.90f, 1.05f }, 61.0f, 0.49f, Material::DampDiscoloration }
        }};
    }

    std::array<Level::WallDecal, 19> Level::ResearchWallDecals()
    {
        const auto wallX = [](const RoomDesc& room, float side)
        {
            return room.center.x + side * (room.size.x - WallThickness) * 0.5f;
        };
        const auto placeBelowMolding = [&](const RoomDesc& room, float side, float z, glm::vec2 size, float opacity,
            DecalMaterial material = DecalMaterial::WaterLeak, float stainStartV = 0.075f)
        {
            // 투명한 위쪽 여백 뒤에서 얼룩이 짙어지는 행을 몰딩 아랫면에 맞춘다.
            const float moldingBottom = room.floorY + room.height - CeilingMoldingHeight;
            const float y = moldingBottom - (0.5f - stainStartV) * size.y;
            return WallDecal{ { wallX(room, side), y, z }, size, opacity, material };
        };
        const auto placeAboveBaseboard = [&](const RoomDesc& room, float side, float z, glm::vec2 size, float opacity,
            DecalMaterial material = DecalMaterial::DampDiscoloration, float stainBottomV = 0.80f)
        {
            // 흐려지는 가장자리 대신 불투명한 부분이 걸레받이 윗선에 닿게 한다.
            const float y = room.floorY + BaseboardHeight + (stainBottomV - 0.5f) * size.y;
            return WallDecal{ { wallX(room, side), y, z }, size, opacity, material };
        };
        return {{
            placeBelowMolding(MainHall, -1.0f, 6.6f, { 1.43f, 2.55f }, 0.70f),
            placeBelowMolding(MainHall, 1.0f, 36.6f, { 1.11f, 2.06f }, 0.57f),
            placeBelowMolding(ServiceHall, 1.0f, 10.4f, { 1.35f, 2.50f }, 0.79f),
            placeBelowMolding(ServiceHall, -1.0f, 24.6f, { 1.78f, 2.18f }, 0.83f),
            placeBelowMolding(ServiceHall, 1.0f, 38.7f, { 1.62f, 2.63f }, 0.90f),
            placeAboveBaseboard(MainHall, -1.0f, 6.8f, { 2.40f, 0.80f }, 0.64f),
            placeAboveBaseboard(MainHall, 1.0f, 36.8f, { 2.70f, 0.90f }, 0.50f),
            placeAboveBaseboard(ServiceHall, 1.0f, 10.9f, { 2.16f, 0.72f }, 0.72f),
            placeAboveBaseboard(ServiceHall, -1.0f, 24.6f, { 2.85f, 0.95f }, 0.86f),
            placeAboveBaseboard(ServiceHall, 1.0f, 39.0f, { 3.15f, 1.05f }, 0.92f),
            placeBelowMolding(MainHall, -1.0f, 15.6f, { 1.60f, 0.96f }, 0.50f, DecalMaterial::WallGrimeUpper, 0.26f),
            placeAboveBaseboard(MainHall, -1.0f, 29.0f, { 2.24f, 0.94f }, 0.56f, DecalMaterial::WallGrimeLower, 0.69f),
            { { wallX(MainHall, 1.0f), 1.75f, 17.0f }, { 1.34f, 1.50f }, 0.47f, DecalMaterial::WallGrimeTrail },
            placeBelowMolding(ServiceHall, -1.0f, 17.8f, { 1.70f, 1.04f }, 0.67f, DecalMaterial::WallGrimeUpper, 0.26f),
            placeAboveBaseboard(ServiceHall, 1.0f, 32.4f, { 2.46f, 1.02f }, 0.72f, DecalMaterial::WallGrimeLower, 0.69f),
            { { wallX(ServiceHall, -1.0f), 1.86f, 35.9f }, { 1.45f, 1.67f }, 0.62f, DecalMaterial::WallGrimeTrail },
            { { wallX(ServiceHall, 1.0f), 1.27f, 43.2f }, { 1.68f, 2.24f }, 0.71f, DecalMaterial::WallGrime },
            { { wallX(MainHall, 1.0f), 1.49f, 6.65f }, { 1.94f, 2.35f }, 0.61f, DecalMaterial::WallGrime },
            { { wallX(ServiceHall, -1.0f), 1.43f, 17.00f }, { 1.93f, 2.39f }, 0.67f, DecalMaterial::WallGrime }
        }};
    }

    std::array<Level::HorizontalDecal, 7> Level::StartRoomFloorDecals()
    {
        using Material = DecalMaterial;
        return {{
            { { -1.12f, -0.98f }, { 1.60f, 1.02f }, 24.0f, 0.54f, Material::FloorGrimeTrace },
            { { 0.37f, 2.28f }, { 1.45f, 1.18f }, -32.0f, 0.49f, Material::FloorGrimePatch },
            { { 2.68f, 1.31f }, { 2.10f, 0.88f }, 90.0f, 0.59f, Material::FloorGrimeEdge },
            { { -2.67f, 1.20f }, { 2.46f, 0.92f }, -90.0f, 0.67f, Material::FloorGrimeEdge },
            { { 0.95f, -2.64f }, { 2.58f, 1.00f }, 0.0f, 0.70f, Material::FloorGrimeEdge },
            { { 1.71f, -1.21f }, { 1.52f, 1.26f }, 37.0f, 0.58f, Material::FloorGrimePatch },
            { { -0.64f, 1.61f }, { 0.82f, 1.03f }, -24.0f, 0.51f, Material::Blood }
        }};
    }

    std::array<Level::HorizontalDecal, 7> Level::StartRoomCeilingDecals()
    {
        using Material = DecalMaterial;
        return {{
            { { -2.67f, -1.47f }, { 2.06f, 0.98f }, 90.0f, 0.56f, Material::WallGrimeUpper },
            { { 2.69f, 1.43f }, { 1.75f, 0.89f }, -90.0f, 0.40f, Material::WallGrimeUpper },
            { { 0.62f, -0.62f }, { 1.64f, 1.04f }, 38.0f, 0.31f, Material::DampDiscoloration },
            { { -0.65f, -2.68f }, { 2.85f, 1.00f }, 180.0f, 0.61f, Material::WallGrimeUpper },
            { { -2.15f, 2.66f }, { 1.65f, 0.98f }, 0.0f, 0.61f, Material::WallGrimeUpper },
            { { 0.50f, 1.56f }, { 2.03f, 1.35f }, -32.0f, 0.43f, Material::WallGrime },
            { { 2.67f, -1.23f }, { 1.98f, 0.91f }, -90.0f, 0.53f, Material::WallGrimeUpper }
        }};
    }

    std::array<Level::WallDecal, 11> Level::StartRoomWallDecals()
    {
        using Material = DecalMaterial;
        const float innerX = (StartRoom.size.x - WallThickness) * 0.5f;
        const float innerZ = (StartRoom.size.y - WallThickness) * 0.5f;
        const float floor = StartRoom.floorY;
        const float ceiling = floor + StartRoom.height;
        const float linkJambX = MainHall.center.x + MainHall.size.x * 0.5f;
        return {{
            { { -innerX, ceiling - 0.85f, -1.47f }, { 1.32f, 2.00f }, 0.64f, Material::WaterLeak },
            { { innerX, floor + 0.28f, 1.31f }, { 2.12f, 0.93f }, 0.64f, Material::DampDiscoloration },
            { { 0.78f, floor + 1.08f, -innerZ }, { 1.54f, 1.39f }, 0.44f, Material::WallGrime },
            // 입구 오른쪽 누수는 연결로 쪽으로 접히는 면에도 같은 좌표로 투영한다.
            { { linkJambX + 0.10f, ceiling - 0.36f, innerZ }, { 2.52f, 1.90f }, 0.64f, Material::WallGrimeUpper },
            { { -innerX, floor + 0.32f, 1.20f }, { 2.62f, 1.09f }, 0.70f, Material::WallGrimeLower },
            { { -innerX, ceiling - 0.51f, 1.96f }, { 1.53f, 1.36f }, 0.49f, Material::WallGrimeTrail },
            { { innerX, ceiling - 0.92f, -1.23f }, { 1.31f, 2.16f }, 0.62f, Material::WaterLeak },
            { { -0.65f, ceiling - 0.43f, -innerZ }, { 2.30f, 1.30f }, 0.63f, Material::WallGrimeUpper },
            { { 0.95f, floor + 0.24f, -innerZ }, { 2.54f, 0.80f }, 0.70f, Material::DampDiscoloration },
            { { -2.15f, ceiling - 0.67f, innerZ }, { 1.24f, 1.58f }, 0.56f, Material::WaterLeak },
            { { linkJambX + 0.10f, floor + 0.26f, innerZ }, { 2.68f, 0.94f }, 0.60f, Material::DampDiscoloration }
        }};
    }

    std::array<Level::RoomDecals, Level::ConnectorRoomIndex + 1> Level::RoomSurfaceDecals()
    {
        using Material = DecalMaterial;
        using Side = WallSide;
        struct SeamStain
        {
            const RoomDesc& room;
            WallSide side;
            float offset;
            float width;
            float opacity;
            Material upperMaterial;
        };
        const SeamStain stains[] = {
            { MaterialStorage, Side::South, -1.5f, 2.9f, 0.68f, Material::WaterLeak },
            { MaterialStorage, Side::East, 2.2f, 2.1f, 0.51f, Material::WallGrimeUpper },
            { Instrumentation, Side::North, -1.8f, 2.5f, 0.50f, Material::WallGrimeTrail },
            { ResearchLab, Side::West, 2.6f, 2.2f, 0.59f, Material::WaterLeak },
            { ResearchLab, Side::North, 1.6f, 2.65f, 0.60f, Material::WallGrimeTrail },
            { EquipmentRoom, Side::East, -2.0f, 2.4f, 0.64f, Material::WallGrimeUpper },
            { OpticsLab, Side::North, 2.8f, 2.3f, 0.50f, Material::WallGrimeTrail },
            { UtilitiesRoom, Side::South, 2.5f, 3.2f, 0.77f, Material::WaterLeak },
            { UtilitiesRoom, Side::North, -2.25f, 2.5f, 0.65f, Material::WallGrimeUpper },
            { RecordsRoom, Side::South, 1.2f, 2.7f, 0.59f, Material::WallGrimeTrail },
            { PrepRoom, Side::South, 1.6f, 2.5f, 0.54f, Material::WallGrimeUpper },
            { ComputingRoom, Side::North, 0.8f, 2.8f, 0.59f, Material::WaterLeak },
            { Workshop, Side::East, -2.7f, 2.9f, 0.73f, Material::WaterLeak },
            { Workshop, Side::North, -0.8f, 2.3f, 0.61f, Material::WallGrimeTrail },
            { DiningRoom, Side::East, 2.9f, 3.5f, 0.62f, Material::WallGrimeTrail },
            { DiningRoom, Side::South, 1.2f, 3.0f, 0.52f, Material::WallGrimeUpper },
            { ExhibitionRoom, Side::South, 3.3f, 3.2f, 0.53f, Material::WaterLeak },
            { ExhibitionRoom, Side::West, 2.8f, 3.1f, 0.56f, Material::WallGrimeTrail },
            { Kitchen, Side::North, -1.9f, 3.5f, 0.73f, Material::WaterLeak },
            { MainLobby, Side::South, 5.3f, 4.4f, 0.66f, Material::WaterLeak },
            { MainLobby, Side::West, 4.2f, 4.8f, 0.59f, Material::WallGrimeTrail },
            { MainLobby, Side::East, -3.6f, 4.6f, 0.58f, Material::WallGrimeUpper },
            { MainLobby, Side::North, -5.4f, 3.8f, 0.52f, Material::WaterLeak },
            { LobbyLink, Side::East, 0.65f, 2.8f, 0.67f, Material::WaterLeak },
            { MainHallLink, Side::North, -0.9f, 2.5f, 0.59f, Material::WallGrimeTrail },
        };

        std::array<RoomDecals, ConnectorRoomIndex + 1> decals;

        for (const auto& stain : stains)
        {
            const auto& room = stain.room;
            auto& roomDecals = decals[TexturedRoomIndex(room)];
            const bool alongX = stain.side == Side::North || stain.side == Side::South;
            const float inward = stain.side == Side::North || stain.side == Side::East ? -1.0f : 1.0f;
            const glm::vec2 normal = alongX ? glm::vec2(0.0f, inward) : glm::vec2(inward, 0.0f);
            const float wallDepth = alongX ? room.size.y : room.size.x;
            const glm::vec2 alongWall = alongX ? glm::vec2(stain.offset, 0.0f) : glm::vec2(0.0f, stain.offset);
            const glm::vec2 seam = room.center + alongWall - normal * ((wallDepth - WallThickness) * 0.5f);
            const float angle = alongX ? (inward > 0.0f ? 0.0f : 180.0f) : -90.0f * inward;
            const float ceilingY = room.floorY + room.height;
            const bool tallLobby = &room == &MainLobby;
            const float floorDepth = tallLobby ? 1.65f : 1.05f;
            const float ceilingDepth = tallLobby ? 1.9f : 1.1f;
            const float lowerHeight = tallLobby ? 1.7f : 1.0f;
            const bool leak = stain.upperMaterial == Material::WaterLeak;
            const float upperHeight = tallLobby ? 3.9f : (leak ? 2.15f : 1.65f);
            // 알파가 짙어지는 행을 실제 접합부에 맞춰 투명한 여백이 드러나지 않게 한다.
            const glm::vec2 floorCenter = seam + normal * (floorDepth * (0.5f - 0.40f));
            const glm::vec2 ceilingCenter = seam + normal * (ceilingDepth * (0.5f - 0.31f));
            const float upperStart = leak ? 0.11f : (stain.upperMaterial == Material::WallGrimeUpper ? 0.31f : 0.35f);

            // 같은 벽 위치에서 바닥의 때, 벽 하단 습기, 천장의 누수를 이어 붙인다.
            roomDecals.floor.push_back({ { floorCenter.x, room.floorY, floorCenter.y },
                { stain.width, floorDepth }, angle, stain.opacity, Material::FloorGrimeEdge });
            roomDecals.ceiling.push_back({ { ceilingCenter.x, ceilingY, ceilingCenter.y },
                { stain.width, ceilingDepth }, angle + 180.0f, stain.opacity * 0.91f, Material::WallGrimeUpper });
            roomDecals.walls.push_back({ { seam.x, room.floorY + lowerHeight * 0.28f, seam.y },
                { stain.width, lowerHeight }, 0.0f, stain.opacity, Material::DampDiscoloration, normal });
            roomDecals.walls.push_back({ { seam.x, ceilingY - upperHeight * (0.5f - upperStart), seam.y },
                { stain.width * 0.83f, upperHeight }, 0.0f, stain.opacity, stain.upperMaterial, normal });
        }

        const struct FloorStain
        {
            const RoomDesc& room;
            HorizontalDecal decal;
            float elevation = 0.0f;
        } floorStains[] = {
            { MaterialStorage, { { 16.3f, 17.6f }, { 2.3f, 1.35f }, 19.0f, 0.60f, Material::FloorGrimePatch } },
            { MaterialStorage, { { 17.45f, 14.2f }, { 1.4f, 0.95f }, 24.0f, 0.66f, Material::Abrasion } },
            { Instrumentation, { { 17.7f, 28.5f }, { 2.2f, 1.55f }, 61.0f, 0.73f, Material::BloodLarge } },
            { Instrumentation, { { 17.9f, 34.0f }, { 1.1f, 0.9f }, -15.0f, 0.59f, Material::Ring } },
            { ResearchLab, { { 5.4f, 9.3f }, { 2.3f, 1.65f }, 18.0f, 0.78f, Material::BloodLarge } },
            { EquipmentRoom, { { 8.7f, 21.5f }, { 2.2f, 1.1f }, -26.0f, 0.55f, Material::FloorGrimeTrace } },
            { OpticsLab, { { 7.2f, 31.55f }, { 1.9f, 1.35f }, -48.0f, 0.64f, Material::BloodLarge } },
            { UtilitiesRoom, { { 5.3f, 40.0f }, { 2.4f, 1.6f }, 34.0f, 0.66f, Material::FloorGrimePatch } },
            { UtilitiesRoom, { { 7.45f, 40.3f }, { 1.65f, 1.05f }, 75.0f, 0.74f, Material::Corrosion } },
            { RecordsRoom, { { -3.2f, 11.8f }, { 1.5f, 1.0f }, 13.0f, 0.52f, Material::FloorGrimeTrace } },
            { PrepRoom, { { -3.1f, 21.4f }, { 1.55f, 1.3f }, -41.0f, 0.54f, Material::FloorGrimePatch } },
            { ComputingRoom, { { -3.8f, 31.1f }, { 1.9f, 1.2f }, 36.0f, 0.57f, Material::FloorGrimeTrace } },
            { Workshop, { { -4.0f, 40.55f }, { 2.2f, 1.7f }, -19.0f, 0.75f, Material::BloodLarge } },
            { Workshop, { { -4.45f, 43.25f }, { 1.65f, 1.0f }, 48.0f, 0.70f, Material::Abrasion } },
            { DiningRoom, { { 21.9f, -10.8f }, { 3.3f, 1.5f }, 72.0f, 0.62f, Material::FloorGrimeTrace } },
            { ExhibitionRoom, { { -11.3f, -11.6f }, { 2.7f, 1.55f }, -16.0f, 0.50f, Material::FloorGrimePatch } },
            { Kitchen, { { 19.6f, 7.45f }, { 2.05f, 1.55f }, -31.0f, 0.76f, Material::BloodLarge } },
            { Kitchen, { { 21.35f, 10.35f }, { 1.9f, 1.0f }, 84.0f, 0.71f, Material::Runoff } },
            { LobbyLink, { { 5.4f, 1.65f }, { 1.85f, 1.35f }, 71.0f, 0.70f, Material::BloodLarge } },
            { MainHallLink, { { 2.45f, 4.12f }, { 1.65f, 1.15f }, 10.0f, 0.62f, Material::FloorGrimeTrace } },
            { MainLobby, { { 4.45f, -22.65f }, { 3.25f, 2.1f }, -24.0f, 0.76f, Material::BloodLarge } },
            { MainLobby, { { 10.5f, -16.2f }, { 3.9f, 1.8f }, 29.0f, 0.54f, Material::FloorGrimePatch } },
            { MainLobby, { { -6.45f, -14.9f }, { 2.8f, 1.2f }, 69.0f, 0.60f, Material::FloorGrimeTrace }, -LobbyFloorY },
            { MainLobby, { { 15.7f, -14.1f }, { 2.7f, 1.3f }, 91.0f, 0.59f, Material::FloorGrimeEdge }, -LobbyFloorY },
        };
        for (const auto& stain : floorStains)
        {
            const auto& decal = stain.decal;
            decals[TexturedRoomIndex(stain.room)].floor.push_back({ { decal.center.x, stain.room.floorY + stain.elevation, decal.center.y },
                decal.size, decal.rotationDegrees, decal.opacity, decal.material });
        }
        return decals;
    }

    void Level::Initialize()
    {
        m_walls.clear();
        m_surfaces.clear();
        m_fixtures.clear();
        m_collisionOnly.clear();
        m_walkSurfaces.clear();
        m_corridors.clear();
        m_wallSeams = {};

        // 연구실과 장비실 양쪽에 문을 두어 주 복도와 서비스 복도를 연결한다.
        // 서쪽 기록실과 준비실은 주 복도에서 들어가는 지원 공간이다.
        constexpr float wallHeight = ResearchWallHeight;
        constexpr float doorHeight = 2.3f;
        constexpr float labDoorWidth = 2.0f;
        constexpr float supportDoorWidth = 1.6f;
        const auto& startRoom = StartRoom;
        const auto& mainHall = MainHall;
        const auto& serviceHall = ServiceHall;
        const auto& lab = ResearchLab;
        const auto& records = RecordsRoom;
        const auto& prep = PrepRoom;
        const auto& equipment = EquipmentRoom;
        const auto& optics = OpticsLab;
        const auto& utilities = UtilitiesRoom;
        const auto& computing = ComputingRoom;
        const auto& workshop = Workshop;
        const auto& stores = MaterialStorage;
        const auto& instrumentation = Instrumentation;
        constexpr float eastConnectorOffset = 1.5f;

        AddRoom(startRoom, { { WallSide::North, 0.0f, mainHall.size.x, mainHall.height } });
        AddCorridor(mainHall, {
            { WallSide::South, 0.0f, mainHall.size.x, mainHall.height },
            { WallSide::East, MainHallLink.center.y - mainHall.center.y, MainHallLink.size.y, MainHallLink.height },
            { WallSide::East, lab.center.y - mainHall.center.y, labDoorWidth, doorHeight },
            { WallSide::East, equipment.center.y - mainHall.center.y, labDoorWidth, doorHeight },
            { WallSide::East, optics.center.y - mainHall.center.y, labDoorWidth, doorHeight },
            { WallSide::East, utilities.center.y - mainHall.center.y, labDoorWidth, doorHeight },
            { WallSide::West, records.center.y - mainHall.center.y, supportDoorWidth, doorHeight },
            { WallSide::West, prep.center.y - mainHall.center.y, supportDoorWidth, doorHeight },
            { WallSide::West, computing.center.y - mainHall.center.y, supportDoorWidth, doorHeight },
            { WallSide::West, workshop.center.y - mainHall.center.y, supportDoorWidth, doorHeight }
        }, true);
        AddCorridor(serviceHall, {
            { WallSide::West, lab.center.y - serviceHall.center.y, labDoorWidth, doorHeight },
            { WallSide::West, equipment.center.y - serviceHall.center.y, labDoorWidth, doorHeight },
            { WallSide::West, optics.center.y - serviceHall.center.y, labDoorWidth, doorHeight },
            { WallSide::West, utilities.center.y - serviceHall.center.y, labDoorWidth, doorHeight },
            { WallSide::East, stores.center.y - serviceHall.center.y, labDoorWidth, doorHeight },
            { WallSide::East, instrumentation.center.y - serviceHall.center.y, labDoorWidth, doorHeight },
            { WallSide::East, 8.5f - serviceHall.center.y, 1.8f, doorHeight }
        }, true);

        const auto addCorridorCeilingFixtures = [&](const RoomDesc& corridor, int count, float spacing, int flickeringFixture,
            SurfaceKind activeDiffuser)
        {
            for (int i = 0; i < count; ++i)
            {
                const float zOffset = (i - (count - 1) * 0.5f) * spacing;
                AddCeilingFixture(corridor, zOffset, i == flickeringFixture ? activeDiffuser : SurfaceKind::Plain);
            }
        };
        addCorridorCeilingFixtures(mainHall, 8, 5.0f, 1, SurfaceKind::MainCorridorDiffuser);
        addCorridorCeilingFixtures(serviceHall, 7, 6.0f, 3, SurfaceKind::ServiceCorridorDiffuser);

        AddRoom(lab, { { WallSide::West, 0.0f, labDoorWidth, doorHeight },
                       { WallSide::East, 0.0f, labDoorWidth, doorHeight } });
        AddRoom(equipment, { { WallSide::West, 0.0f, labDoorWidth, doorHeight },
                             { WallSide::East, 0.0f, labDoorWidth, doorHeight } });
        AddRoom(records, { { WallSide::East, 0.0f, supportDoorWidth, doorHeight } });
        AddRoom(prep, { { WallSide::East, 0.0f, supportDoorWidth, doorHeight } });
        AddRoom(optics, { { WallSide::West, 0.0f, labDoorWidth, doorHeight },
                          { WallSide::East, 0.0f, labDoorWidth, doorHeight } });
        AddRoom(utilities, { { WallSide::West, 0.0f, labDoorWidth, doorHeight },
                             { WallSide::East, 0.0f, labDoorWidth, doorHeight } });
        AddRoom(computing, { { WallSide::East, 0.0f, supportDoorWidth, doorHeight },
                             { WallSide::North, 0.0f, supportDoorWidth, doorHeight } });
        AddRoom(workshop, { { WallSide::East, 0.0f, supportDoorWidth, doorHeight },
                            { WallSide::South, 0.0f, supportDoorWidth, doorHeight } });
        AddRoom(stores, { { WallSide::West, 0.0f, labDoorWidth, doorHeight },
                          { WallSide::North, eastConnectorOffset, supportDoorWidth, doorHeight } });
        AddRoom(instrumentation, { { WallSide::West, 0.0f, labDoorWidth, doorHeight },
                                   { WallSide::South, eastConnectorOffset, supportDoorWidth, doorHeight } });

        AddCeilingFixture(startRoom, 0.0f, SurfaceKind::StartRoomDiffuser);
        for (const RoomDesc* room : { &lab, &equipment, &optics, &utilities, &records, &prep, &computing, &stores })
            AddCeilingFixture(*room);
        AddCeilingFixture(instrumentation, 0.0f, SurfaceKind::InstrumentationDiffuser);
        AddCeilingFixture(workshop, 0.0f, SurfaceKind::WorkshopDiffuser);

        const glm::vec3 metal{ 0.35f, 0.38f, 0.37f };
        const glm::vec3 worktop{ 0.53f, 0.56f, 0.53f };
        const glm::vec3 filingCabinet{ 0.44f, 0.40f, 0.33f };
        const auto addBench = [&](float x, float z, float width, float depth,
                                  SurfaceKind worktopKind = SurfaceKind::Plain, SurfaceKind frameKind = SurfaceKind::Plain)
        {
            m_fixtures.push_back({ { x, 0.91f, z }, { width, 0.12f, depth }, worktop, worktopKind });
            for (float side : { -1.0f, 1.0f })
                m_fixtures.push_back({ { x + side * width * 0.36f, 0.425f, z },
                    { 0.16f, 0.85f, depth * 0.78f }, metal, frameKind });
        };
        addBench(-2.0f, -1.5f, 1.1f, 1.6f, SurfaceKind::DeskWorktop, SurfaceKind::DeskFrame);
        addBench(5.0f, 6.5f, 4.8f, 1.1f, SurfaceKind::ResearchWorkbenchWorktop, SurfaceKind::ResearchWorkbenchFrame);
        addBench(7.8f, 11.5f, 4.8f, 1.1f, SurfaceKind::ResearchWorkbenchWorktop, SurfaceKind::ResearchWorkbenchFrame);
        addBench(-4.8f, 13.8f, 2.2f, 0.8f, SurfaceKind::RecordsDeskWorktop, SurfaceKind::RecordsDeskFrame);
        addBench(-5.8f, 23.2f, 3.2f, 0.8f, SurfaceKind::PrepWorkbenchWorktop, SurfaceKind::PrepWorkbenchFrame);
        addBench(-6.8f, 28.7f, 2.4f, 0.9f, SurfaceKind::ComputingDeskWorktop, SurfaceKind::ComputingDeskFrame);
        addBench(-3.4f, 34.1f, 2.5f, 0.9f, SurfaceKind::ComputingDeskWorktop, SurfaceKind::ComputingDeskFrame);
        addBench(-6.8f, 42.7f, 2.4f, 1.0f, SurfaceKind::WorkshopWorkbenchWorktop, SurfaceKind::WorkshopWorkbenchFrame);
        addBench(5.1f, 29.4f, 4.4f, 0.9f, SurfaceKind::OpticsWorkbenchWorktop, SurfaceKind::OpticsWorkbenchFrame);
        addBench(7.9f, 33.8f, 4.0f, 1.0f, SurfaceKind::OpticsWorkbenchWorktop, SurfaceKind::OpticsWorkbenchFrame);
        addBench(16.2f, 26.1f, 2.9f, 0.9f,
            SurfaceKind::InstrumentationWorkbenchWorktop, SurfaceKind::InstrumentationWorkbenchFrame);
        addBench(20.1f, 33.9f, 2.7f, 0.9f,
            SurfaceKind::InstrumentationWorkbenchWorktop, SurfaceKind::InstrumentationWorkbenchFrame);
        m_fixtures.insert(m_fixtures.end(), {
            { { -7.75f, 1.05f, 9.7f }, { 0.7f, 2.1f, 2.3f }, filingCabinet,
                SurfaceKind::RecordsCabinetBody, SurfaceKind::RecordsCabinetFront, { 1.0f, 0.0f, 0.0f } },
            { { -7.75f, 1.05f, 13.3f }, { 0.7f, 2.1f, 2.3f }, filingCabinet,
                SurfaceKind::RecordsCabinetBody, SurfaceKind::RecordsCabinetFront, { 1.0f, 0.0f, 0.0f } },
            { { -7.7f, 0.95f, 19.4f }, { 0.8f, 1.9f, 1.6f }, metal,
                SurfaceKind::PrepCabinetBody, SurfaceKind::PrepCabinetFront, { 1.0f, 0.0f, 0.0f } },
            { { 7.8f, 1.05f, 19.2f }, { 3.2f, 2.1f, 0.9f }, metal,
                SurfaceKind::EquipmentCabinetBody, SurfaceKind::EquipmentCabinetFront, { 0.0f, 0.0f, 1.0f } },
            { { 4.2f, 1.05f, 23.7f }, { 3.2f, 2.1f, 0.9f }, metal,
                SurfaceKind::EquipmentCabinetBody, SurfaceKind::EquipmentCabinetFront, { 0.0f, 0.0f, -1.0f } },
            { { -7.7f, 1.05f, 33.4f }, { 0.7f, 2.1f, 2.4f }, metal,
                SurfaceKind::ComputingCabinetBody, SurfaceKind::ComputingCabinetFront, { 1.0f, 0.0f, 0.0f } },
            { { -2.35f, 1.05f, 43.6f }, { 0.8f, 2.1f, 1.7f }, metal,
                SurfaceKind::WorkshopCabinetBody, SurfaceKind::WorkshopCabinetFront, { -1.0f, 0.0f, 0.0f } },
            { { 8.4f, 1.15f, 39.2f }, { 3.0f, 2.3f, 0.95f }, metal,
                SurfaceKind::UtilitiesEquipmentBody, SurfaceKind::UtilitiesEquipmentNarrowFront, { 0.0f, 0.0f, 1.0f } },
            { { 4.7f, 1.15f, 42.8f }, { 4.0f, 2.3f, 1.1f }, metal,
                SurfaceKind::UtilitiesEquipmentBody, SurfaceKind::UtilitiesEquipmentWideFront, { 0.0f, 0.0f, -1.0f } },
            { { 20.95f, 1.0f, 15.5f }, { 0.8f, 2.0f, 2.7f }, filingCabinet,
                SurfaceKind::StorageCabinetBody, SurfaceKind::StorageCabinetWideFront, { -1.0f, 0.0f, 0.0f } },
            { { 20.95f, 1.0f, 20.5f }, { 0.8f, 2.0f, 2.7f }, filingCabinet,
                SurfaceKind::StorageCabinetBody, SurfaceKind::StorageCabinetWideFront, { -1.0f, 0.0f, 0.0f } },
            { { 15.1f, 1.0f, 21.5f }, { 1.2f, 2.0f, 1.8f }, filingCabinet,
                SurfaceKind::StorageCabinetBody, SurfaceKind::StorageCabinetCompactFront, { 1.0f, 0.0f, 0.0f } }
        });

        const glm::vec3 instrumentCase{ 0.44f, 0.46f, 0.45f };
        const glm::vec3 instrumentScreen{ 0.18f, 0.35f, 0.30f };
        const auto addInstrument = [&](float x, float z, float front, const std::array<SurfaceKind, 3>& materials)
        {
            const auto [caseKind, screenKind, dialKind] = materials;
            const glm::vec3 frontNormal{ 0.0f, 0.0f, front };
            m_fixtures.push_back({ { x, 1.18f, z }, { 0.68f, 0.42f, 0.34f }, instrumentCase, caseKind });
            m_surfaces.push_back({ { x - 0.09f, 1.21f, z + front * 0.175f },
                { 0.37f, 0.22f, 0.012f }, instrumentScreen, caseKind, screenKind, frontNormal });
            m_surfaces.push_back({ { x + 0.18f, 1.18f, z + front * 0.176f },
                { 0.07f, 0.07f, 0.014f }, { 0.62f, 0.53f, 0.34f }, caseKind, dialKind, frontNormal });
        };
        // 작업대 위의 계측기 전면은 각 방의 보행 통로를 향한다.
        constexpr std::array opticsMaterials{ SurfaceKind::OpticsInstrumentCase, SurfaceKind::OpticsInstrumentScreen,
                                              SurfaceKind::OpticsInstrumentDial };
        addInstrument(4.4f, 29.4f, 1.0f, opticsMaterials);
        addInstrument(6.1f, 29.4f, 1.0f, opticsMaterials);
        addInstrument(8.2f, 33.8f, -1.0f, opticsMaterials);
        constexpr std::array instrumentationMaterials{ SurfaceKind::InstrumentationInstrumentCase,
            SurfaceKind::InstrumentationInstrumentScreen, SurfaceKind::InstrumentationInstrumentDial };
        addInstrument(15.8f, 26.1f, 1.0f, instrumentationMaterials);
        addInstrument(16.7f, 26.1f, 1.0f, instrumentationMaterials);
        addInstrument(20.2f, 33.9f, -1.0f, instrumentationMaterials);

        const glm::vec3 monitorCase{ 0.26f, 0.29f, 0.31f };
        const auto addMonitor = [&](float x, float z, float front)
        {
            m_fixtures.push_back({ { x, 1.05f, z }, { 0.13f, 0.16f, 0.20f }, monitorCase, SurfaceKind::ComputingMonitorCase });
            m_fixtures.push_back({ { x, 1.32f, z }, { 0.63f, 0.38f, 0.10f }, monitorCase, SurfaceKind::ComputingMonitorCase });
            m_surfaces.push_back({ { x, 1.32f, z + front * 0.052f },
                { 0.55f, 0.30f, 0.008f }, { 0.17f, 0.28f, 0.36f },
                SurfaceKind::ComputingMonitorCase, SurfaceKind::ComputingMonitorScreen, { 0.0f, 0.0f, front } });
        };
        addMonitor(-7.35f, 28.7f, 1.0f);
        addMonitor(-6.40f, 28.7f, 1.0f);
        addMonitor(-3.4f, 34.1f, -1.0f);
        m_surfaces.push_back({ { 6.5f, 2.75f, 39.2f }, { 9.4f, 0.18f, 0.18f }, metal, SurfaceKind::UtilitiesOverheadDuct });
        m_surfaces.push_back({ { 6.5f, 2.75f, 39.55f }, { 9.4f, 0.18f, 0.18f }, worktop, SurfaceKind::UtilitiesOverheadRaceway });

        const glm::vec3 researchAccent{ 0.30f, 0.56f, 0.56f };
        const glm::vec3 serviceAccent{ 0.64f, 0.49f, 0.25f };
        const glm::vec3 supportAccent{ 0.41f, 0.48f, 0.61f };
        // 각 출입구 위의 구역 표식.
        const auto markDoor = [&](float x, float z, const glm::vec3& color)
        {
            m_surfaces.push_back({ { x, 2.54f, z }, { 0.04f, 0.18f, 1.45f }, color });
        };
        constexpr float markerInset = WallThickness * 0.5f + 0.022f;
        const float mainEastMarkerX = mainHall.center.x + mainHall.size.x * 0.5f - markerInset;
        const float mainWestMarkerX = mainHall.center.x - mainHall.size.x * 0.5f + markerInset;
        const float serviceEastMarkerX = serviceHall.center.x + serviceHall.size.x * 0.5f - markerInset;
        for (float z : { lab.center.y, optics.center.y })
            markDoor(mainEastMarkerX, z, researchAccent);
        for (float z : { equipment.center.y, utilities.center.y })
            markDoor(mainEastMarkerX, z, serviceAccent);
        for (float z : { records.center.y, prep.center.y, computing.center.y, workshop.center.y })
            markDoor(mainWestMarkerX, z, supportAccent);
        markDoor(serviceEastMarkerX, stores.center.y, serviceAccent);
        markDoor(serviceEastMarkerX, instrumentation.center.y, researchAccent);

        m_batteryPositions = {{
            { 0.0f, 0.15f, 0.0f },
            { 6.8f, 0.15f, 10.15f },
            { -6.4f, 0.15f, 11.6f },
            { -5.2f, 0.15f, 21.3f },
            { 8.7f, 0.15f, 23.4f },
            { 6.8f, 0.15f, 32.7f },
            { 18.4f, 0.15f, 15.7f },
            { 8.6f, 0.15f, 40.3f }
        }};

        m_leverPositions[1] = LeverOnNorthWall(lab, 3.8f);
        m_leverPositions[2] = LeverOnNorthWall(utilities, 8.6f);

        m_notePositions = { {
            { -1.90f, 0.98f, -1.30f },    // 시작방 작업대
            { -4.80f, 0.98f, 13.65f },    // 기록실 책상
            { 17.30f, 0.98f, 26.38f }     // 계측실 작업대
        } };

        AddLobbyWing();
    }

    void Level::AddCeilingFixture(const RoomDesc& room, float zOffset, SurfaceKind diffuserKind, const RoomDesc* adjoiningRoom)
    {
        const Wall housing[] = {
            { { 0.0f, -0.025f, 0.0f }, { 0.40f, 0.050f, 1.22f }, { 0.21f, 0.23f, 0.22f } },
            { { 0.0f, -0.072f, 0.0f }, { 0.34f, 0.068f, 1.16f }, { 0.30f, 0.32f, 0.31f } },
            { { 0.0f, -0.097f, -0.545f }, { 0.34f, 0.048f, 0.11f }, { 0.24f, 0.26f, 0.25f } },
            { { 0.0f, -0.097f,  0.545f }, { 0.34f, 0.048f, 0.11f }, { 0.24f, 0.26f, 0.25f } }
        };
        const glm::vec3 mount{ room.center.x, room.floorY + room.height, room.center.y + zOffset };
        for (const auto& part : housing)
            m_surfaces.push_back({ mount + part.center, part.size, part.color, SurfaceKind::CeilingFixtureHousing });

        const glm::vec3 diffuserCenter = mount - glm::vec3(0.0f, 0.107f, 0.0f);
        const glm::vec3 diffuserSize{ 0.28f, 0.036f, 1.02f };
        const bool emitsLight = diffuserKind != SurfaceKind::Plain;
        m_surfaces.push_back({ diffuserCenter, diffuserSize, { 0.48f, 0.52f, 0.49f },
            emitsLight ? diffuserKind : SurfaceKind::CeilingFixtureDiffuser });
        if (emitsLight)
        {
            const auto index = static_cast<int>(diffuserKind) - static_cast<int>(SurfaceKind::MainCorridorDiffuser);
            const auto bounds = BoundsOf(room);
            m_ceilingLights[index] = { diffuserCenter - glm::vec3(0.0f, diffuserSize.y * 0.5f, 0.0f),
                bounds, adjoiningRoom ? BoundsOf(*adjoiningRoom) : bounds };
        }
    }

    void Level::AddFloor(glm::vec2 min, glm::vec2 max, float y, const glm::vec3& color, SurfaceKind kind)
    {
        const glm::vec2 center = (min + max) * 0.5f;
        const glm::vec2 size = max - min;
        m_surfaces.push_back({ { center.x, y - WallThickness * 0.5f, center.y },
            { size.x, WallThickness, size.y }, color, kind });
        m_walkSurfaces.push_back({ min, max, y, y });
    }

    void Level::AddLobbyWing()
    {
        constexpr float doorHeight = 2.3f;
        constexpr float balconyY = LobbyBalconyY;
        constexpr float balconyHeight = balconyY - LobbyFloorY;
        constexpr float diningKitchenDoorX = 19.75f;
        const glm::vec3 stone{ 0.42f, 0.44f, 0.43f };
        const glm::vec3 rail{ 0.37f, 0.40f, 0.39f };
        constexpr float railThickness = 0.10f;

        // 1층 정문과 2층 출입구를 하나의 높은 로비 벽에 뚫는다.
        AddRoom(MainLobby, {
            { WallSide::South, 0.0f, FrontDoorWidth, FrontDoorHeight },
            { WallSide::North, LobbyLink.center.x - FrontDoorX, LobbyLink.size.x, LobbyLink.height, balconyHeight },
            { WallSide::West, 2.0f, 2.4f, doorHeight, balconyHeight },
            { WallSide::East, 3.0f, 2.0f, doorHeight, balconyHeight }
        });
        const auto& exhibition = ExhibitionRoom;
        AddRoom(exhibition, {
            { WallSide::East, 0.5f, 2.4f, doorHeight } });
        m_leverPositions[0] = LeverOnNorthWall(exhibition, -13.0f);
        const auto& dining = DiningRoom;
        AddRoom(dining, {
            { WallSide::West, -4.0f, 2.0f, doorHeight },
            { WallSide::North, diningKitchenDoorX - 22.0f, 2.0f, doorHeight }
        });
        const auto& kitchen = Kitchen;
        AddRoom(kitchen, {
            { WallSide::South, diningKitchenDoorX - 19.0f, 2.0f, doorHeight },
            { WallSide::West, 0.75f, 1.8f, doorHeight }
        });
        // 맞닿는 부분 전체를 열어 ㄱ자 연결로가 단차 없이 이어지게 한다.
        AddCorridor(LobbyLink, {
            { WallSide::South, 0.0f, LobbyLink.size.x, LobbyLink.height },
            { WallSide::North, 0.0f, LobbyLink.size.x, LobbyLink.height }
        });
        AddCorridor(MainHallLink, {
            { WallSide::West, 0.0f, MainHallLink.size.y, MainHallLink.height },
            { WallSide::South, LobbyLink.center.x - MainHallLink.center.x, LobbyLink.size.x, LobbyLink.height }
        });
        AddCeilingFixture(exhibition, -exhibition.size.y * 0.25f);
        AddCeilingFixture(exhibition, exhibition.size.y * 0.25f, SurfaceKind::ExhibitionDiffuser);
        AddCeilingFixture(dining, -dining.size.y * 0.25f, SurfaceKind::DiningDiffuser);
        AddCeilingFixture(dining, dining.size.y * 0.25f);
        AddCeilingFixture(kitchen);
        AddCeilingFixture(LobbyLink, LobbyLink.size.y * 0.5f - 0.45f, SurfaceKind::LobbyLinkDiffuser, &MainHallLink);

        constexpr float westEdge = -4.6f;
        constexpr float eastEdge = 13.6f;
        constexpr float stairWest = 1.9f;
        constexpr float stairEast = 7.1f;
        constexpr float stairTopZ = -6.5f;
        constexpr float stairBaseZ = -20.5f;
        constexpr float rearEdge = LobbyBalconyRearZ;
        // 2층 난간 통로는 ㄷ자이고, 중앙에서 1층 바닥이 내려다보인다.
        AddFloor({ LobbyWest, stairTopZ }, { LobbyEast, LobbyNorth }, balconyY, stone, SurfaceKind::LobbyBalconyFloor);
        AddFloor({ LobbyWest, rearEdge }, { westEdge, stairTopZ }, balconyY, stone, SurfaceKind::LobbyBalconyFloor);
        AddFloor({ eastEdge, rearEdge }, { LobbyEast, stairTopZ }, balconyY, stone, SurfaceKind::LobbyBalconyFloor);
        const auto addRail = [&](float x0, float z0, float x1, float z1, float y)
        {
            const glm::vec3 center{ (x0 + x1) * 0.5f, y + 0.5f, (z0 + z1) * 0.5f };
            const glm::vec3 size{ std::max(railThickness, x1 - x0), 1.0f,
                                  std::max(railThickness, z1 - z0) };
            // 유리 대신 낮은 난간 벽으로 모델링해 낙하를 막는다.
            m_fixtures.push_back({ center, size, rail, SurfaceKind::LobbyRailing });
        };
        addRail(westEdge, rearEdge, westEdge, stairTopZ, balconyY);
        addRail(eastEdge, rearEdge, eastEdge, stairTopZ, balconyY);
        addRail(LobbyWest, rearEdge, westEdge, rearEdge, balconyY);
        addRail(eastEdge, rearEdge, LobbyEast, rearEdge, balconyY);
        addRail(westEdge, stairTopZ, stairWest, stairTopZ, balconyY);
        addRail(stairEast, stairTopZ, eastEdge, stairTopZ, balconyY);

        // 계단의 단을 그리고, 이동 판정에는 그 단을 잇는 경사면을 사용한다.
        constexpr int stairCount = 26;
        constexpr float stairLength = stairTopZ - stairBaseZ;
        constexpr float treadDepth = stairLength / stairCount;
        m_walkSurfaces.push_back({ { stairWest, stairBaseZ }, { stairEast, stairTopZ }, LobbyFloorY, balconyY });
        for (int i = 0; i < stairCount; ++i)
        {
            const float z0 = stairBaseZ + i * treadDepth;
            const float z1 = z0 + treadDepth;
            const float treadY = LobbyFloorY + balconyHeight * (i + 0.5f) / stairCount;
            m_surfaces.push_back({
                { FrontDoorX, (LobbyFloorY + treadY) * 0.5f, (z0 + z1) * 0.5f },
                { stairEast - stairWest, treadY - LobbyFloorY, treadDepth }, stone, SurfaceKind::LobbyStairStone });
            addRail(stairWest, z0, stairWest, z1, treadY);
            addRail(stairEast, z0, stairEast, z1, treadY);
        }
        // 계단 옆과 뒤의 보조 박스는 충돌에만 사용한다.
        for (const float x : { stairWest, stairEast })
            m_collisionOnly.push_back({ { x, LobbyFloorY + balconyHeight * 0.5f, (stairBaseZ + stairTopZ) * 0.5f },
                                       { railThickness, balconyHeight, stairLength } });
        constexpr float stairBackHeight = balconyHeight - 0.25f;
        m_collisionOnly.push_back({ { FrontDoorX, LobbyFloorY + stairBackHeight * 0.5f, stairTopZ - 0.05f },
                                    { stairEast - stairWest, stairBackHeight, 0.1f } });

        const float halfDoor = FrontDoorWidth * 0.5f;
        AddFloor({ FrontDoorX - halfDoor, FrontDoorZ - 1.0f },
                 { FrontDoorX + halfDoor, FrontDoorZ }, LobbyFloorY, stone);
        const glm::vec3 doorFrame{ 0.37f, 0.42f, 0.40f };
        for (const float side : { -1.0f, 1.0f })
        {
            const float x = FrontDoorX + side * (halfDoor - 0.12f);
            m_fixtures.push_back({ { x, LobbyFloorY + FrontDoorHeight * 0.5f, FrontDoorZ },
                                   { 0.20f, FrontDoorHeight, 0.24f }, doorFrame, SurfaceKind::LobbyExitDoorFrame });
        }
        m_surfaces.push_back({ { FrontDoorX, LobbyFloorY + FrontDoorHeight + 0.07f, FrontDoorZ + 0.10f },
                               { FrontDoorWidth - 0.20f, 0.15f, 0.15f }, doorFrame, SurfaceKind::LobbyExitDoorFrame });
        m_surfaces.push_back({ { FrontDoorX, LobbyFloorY + FrontDoorHeight + 0.25f, FrontDoorZ + 0.035f },
                               { 0.95f, 0.17f, 0.07f }, { 0.34f, 0.63f, 0.46f } });

        const glm::vec3 cabinet{ 0.44f, 0.43f, 0.37f };
        const glm::vec3 display{ 0.45f, 0.52f, 0.55f };
        // 중앙 통로는 비워 두고, 열주와 안내 데스크, 좌석을 양옆에 배치한다.
        for (const float x : { -2.8f, 11.8f })
            for (const float z : { -9.4f, -17.8f })
            {
                m_fixtures.push_back({ { x, LobbyFloorY + LobbyHeight * 0.5f, z },
                                       { 0.76f, LobbyHeight, 0.76f }, stone, SurfaceKind::LobbyColumnStone });
                m_fixtures.push_back({ { x, LobbyFloorY + 0.16f, z },
                                       { 1.05f, 0.32f, 1.05f }, rail, SurfaceKind::LobbyColumnStone });
            }
        m_fixtures.push_back({ { 11.8f, LobbyFloorY + 0.5f, -22.0f }, { 6.0f, 1.0f, 1.15f }, cabinet,
            SurfaceKind::LobbyReceptionDeskBody });
        m_fixtures.push_back({ { 11.8f, LobbyFloorY + 1.04f, -22.0f }, { 6.2f, 0.10f, 1.35f }, stone,
            SurfaceKind::LobbyReceptionDeskWorktop });
        const glm::vec3 upholstery{ 0.32f, 0.29f, 0.27f };
        for (const float z : { -11.8f, -18.2f })
        {
            m_fixtures.push_back({ { -5.2f, LobbyFloorY + 0.31f, z }, { 2.7f, 0.62f, 0.95f }, upholstery,
                SurfaceKind::LobbySofaUpholstery });
            m_fixtures.push_back({ { -5.2f, LobbyFloorY + 0.68f, z + 0.38f }, { 2.7f, 0.62f, 0.19f }, upholstery,
                SurfaceKind::LobbySofaUpholstery });
            m_fixtures.push_back({ { -5.2f, LobbyFloorY + 0.25f, z - 1.35f }, { 1.5f, 0.50f, 0.65f }, cabinet,
                SurfaceKind::LobbyLowTable });
        }
        for (const float z : { -10.2f, -16.4f })
            m_surfaces.push_back({ { FrontDoorX, LobbyFloorY + LobbyHeight - 0.20f, z },
                                   { 7.4f, 0.4f, 0.35f }, rail, SurfaceKind::LobbyCeilingBeam });

        for (const float x : { -17.0f, -13.2f, -9.5f })
        {
            m_fixtures.push_back({ { x, 0.45f, -16.0f }, { 1.9f, 0.9f, 1.15f }, cabinet,
                SurfaceKind::ExhibitionDisplayPedestal });
            m_fixtures.push_back({ { x, 1.16f, -16.0f }, { 1.75f, 0.52f, 1.0f }, display,
                SurfaceKind::ExhibitionDisplayGlass });
        }
        for (const float x : { 19.35f, 24.65f })
            for (const float z : { -14.0f, -7.5f, -2.7f, 0.8f })
                m_fixtures.push_back({ { x, 0.4f, z }, { 2.2f, 0.8f, 1.3f }, cabinet,
                    SurfaceKind::DiningTableBody, SurfaceKind::Plain, {}, SurfaceKind::DiningTableWorktop });
        m_fixtures.push_back({ { 22.8f, 0.52f, 7.1f }, { 1.0f, 1.04f, 6.0f }, rail,
            SurfaceKind::KitchenCounterBody, SurfaceKind::KitchenCounterFront, { -1.0f, 0.0f, 0.0f },
            SurfaceKind::KitchenCounterWorktop, 6 });
        m_fixtures.push_back({ { 19.0f, 0.52f, 5.1f }, { 2.4f, 1.04f, 0.95f }, rail,
            SurfaceKind::KitchenCounterBody, SurfaceKind::KitchenCounterFront, { 0.0f, 0.0f, 1.0f },
            SurfaceKind::KitchenCounterWorktop, 2 });
    }

    void Level::AddCorridor(const RoomDesc& room, const std::vector<DoorwayDesc>& doors, bool addWallTrim)
    {
        AddRoom(room, doors, addWallTrim);
        m_corridors.push_back(room);
    }

    const RoomDesc* Level::CorridorAt(const glm::vec3& feet) const
    {
        for (const RoomDesc& corridor : m_corridors)
        {
            const glm::vec2 offset = glm::abs(glm::vec2(feet.x, feet.z) - corridor.center);
            const glm::vec2 half = corridor.size * 0.5f;
            if (std::abs(feet.y - corridor.floorY) < 0.1f && offset.x <= half.x && offset.y <= half.y)
                return &corridor;
        }
        return nullptr;
    }

    void Level::AddRoom(const RoomDesc& room, const std::vector<DoorwayDesc>& doors, bool addWallTrim)
    {
        if (!IsPositive(room.size.x) || !IsPositive(room.size.y) || !IsPositive(room.height)
            || !std::isfinite(room.floorY)
            || !std::isfinite(room.center.x) || !std::isfinite(room.center.y))
            throw std::invalid_argument("Room dimensions must be positive and coordinates finite.");

        // 한 벽에 여러 출입구를 지원한다. 검증 후 벽별 위치 순으로 정렬한다.
        std::vector<DoorwayDesc> openings = doors;
        for (const DoorwayDesc& door : openings)
        {
            if (door.side != WallSide::North && door.side != WallSide::South
                && door.side != WallSide::East && door.side != WallSide::West)
                throw std::invalid_argument("Unknown wall side.");

            const bool alongX = door.side == WallSide::North || door.side == WallSide::South;
            const float length = alongX ? room.size.x : room.size.y;
            if (!IsPositive(door.width) || !IsPositive(door.height) || !std::isfinite(door.offset)
                || !std::isfinite(door.bottom) || door.bottom < 0.0f
                || door.bottom + door.height > room.height || door.width > length
                || std::abs(door.offset) > (length - door.width) * 0.5f)
                throw std::invalid_argument("Doorway must fit inside its wall.");
        }
        std::sort(openings.begin(), openings.end(), [](const DoorwayDesc& a, const DoorwayDesc& b)
        {
            return a.side == b.side ? a.offset < b.offset : a.side < b.side;
        });
        for (size_t i = 1; i < openings.size(); ++i)
        {
            const auto& previous = openings[i - 1];
            const auto& current = openings[i];
            if (previous.side == current.side
                && previous.offset + previous.width * 0.5f > current.offset - current.width * 0.5f)
                throw std::invalid_argument("Doorways on the same wall must not overlap.");
        }

        const float halfThickness = WallThickness * 0.5f;
        const float moldingHeight = std::min(room.height, CeilingMoldingHeight);
        const float moldingBottom = room.height - moldingHeight;
        const auto roomIndex = TexturedRoomIndex(room);
        const bool hasRoomWeathering = (roomIndex > 0 && roomIndex < TexturedRoomCount)
            || &room == &LobbyLink || &room == &MainHallLink;
        auto& seams = m_wallSeams[roomIndex];
        if (hasRoomWeathering)
            seams.heights = { room.floorY, room.floorY + room.height };

        AddFloor(room.center - room.size * 0.5f, room.center + room.size * 0.5f, room.floorY, FloorColor, room.materials.floor);
        m_surfaces.push_back({ { room.center.x, room.floorY + room.height + halfThickness, room.center.y },
            { room.size.x, WallThickness, room.size.y }, CeilingColor, room.materials.ceiling });

        for (WallSide side : { WallSide::North, WallSide::South, WallSide::East, WallSide::West })
        {
            const bool alongX = side == WallSide::North || side == WallSide::South;
            const float length = alongX ? room.size.x : room.size.y;
            const float halfLength = length * 0.5f;
            const float depth = alongX ? room.size.y : room.size.x;
            const float sign = side == WallSide::North || side == WallSide::East ? 1.0f : -1.0f;
            // 인접한 두 방이 같은 경계에 벽을 만들 때 중심면을 공유한다.
            const float fixed = sign * depth * 0.5f;
            const auto addSeam = [&](std::vector<glm::vec4>& edges, float start, float end)
            {
                if (end <= start)
                    return;

                const float face = fixed - sign * halfThickness;
                const glm::vec2 first = room.center + (alongX ? glm::vec2(start, face) : glm::vec2(face, start));
                const glm::vec2 last = room.center + (alongX ? glm::vec2(end, face) : glm::vec2(face, end));
                if (!edges.empty())
                {
                    auto& previous = edges.back();
                    const bool sameLine = alongX ? previous.y == first.y : previous.x == first.x;
                    if (sameLine && previous.z == first.x && previous.w == first.y)
                    {
                        previous.z = last.x;
                        previous.w = last.y;
                        return;
                    }
                }
                edges.emplace_back(first, last);
            };
            const auto AddTrim = [&](float start, float end, float bottom, float height, float trimDepth,
                const glm::vec3& color, SurfaceKind kind)
            {
                const float trimStart = std::max(start, -halfLength);
                const float trimEnd = std::min(end, halfLength);
                if (trimEnd <= trimStart)
                    return;

                const float trimLength = trimEnd - trimStart;
                const float trimMiddle = (trimStart + trimEnd) * 0.5f;
                const float trimY = room.floorY + bottom + height * 0.5f;
                const float trimFixed = fixed - sign * (halfThickness + trimDepth * 0.5f);
                const glm::vec3 trimCenter = alongX
                    ? glm::vec3(room.center.x + trimMiddle, trimY, room.center.y + trimFixed)
                    : glm::vec3(room.center.x + trimFixed, trimY, room.center.y + trimMiddle);
                const glm::vec3 trimSize = alongX
                    ? glm::vec3(trimLength, height, trimDepth)
                    : glm::vec3(trimDepth, height, trimLength);
                m_surfaces.push_back({ trimCenter, trimSize, color, kind });
            };

            const auto AddSegment = [&](float start, float end, float bottom, float top)
            {
                if (end <= start || top <= bottom)
                    return; // 전체 폭/높이 출입구에서는 빈 박스를 생성하지 않는다.
                const float middle = (start + end) * 0.5f;
                const float centerY = room.floorY + (bottom + top) * 0.5f;
                const glm::vec3 center = alongX
                    ? glm::vec3(room.center.x + middle, centerY, room.center.y + fixed)
                    : glm::vec3(room.center.x + fixed, centerY, room.center.y + middle);
                const glm::vec3 size = alongX
                    ? glm::vec3(end - start, top - bottom, WallThickness)
                    : glm::vec3(WallThickness, top - bottom, end - start);
                m_walls.push_back({ center, size, room.wallColor, room.materials.wall });

                // 개구부에는 벽이 바닥이나 천장에 실제로 닿는 높이의 선만 기록한다.
                if (hasRoomWeathering && bottom == 0.0f)
                    addSeam(seams.floor, start, end);
                if (hasRoomWeathering && top == room.height)
                    addSeam(seams.ceiling, start, end);
                constexpr float balconyHeight = LobbyBalconyY - LobbyFloorY;
                if (&room == &MainLobby && side != WallSide::South && bottom <= balconyHeight && top > balconyHeight)
                {
                    const float balconyStart = alongX ? start : std::max(start, LobbyBalconyRearZ - room.center.y);
                    m_wallSeams[LobbyBalconyIndex].heights.x = LobbyBalconyY;
                    addSeam(m_wallSeams[LobbyBalconyIndex].floor, balconyStart, end);
                }

                if (addWallTrim && bottom == 0.0f)
                    AddTrim(start, end, 0.0f, std::min(top, BaseboardHeight), BaseboardDepth, BaseboardColor, SurfaceKind::Baseboard);
            };

            // E/W 벽 끝을 N/S 벽의 바깥 면에 맞춰 모서리를 닫는다.
            const float cornerExtension = alongX ? 0.0f : halfThickness;
            float cursor = -halfLength - cornerExtension;
            float moldingStart = -halfLength;
            for (const DoorwayDesc& door : openings)
            {
                if (door.side != side)
                    continue;
                float left = door.offset - door.width * 0.5f;
                float right = door.offset + door.width * 0.5f;
                // 천장까지 열린 접합부는 끝의 모서리 보강 벽도 함께 제거한다.
                if (door.bottom == 0.0f && door.height == room.height)
                {
                    if (left == -halfLength)
                        left -= cornerExtension;
                    if (right == halfLength)
                        right += cornerExtension;
                }
                AddSegment(cursor, left, 0.0f, room.height);
                AddSegment(left, right, 0.0f, door.bottom);
                AddSegment(left, right, door.bottom + door.height, room.height);
                cursor = right;

                // 일반 출입구 위로는 이어 붙이고, 몰딩 높이까지 열린 곳에서는 끊는다.
                if (addWallTrim && door.bottom + door.height > moldingBottom)
                {
                    AddTrim(moldingStart, left, moldingBottom, moldingHeight, CeilingMoldingDepth, CeilingMoldingColor, SurfaceKind::Plain);
                    moldingStart = right;
                }
            }
            AddSegment(cursor, halfLength + cornerExtension, 0.0f, room.height);
            if (addWallTrim)
                AddTrim(moldingStart, halfLength, moldingBottom, moldingHeight, CeilingMoldingDepth, CeilingMoldingColor, SurfaceKind::Plain);
        }
    }

    bool Level::TryGetFloor(glm::vec2 position, float currentY, float& floorY) const
    {
        constexpr float maxStepHeight = 0.23f;
        bool found = false;
        for (const auto& surface : m_walkSurfaces)
        {
            if (position.x < surface.min.x || position.x > surface.max.x
                || position.y < surface.min.y || position.y > surface.max.y)
                continue;
            const float t = (position.y - surface.min.y) / (surface.max.y - surface.min.y);
            const float y = glm::mix(surface.southY, surface.northY, t);
            const float distance = std::abs(y - currentY);
            // 계단 첫 단과 아래층 바닥이 겹치면 오를 수 있는 높은 쪽을 택한다.
            if (distance < maxStepHeight && (!found || y > floorY))
            {
                floorY = y;
                found = true;
            }
        }
        return found;
    }

    glm::vec3 Level::ExitDoorCenter() const
    {
        return { FrontDoorX, LobbyFloorY + (FrontDoorHeight - 0.1f) * 0.5f, FrontDoorZ };
    }

    std::array<Wall, 2> Level::ExitDoorPanels() const
    {
        constexpr float halfWidth = FrontDoorWidth * 0.5f;
        constexpr float panelHeight = FrontDoorHeight - 0.1f;
        const glm::vec3 center = ExitDoorCenter();
        const glm::vec3 color{ 0.37f, 0.42f, 0.40f };

        std::array<Wall, 2> panels{};
        for (std::size_t i = 0; i < panels.size(); ++i)
        {
            const float side = i == 0 ? -1.0f : 1.0f;
            if (m_exitDoor.IsOpen())
            {
                panels[i] = {
                    center + glm::vec3(side * (halfWidth - 0.12f), 0.0f, -0.53f),
                    { 0.08f, panelHeight, 0.98f }, color
                };
            }
            else
            {
                panels[i] = {
                    center + glm::vec3(side * (halfWidth * 0.5f - 0.06f), 0.0f, 0.14f),
                    { halfWidth - 0.14f, panelHeight, 0.08f }, color
                };
            }
        }
        return panels;
    }

    bool Level::ReachedExit(const glm::vec3& feet) const
    {
        return m_exitDoor.IsOpen()
            && std::abs(feet.y - LobbyFloorY) < 0.05f
            && std::abs(feet.x - FrontDoorX) < FrontDoorWidth * 0.5f
            && feet.z < FrontDoorZ - 0.25f;
    }

    bool Level::BlocksInteraction(const glm::vec3& from, const glm::vec3& to) const
    {
        const glm::vec3 direction = to - from;
        constexpr float epsilon = 0.0001f;
        const auto blocks = [&](const Wall& box)
        {
            const glm::vec3 min = box.center - box.size * 0.5f;
            const glm::vec3 max = box.center + box.size * 0.5f;
            float enter = 0.0f;
            float exit = 1.0f;

            for (int axis = 0; axis < 3; ++axis)
            {
                if (std::abs(direction[axis]) < epsilon)
                {
                    if (from[axis] < min[axis] || from[axis] > max[axis])
                        return false;
                    continue;
                }

                float a = (min[axis] - from[axis]) / direction[axis];
                float b = (max[axis] - from[axis]) / direction[axis];
                if (a > b)
                    std::swap(a, b);

                enter = std::max(enter, a);
                exit = std::min(exit, b);
                if (enter >= exit)
                    return false;
            }

            return exit > epsilon && enter < 1.0f - epsilon;
        };

        const auto panels = ExitDoorPanels();

        return std::any_of(m_walls.begin(), m_walls.end(), blocks)
            || std::any_of(m_fixtures.begin(), m_fixtures.end(), blocks)
            || std::any_of(m_surfaces.begin(), m_surfaces.end(), blocks)
            || std::any_of(panels.begin(), panels.end(), blocks);
    }

    bool Level::IntersectsWall(const glm::vec3& center, const glm::vec3& halfSize) const
    {
        const auto overlaps = [&](const Wall& obstacle)
        {
            const glm::vec3 distance = glm::abs(center - obstacle.center);
            const glm::vec3 reach = halfSize + obstacle.size * 0.5f;
            return distance.x < reach.x && distance.y < reach.y && distance.z < reach.z;
        };

        const auto panels = ExitDoorPanels();

        return std::any_of(m_walls.begin(), m_walls.end(), overlaps)
            || std::any_of(m_fixtures.begin(), m_fixtures.end(), overlaps)
            || std::any_of(m_collisionOnly.begin(), m_collisionOnly.end(), overlaps)
            || std::any_of(panels.begin(), panels.end(), overlaps);
    }
}
