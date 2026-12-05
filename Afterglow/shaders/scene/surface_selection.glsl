Surface getMonsterSurface(Surface fallback) {
    vec2 uvDx = dFdx(vFaceUv);
    vec2 uvDy = dFdy(vFaceUv);
    vec3 dx = dFdx(vWorldPos);
    vec3 dy = dFdy(vWorldPos);
    float orientation = sign(uvDx.x * uvDy.y - uvDx.y * uvDy.x);
    if (orientation == 0.0 || vFaceUv.x < 0.0)
        return fallback;

    vec3 normal = fallback.normal;
    vec3 tangent = (dx * uvDy.y - dy * uvDx.y) * orientation;
    tangent = normalize(tangent - normal * dot(normal, tangent));
    vec3 bitangent = cross(normal, tangent);
    vec3 uvVertical = (dy * uvDx.x - dx * uvDy.x) * orientation;
    if (dot(bitangent, uvVertical) < 0.0)
        bitangent = -bitangent;

    int layer = uMonsterMaterialLayer;
    // 머리의 정면에만 얼굴 재질을 쓰고 나머지 면에는 몸통 재질을 쓴다.
    if (layer == uFirstMonsterMaterialLayer && dot(normal, normalize(model[2].xyz)) < 0.8)
        layer += 1;

    const vec2 uvFlip = vec2(1.0, -1.0);
    vec2 uv = vec2(vFaceUv.x, 1.0 - vFaceUv.y);
    return sampleMaterialUv(float(layer), mat3(tangent, bitangent, normal), uv,
        uvDx * uvFlip, uvDy * uvFlip, vec2(0.002, -0.002), true);
}

