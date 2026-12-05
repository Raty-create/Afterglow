Surface applyDecal(Surface surface, vec2 uv, vec2 uvDx, vec2 uvDy, vec2 size, mat3 basis, vec2 opacityAndLayer) {
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
        return surface;

    float opacity = opacityAndLayer.x;
    float layer = opacityAndLayer.y;
    if (uUnlit == 0) {
        vec3 eye = transpose(basis) * normalize(uEyePos - vWorldPos);
        float height = textureGrad(uDecalSurface, vec3(uv, layer), uvDx, uvDy).b * 0.004;
        uv += vec2(eye.x, -eye.y) * height / (size * max(eye.z, 0.25));
    }

    vec3 texCoord = vec3(uv, layer);
    vec4 decal = textureGrad(uDecalColorOpacity, texCoord, uvDx, uvDy);
    float alpha = decal.a * opacity;
    if (alpha <= 0.0)
        return surface;

    // PNG의 RGB에 알파가 미리 곱해져 있다. 표면 재질에 합성한 뒤 조명을 계산한다.
    surface.color = surface.color * (1.0 - alpha) + decal.rgb * opacity;
    if (uUnlit == 0) {
        vec3 data = textureGrad(uDecalSurface, texCoord, uvDx, uvDy).rgb;
        vec3 decalNormal = textureGrad(uDecalNormal, texCoord, uvDx, uvDy).xyz * 2.0 - 1.0;
        surface.normal = normalize(mix(surface.normal, basis * decalNormal, alpha));
        surface.occlusion = mix(surface.occlusion, data.r, alpha);
        surface.roughness = mix(surface.roughness, data.g, alpha);
    }
    return surface;
}

Surface applyHorizontalDecal(Surface surface, vec4 rect, vec4 transform, float normalY, vec3 dx, vec3 dy) {
    float c = transform.x;
    float s = transform.y;
    mat2 worldToDecal = mat2(c, -s, s, c);
    vec2 scale = vec2(1.0, normalY) / rect.zw;
    vec2 uv = (worldToDecal * (vWorldPos.xz - rect.xy)) * scale + 0.5;
    vec2 uvDx = (worldToDecal * dx.xz) * scale;
    vec2 uvDy = (worldToDecal * dy.xz) * scale;
    mat3 basis = mat3(vec3(c, 0.0, s), vec3(s, 0.0, -c) * normalY, vec3(0.0, normalY, 0.0));
    return applyDecal(surface, uv, uvDx, uvDy, rect.zw, basis, transform.zw);
}

Surface applyFloorDecals(Surface surface, vec3 dx, vec3 dy) {
    for (int i = 0; i < uFloorDecalRects.length(); ++i)
        surface = applyHorizontalDecal(surface, uFloorDecalRects[i], uFloorDecalTransforms[i], 1.0, dx, dy);
    return surface;
}

Surface applyCeilingDecals(Surface surface, vec3 dx, vec3 dy) {
    for (int i = 0; i < uCeilingDecalRects.length(); ++i)
        surface = applyHorizontalDecal(surface, uCeilingDecalRects[i], uCeilingDecalTransforms[i], -1.0, dx, dy);
    return surface;
}

Surface applyWallDecals(Surface surface, mat3 basis, vec3 dx, vec3 dy) {
    // 이미지는 위에서 아래로 저장되어 있으므로 월드 Y를 뒤집는다.
    vec2 orientation = vec2(basis[0].z, -1.0);
    for (int i = 0; i < uWallDecalRects.length(); ++i) {
        vec3 settings = uWallDecalSettings[i];
        if (abs(vWorldPos.x - settings.x) >= 0.001)
            continue;

        vec4 rect = uWallDecalRects[i];
        vec2 scale = orientation / rect.zw;
        vec2 uv = (vWorldPos.zy - rect.xy) * scale + 0.5;
        surface = applyDecal(surface, uv, dx.zy * scale, dy.zy * scale, rect.zw, basis, settings.yz);
    }
    return surface;
}

Surface applyStartRoomWallDecals(Surface surface, mat3 basis, vec3 dx, vec3 dy, vec3 position, mat3 projectionBasis) {
    mat3 worldToWall = transpose(basis);
    mat3 worldToDecal = transpose(projectionBasis);
    vec3 localDx = worldToWall * dx;
    vec3 localDy = worldToWall * dy;
    for (int i = 0; i < uStartRoomWallCenters.length(); ++i) {
        vec3 local = worldToDecal * (position - uStartRoomWallCenters[i]);
        if (abs(local.z) >= 0.001)
            continue;

        vec4 settings = uStartRoomWallSettings[i];
        vec2 scale = vec2(1.0, -1.0) / settings.xy;
        vec2 uv = local.xy * scale + 0.5;
        surface = applyDecal(surface, uv, localDx.xy * scale, localDy.xy * scale, settings.xy, basis, settings.zw);
    }
    return surface;
}

Surface applyRoomHorizontalDecals(Surface surface, int roomIndex, float normalY, vec3 dx, vec3 dy) {
    ivec4 range = uRoomDecalRanges[roomIndex];
    int face = normalY > 0.0 ? 0 : 1;
    for (int i = range[face]; i < range[face + 1]; ++i) {
        RoomDecal decal = uRoomDecals[i];
        if (abs(vWorldPos.y - decal.center.y) >= 0.001)
            continue;

        surface = applyHorizontalDecal(surface, vec4(decal.center.xz, decal.shape.xy),
            vec4(decal.shape.zw, decal.settings.xy), normalY, dx, dy);
    }
    return surface;
}

Surface applyRoomWallDecals(Surface surface, int roomIndex, mat3 basis, vec3 dx, vec3 dy) {
    ivec4 range = uRoomDecalRanges[roomIndex];
    mat3 worldToWall = transpose(basis);
    vec3 localDx = worldToWall * dx;
    vec3 localDy = worldToWall * dy;
    for (int i = range.z; i < range.w; ++i) {
        RoomDecal decal = uRoomDecals[i];
        if (dot(basis[2].xz, decal.settings.zw) < 0.99)
            continue;

        vec3 local = worldToWall * (vWorldPos - decal.center.xyz);
        if (abs(local.z) >= 0.001)
            continue;

        vec2 scale = vec2(1.0, -1.0) / decal.shape.xy;
        vec2 uv = local.xy * scale + 0.5;
        surface = applyDecal(surface, uv, localDx.xy * scale, localDy.xy * scale, decal.shape.xy, basis, decal.settings.xy);
    }
    return surface;
}