Surface getSurface(vec3 normal) {
    Surface fallback = Surface(vColor, normal, 1.0, -1.0, 0.0);
    if (uMonsterMaterialLayer > 0)
        return getMonsterSurface(fallback);
    if (uUseLevelTextures == 0)
        return fallback;

    const float tolerance = 0.001;
    const vec2 wallRepeatMeters = vec2(3.0);
    const vec2 floorRepeatMeters = vec2(2.0);
    const float corridorReliefMeters = 0.006;
    const float lobbySeverity = 0.78;
    const float connectorSeverity = 0.92;
    vec3 p = vWorldPos;
    vec3 dx = dFdx(p);
    vec3 dy = dFdy(p);
    vec2 faceUvDx = dFdx(vFaceUv);
    vec2 faceUvDy = dFdy(vFaceUv);
    const int baseboardKind = 1;
    const int deskWorktopKind = 2;
    const int deskFrameKind = 3;
    int lightIndex = vSurfaceKind - uFirstCeilingLightKind;
    int materialKind = lightIndex >= 0 && lightIndex < uCeilingLights.length() ? uCeilingFixtureDiffuserKind : vSurfaceKind;
    int furnitureIndex = materialKind - uFirstFurnitureKind;
    bool isFurniture = furnitureIndex >= 0 && furnitureIndex < uFurnitureMaterialCount;
    if (vSurfaceKind == baseboardKind || vSurfaceKind == deskWorktopKind || vSurfaceKind == deskFrameKind || isFurniture) {
        vec3 tangent = abs(normal.y) > 0.99 ? vec3(1.0, 0.0, 0.0) : cross(vec3(0.0, 1.0, 0.0), normal);
        mat3 basis = mat3(tangent, cross(normal, tangent), normal);
        if (vSurfaceKind == deskWorktopKind)
            return sampleMaterial(uDeskWorktopLayer, basis, vec2(1.2), 0.002, p, dx, dy);
        if (vSurfaceKind == deskFrameKind)
            return sampleMaterial(uDeskWorktopLayer + 1.0, basis, vec2(0.65), 0.001, p, dx, dy);
        if (isFurniture) {
            float layer = uDeskWorktopLayer + 2.0 + float(furnitureIndex);
            int batteryPart = vSurfaceKind - uFirstBatteryMaterialKind;
            if (batteryPart >= 0 && batteryPart < 3) {
                // 부품 크기에 맞춰 배터리의 위치가 달라도 같은 무늬를 표시한다.
                float width = batteryPart == 2 ? 0.06 : 0.14;
                float height = abs(normal.y) > 0.99 ? width : (batteryPart == 0 ? 0.25 : 0.025);
                return sampleMaterial(layer, basis, vec2(width, height), 0.0002, p - model[3].xyz, dx, dy);
            }
            int connectorSurface = vSurfaceKind - uConnectorFloorKind;
            // ㄱ자 연결로의 두 구간은 월드 좌표를 공유해 접합부에서 무늬가 끊기지 않는다.
            int connectorRoom = uTexturedRooms.length();
            if (connectorSurface == 0) {
                Surface floor = sampleMaterial(layer, basis, floorRepeatMeters, corridorReliefMeters, p, dx, dy);
                if (normal.y > 0.99) {
                    floor = weatherRoomHorizontal(floor, connectorRoom, 1.0, connectorSeverity, dx, dy);
                    return applyRoomHorizontalDecals(floor, connectorRoom, 1.0, dx, dy);
                }
                return floor;
            }
            if (connectorSurface == 1) {
                // 연결로 벽 박스가 시작방과 공유하는 면을 대표하므로 면 방향에 따라 마감한다.
                RoomBounds startRoom = uTexturedRooms[0].bounds;
                float jambX = uResearchCorridors[0].maxCorner.x;
                float southZ = startRoom.maxCorner.z - uCorridorWallInset;
                float northZ = startRoom.maxCorner.z + uCorridorWallInset;
                bool sharedSpan = p.x >= jambX - tolerance && p.x <= startRoom.maxCorner.x + tolerance;
                bool startFace = sharedSpan && normal.z < -0.99 && abs(p.z - southZ) < tolerance;
                bool linkFace = sharedSpan && normal.z > 0.99 && abs(p.z - northZ) < tolerance;
                bool jambFace = normal.x < -0.99 && abs(p.x - jambX) < tolerance
                    && p.z >= southZ - tolerance && p.z <= northZ + tolerance;
                bool sharedWall = p.y >= startRoom.minCorner.y && p.y <= startRoom.maxCorner.y && (startFace || linkFace || jambFace);
                if (sharedWall) {
                    // 세 면을 한 평면으로 펼쳐 벽 재질과 데칼이 모서리에서 이어지게 한다.
                    float along = startFace ? jambX - p.x : (jambFace ? p.z - southZ : northZ - southZ + p.x - jambX);
                    vec3 projected = vec3(jambX - along, p.y, southZ);
                    mat3 startWallBasis = mat3(vec3(-1.0, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, -1.0));
                    vec3 position = basis * transpose(startWallBasis) * (projected - startRoom.minCorner);
                    float startLayer = uTexturedRooms[0].floorLayer + 1.0;
                    Surface wall = sampleMaterial(startLayer, basis, wallRepeatMeters, corridorReliefMeters, position, dx, dy);
                    vec3 projectedDx = vec3(-dot(dx, tangent), dx.y, 0.0);
                    vec3 projectedDy = vec3(-dot(dy, tangent), dy.y, 0.0);
                    wall = weatherWall(wall, vec2(startRoom.minCorner.y, startRoom.maxCorner.y), startWallBasis[0],
                        0.56, wallJointPattern(projected.xz), projected, projectedDx, projectedDy);
                    if (linkFace) {
                        // 연결로 안쪽으로 갈수록 기존 벽 재질로 돌아간다.
                        float blend = smoothstep(0.02, 0.72, p.x - jambX);
                        Surface linkWall = sampleMaterial(layer, basis, wallRepeatMeters, corridorReliefMeters, p, dx, dy);
                        linkWall = weatherRoomWall(linkWall, connectorRoom, basis, connectorSeverity, dx, dy);
                        wall.color = mix(wall.color, linkWall.color, blend);
                        wall.normal = normalize(mix(wall.normal, linkWall.normal, blend));
                        wall.occlusion = mix(wall.occlusion, linkWall.occlusion, blend);
                        wall.roughness = mix(wall.roughness, linkWall.roughness, blend);
                        wall.metalness = mix(wall.metalness, linkWall.metalness, blend);
                    }
                    return applyStartRoomWallDecals(wall, basis, dx, dy, projected, startWallBasis);
                }
                Surface wall = sampleMaterial(layer, basis, wallRepeatMeters, corridorReliefMeters, p, dx, dy);
                if (abs(normal.y) < 0.01)
                    wall = weatherRoomWall(wall, connectorRoom, basis, connectorSeverity, dx, dy);
                return applyRoomWallDecals(wall, connectorRoom, basis, dx, dy);
            }
            if (connectorSurface == 2) {
                Surface ceiling = sampleMaterial(layer, basis, vec2(1.0), 0.003, p, dx, dy);
                if (normal.y < -0.99) {
                    ceiling = weatherRoomHorizontal(ceiling, connectorRoom, -1.0, connectorSeverity, dx, dy);
                    return applyRoomHorizontalDecals(ceiling, connectorRoom, -1.0, dx, dy);
                }
                return ceiling;
            }
            if (vFaceUv.x >= -0.5) {
                vec2 uv = vFaceUv;
                // 조리대 문은 좌우로만 반복하고, 각 문 안에서는 한 장의 정면 재질을 사용한다.
                if (vSurfaceKind == uKitchenCounterFrontKind)
                    uv.x = fract(uv.x);
                return sampleMaterialUv(layer, basis, uv, faceUvDx, faceUvDy, vec2(0.001, -0.001), true);
            }
            int leverPart = vSurfaceKind - uFirstLeverMaterialKind;
            if (leverPart >= 0 && leverPart < 4) {
                // 레버를 움직일 때 문양과 노멀 맵도 손잡이와 함께 회전한다.
                mat3 rotation = mat3(model);
                vec3 localNormal = transpose(rotation) * normal;
                vec3 localTangent = abs(localNormal.y) > 0.99
                    ? vec3(1.0, 0.0, 0.0) : cross(vec3(0.0, 1.0, 0.0), localNormal);
                mat3 partBasis = rotation * mat3(localTangent, cross(localNormal, localTangent), localNormal);
                return sampleMaterial(layer, partBasis, vec2(0.45), 0.001, p - model[3].xyz, dx, dy);
            }
            bool largeSurface = false;
            for (int i = 0; i < uLargeSurfaceKinds.length(); ++i)
                largeSurface = largeSurface || vSurfaceKind == uLargeSurfaceKinds[i];
            Surface furniture = sampleMaterial(layer, basis, vec2(largeSurface ? 1.2 : 0.65), largeSurface ? 0.002 : 0.001, p, dx, dy);
            if (vSurfaceKind == uLobbyBalconyFloorKind && normal.y > 0.99) {
                furniture = weatherRoomHorizontal(furniture, uTexturedRooms.length() + 1, 1.0, lobbySeverity, dx, dy);
                return applyRoomHorizontalDecals(furniture, uTexturedRooms.length() - 1, 1.0, dx, dy);
            }
            return furniture;
        }
        return sampleMaterial(3.0, basis, vec2(0.25), 0.001, p, dx, dy);
    }

    for (int i = 0; i < uResearchCorridors.length(); ++i) {
        RoomBounds corridor = uResearchCorridors[i];
        if (any(lessThan(p, corridor.minCorner - tolerance)) || any(greaterThan(p, corridor.maxCorner + tolerance)))
            continue;

        // 서비스 복도에는 더 짙은 오염이 남아 있다.
        float severity = i == 0 ? 0.89 : 1.0;
        if (normal.y > 0.99 && abs(p.y - corridor.minCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, -1.0), normal);
            Surface floor = sampleMaterial(1.0,
                basis, floorRepeatMeters, corridorReliefMeters, p, dx, dy);
            return applyFloorDecals(weatherFloor(floor, sideWallDistance(p.xz, corridor), severity, 1.0, dx, dy), dx, dy);
        }

        if (normal.y < -0.99 && abs(p.y - corridor.maxCorner.y) < tolerance) {
            // 1m 패널의 가운데를 통로 중심에 맞춰 양쪽 벽의 잘림 폭을 맞춘다.
            float centerX = 0.5 * (corridor.minCorner.x + corridor.maxCorner.x);
            vec3 panelPosition = p - vec3(centerX - 0.5, 0.0, corridor.minCorner.z);
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, 1.0), normal);
            Surface ceiling = sampleMaterial(2.0,
                basis, vec2(1.0), 0.003, panelPosition, dx, dy);
            return applyCeilingDecals(weatherCeiling(ceiling, sideWallDistance(p.xz, corridor), severity), dx, dy);
        }

        vec2 innerMin = corridor.minCorner.xz + uCorridorWallInset;
        vec2 innerMax = corridor.maxCorner.xz - uCorridorWallInset;
        bool sideWall = (normal.x > 0.99 && abs(p.x - innerMin.x) < tolerance)
            || (normal.x < -0.99 && abs(p.x - innerMax.x) < tolerance);
        bool endWall = (normal.z > 0.99 && abs(p.z - innerMin.y) < tolerance)
            || (normal.z < -0.99 && abs(p.z - innerMax.y) < tolerance);
        // 복도 옆 벽에 뚫린 출입구의 세로 단면은 복도 경계까지 마감한다.
        bool sideJamb = abs(normal.z) > 0.99 && (p.x < innerMin.x - tolerance || p.x > innerMax.x + tolerance);
        if (sideWall || endWall || sideJamb) {
            vec3 up = vec3(0.0, 1.0, 0.0);
            mat3 basis = mat3(cross(up, normal), up, normal);
            Surface wall = sampleMaterial(0.0,
                basis, wallRepeatMeters, corridorReliefMeters, p, dx, dy);
            wall = weatherWall(wall, vec2(corridor.minCorner.y, corridor.maxCorner.y), basis[0], severity, 0.0, p, dx, dy);
            return sideWall ? applyWallDecals(wall, basis, dx, dy) : wall;
        }
    }

    for (int i = 0; i < uTexturedRooms.length(); ++i) {
        RoomBounds room = uTexturedRooms[i].bounds;
        if (any(lessThan(p, room.minCorner - tolerance)) || any(greaterThan(p, room.maxCorner + tolerance)))
            continue;

        // 각 방의 재질 레이어는 바닥, 벽, 천장 순으로 이어진다.
        bool isStartRoom = i == 0;
        // 같은 월드 좌표에서 오염을 샘플링해 바닥·벽·천장의 접합부를 잇는다.
        float seamGrime = isStartRoom ? wallJointPattern(p.xz) : 0.0;
        float severity = i == uTexturedRooms.length() - 1 ? lobbySeverity : 0.86;
        float floorLayer = uTexturedRooms[i].floorLayer;
        vec3 roomPosition = p - room.minCorner;
        if (normal.y > 0.99 && abs(p.y - room.minCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, -1.0), normal);
            Surface floor = sampleMaterial(floorLayer, basis, floorRepeatMeters, corridorReliefMeters, roomPosition, dx, dy);
            if (!isStartRoom) {
                floor = weatherRoomHorizontal(floor, i, 1.0, severity, dx, dy);
                return applyRoomHorizontalDecals(floor, i, 1.0, dx, dy);
            }
            float distance = startRoomWallDistance(p.xz, room) / mix(0.58, 1.45, seamGrime);
            floor = weatherFloor(floor, distance, mix(0.82, 0.92, seamGrime), 1.55, dx, dy);
            for (int decal = 0; decal < uStartRoomFloorRects.length(); ++decal)
                floor = applyHorizontalDecal(floor, uStartRoomFloorRects[decal], uStartRoomFloorTransforms[decal], 1.0, dx, dy);
            return floor;
        }
        if (normal.y < -0.99 && abs(p.y - room.maxCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, 1.0), normal);
            Surface ceiling = sampleMaterial(floorLayer + 2.0, basis, vec2(1.0), 0.003, roomPosition, dx, dy);
            if (!isStartRoom) {
                ceiling = weatherRoomHorizontal(ceiling, i, -1.0, severity, dx, dy);
                return applyRoomHorizontalDecals(ceiling, i, -1.0, dx, dy);
            }
            float distance = startRoomWallDistance(p.xz, room) / mix(0.56, 1.34, seamGrime);
            ceiling = weatherCeiling(ceiling, distance, mix(0.59, 0.70, seamGrime));
            for (int decal = 0; decal < uStartRoomCeilingRects.length(); ++decal)
                ceiling = applyHorizontalDecal(ceiling, uStartRoomCeilingRects[decal], uStartRoomCeilingTransforms[decal], -1.0, dx, dy);
            return ceiling;
        }

        vec2 innerMin = room.minCorner.xz + uCorridorWallInset;
        vec2 innerMax = room.maxCorner.xz - uCorridorWallInset;
        bool xWall = (normal.x > 0.99 && abs(p.x - innerMin.x) < tolerance)
            || (normal.x < -0.99 && abs(p.x - innerMax.x) < tolerance);
        bool zWall = (normal.z > 0.99 && abs(p.z - innerMin.y) < tolerance)
            || (normal.z < -0.99 && abs(p.z - innerMax.y) < tolerance);
        bool jamb = (abs(normal.x) > 0.99 && (p.z < innerMin.y - tolerance || p.z > innerMax.y + tolerance))
            || (abs(normal.z) > 0.99 && (p.x < innerMin.x - tolerance || p.x > innerMax.x + tolerance));
        if (xWall || zWall || jamb) {
            vec3 up = vec3(0.0, 1.0, 0.0);
            mat3 basis = mat3(cross(up, normal), up, normal);
            Surface wall = sampleMaterial(floorLayer + 1.0, basis, wallRepeatMeters, corridorReliefMeters, roomPosition, dx, dy);
            if (isStartRoom) {
                if (!(xWall || zWall))
                    return wall;
                wall = weatherWall(wall, vec2(room.minCorner.y, room.maxCorner.y), basis[0], 0.56, seamGrime, p, dx, dy);
                return applyStartRoomWallDecals(wall, basis, dx, dy, p, basis);
            }
            wall = weatherRoomWall(wall, i, basis, severity, dx, dy);
            return (xWall || zWall) ? applyRoomWallDecals(wall, i, basis, dx, dy) : wall;
        }
    }

    return fallback;
}
