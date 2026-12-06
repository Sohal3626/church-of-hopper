#include "camera/Collision.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace {

    // XZ 평면에서 점 p가 삼각형 내부에 있는지 체크
    bool pointInTriangleXZ(const glm::vec2& p, const glm::vec2& a, const glm::vec2& b, const glm::vec2& c) {
        const float d1 = (p.x - b.x) * (a.y - b.y) - (a.x - b.x) * (p.y - b.y);
        const float d2 = (p.x - c.x) * (b.y - c.y) - (b.x - c.x) * (p.y - c.y);
        const float d3 = (p.x - a.x) * (c.y - a.y) - (c.x - a.x) * (p.y - a.y);

        const bool hasNeg = (d1 < -1e-4f) || (d2 < -1e-4f) || (d3 < -1e-4f);
        const bool hasPos = (d1 > 1e-4f) || (d2 > 1e-4f) || (d3 > 1e-4f);
        return !(hasNeg && hasPos);
    }

    // 높이 [yMin, yMax] 구간으로 자른 삼각형 변에서 플레이어 중심 c와 가장 가까운 XZ 점 찾기
    bool closestPointOnClippedEdgeXZ(const glm::vec3& p0, const glm::vec3& p1,
        float yMin, float yMax,
        const glm::vec2& c, glm::vec2& outClosestXZ) {
        const glm::vec3 d = p1 - p0;
        float tMin = 0.0f;
        float tMax = 1.0f;

        if (std::abs(d.y) < 1e-6f) {
            if (p0.y < yMin || p0.y > yMax) return false;
        }
        else {
            const float t1 = (yMin - p0.y) / d.y;
            const float t2 = (yMax - p0.y) / d.y;
            tMin = std::max(0.0f, std::min(t1, t2));
            tMax = std::min(1.0f, std::max(t1, t2));
            if (tMin > tMax) return false;
        }

        const glm::vec2 dXZ(d.x, d.z);
        const glm::vec2 p0XZ(p0.x, p0.z);
        const float lenSq = glm::dot(dXZ, dXZ);

        float t = tMin;
        if (lenSq > 1e-8f) {
            t = std::clamp(glm::dot(c - p0XZ, dXZ) / lenSq, tMin, tMax);
        }

        outClosestXZ = p0XZ + t * dXZ;
        return true;
    }

} // namespace

MeshCollider::MeshCollider(const ColliderConfig config) : cfg(config) {}

void MeshCollider::clear() {
    triangles.clear();
    grid.clear();
    gridWidth = 0;
    gridDepth = 0;
}

void MeshCollider::build(const Mesh& mesh, const glm::mat4& model) {
    clear();
    addMesh(mesh, model);
}

void MeshCollider::addMesh(const Mesh& mesh, const glm::mat4& model) {
    if (mesh.indices.size() < 3) return;

    triangles.reserve(triangles.size() + mesh.indices.size() / 3);

    // 1. 새 메시의 삼각형을 월드 좌표로 변환해 누적
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const auto v0 = glm::vec3(model * mesh.vertices[mesh.indices[i]].position);
        const auto v1 = glm::vec3(model * mesh.vertices[mesh.indices[i + 1]].position);
        const auto v2 = glm::vec3(model * mesh.vertices[mesh.indices[i + 2]].position);

        const glm::vec3 crossProd = glm::cross(v1 - v0, v2 - v0);
        const float area2 = glm::length(crossProd);
        if (area2 < 1e-6f) continue;

        Triangle tri{};
        tri.v0 = v0;
        tri.v1 = v1;
        tri.v2 = v2;
        tri.normal = crossProd / area2;

        tri.minX = std::min({ v0.x, v1.x, v2.x });
        tri.maxX = std::max({ v0.x, v1.x, v2.x });
        tri.minY = std::min({ v0.y, v1.y, v2.y });
        tri.maxY = std::max({ v0.y, v1.y, v2.y });
        tri.minZ = std::min({ v0.z, v1.z, v2.z });
        tri.maxZ = std::max({ v0.z, v1.z, v2.z });

        triangles.push_back(tri);
    }

    if (triangles.empty()) return;

    // 2. 누적된 전체 삼각형 범위 기준으로 2D XZ 공간 그리드 재구축
    float worldMinX = 1e30f, worldMaxX = -1e30f;
    float worldMinZ = 1e30f, worldMaxZ = -1e30f;
    for (const auto& t : triangles) {
        worldMinX = std::min(worldMinX, t.minX);
        worldMaxX = std::max(worldMaxX, t.maxX);
        worldMinZ = std::min(worldMinZ, t.minZ);
        worldMaxZ = std::max(worldMaxZ, t.maxZ);
    }

    grid.clear();
    gridMinX = worldMinX - cellSize;
    gridMinZ = worldMinZ - cellSize;
    gridWidth = static_cast<int>(std::ceil((worldMaxX - gridMinX + cellSize) / cellSize));
    gridDepth = static_cast<int>(std::ceil((worldMaxZ - gridMinZ + cellSize) / cellSize));
    grid.resize(static_cast<size_t>(gridWidth) * static_cast<size_t>(gridDepth));

    for (uint32_t idx = 0; idx < triangles.size(); ++idx) {
        const auto& t = triangles[idx];
        const int x0 = std::clamp(static_cast<int>((t.minX - gridMinX) / cellSize), 0, gridWidth - 1);
        const int x1 = std::clamp(static_cast<int>((t.maxX - gridMinX) / cellSize), 0, gridWidth - 1);
        const int z0 = std::clamp(static_cast<int>((t.minZ - gridMinZ) / cellSize), 0, gridDepth - 1);
        const int z1 = std::clamp(static_cast<int>((t.maxZ - gridMinZ) / cellSize), 0, gridDepth - 1);

        for (int gz = z0; gz <= z1; ++gz) {
            for (int gx = x0; gx <= x1; ++gx) {
                grid[static_cast<size_t>(gz) * gridWidth + gx].push_back(idx);
            }
        }
    }
}

void MeshCollider::collectCandidateTriangles(float minX, float maxX, float minZ, float maxZ,
    std::vector<uint32_t>& outIndices) const {
    outIndices.clear();
    if (grid.empty()) return;

    const int x0 = std::clamp(static_cast<int>((minX - gridMinX) / cellSize), 0, gridWidth - 1);
    const int x1 = std::clamp(static_cast<int>((maxX - gridMinX) / cellSize), 0, gridWidth - 1);
    const int z0 = std::clamp(static_cast<int>((minZ - gridMinZ) / cellSize), 0, gridDepth - 1);
    const int z1 = std::clamp(static_cast<int>((maxZ - gridMinZ) / cellSize), 0, gridDepth - 1);

    std::unordered_set<uint32_t> visited;
    for (int gz = z0; gz <= z1; ++gz) {
        for (int gx = x0; gx <= x1; ++gx) {
            for (uint32_t idx : grid[static_cast<size_t>(gz) * gridWidth + gx]) {
                if (visited.insert(idx).second) {
                    outIndices.push_back(idx);
                }
            }
        }
    }
}

// 단일 (x, z) 좌표 아래의 바닥/계단 높이 계산
std::optional<float> MeshCollider::sampleSingleGroundY(float x, float z, float footY, bool initialSnap) const {
    std::vector<uint32_t> candidates;
    collectCandidateTriangles(x - 0.05f, x + 0.05f, z - 0.05f, z + 0.05f, candidates);

    const glm::vec2 p(x, z);
    const float maxReachY = initialSnap ? (footY + 1.0f) : (footY + cfg.stepHeight);
    const float minReachY = initialSnap ? (footY - 10.0f) : (footY - cfg.maxDropHeight);

    std::optional<float> bestY;

    for (uint32_t idx : candidates) {
        const auto& tri = triangles[idx];

        // 정점 순서(앞/뒷면)와 무관하게 수평·완만한 경사의 바닥/문양/계단 면 허용
        if (std::abs(tri.normal.y) < 0.60f) continue;
        if (tri.minY > maxReachY || tri.maxY < minReachY) continue;
        if (x < tri.minX - 1e-3f || x > tri.maxX + 1e-3f ||
            z < tri.minZ - 1e-3f || z > tri.maxZ + 1e-3f) continue;

        if (!pointInTriangleXZ(p, { tri.v0.x, tri.v0.z }, { tri.v1.x, tri.v1.z }, { tri.v2.x, tri.v2.z })) {
            continue;
        }

        // 삼각형 평면 위의 정확한 Y 좌표 계산
        const float hitY = tri.v0.y -
            (tri.normal.x * (x - tri.v0.x) + tri.normal.z * (z - tri.v0.z)) / tri.normal.y;

        if (hitY <= maxReachY && hitY >= minReachY) {
            if (!bestY.has_value() || hitY > *bestY) {
                bestY = hitY;
            }
        }
    }

    return bestY;
}

// 바닥 문양의 미세 틈새에서 걸리지 않도록 중심 + 주변 4점 샘플링
std::optional<float> MeshCollider::findGroundY(float x, float z, float footY, bool initialSnap) const {
    if (auto centerY = sampleSingleGroundY(x, z, footY, initialSnap)) {
        return centerY;
    }

    const float probe = cfg.radius * 0.5f;
    const glm::vec2 offsets[4] = {
        { probe,  0.0f },
        { -probe,  0.0f },
        { 0.0f,  probe },
        { 0.0f, -probe }
    };

    std::optional<float> bestY;
    for (const auto& off : offsets) {
        if (auto y = sampleSingleGroundY(x + off.x, z + off.y, footY, initialSnap)) {
            if (!bestY.has_value() || *y > *bestY) {
                bestY = y;
            }
        }
    }
    return bestY;
}

// stepHeight보다 높은 벽·기둥·의자와 수평 원기둥 충돌 처리
void MeshCollider::resolveHorizontal(glm::vec2& xz, float footY) const {
    const float yBottom = footY + cfg.stepHeight;
    const float yTop = footY + cfg.playerHeight;

    std::vector<uint32_t> candidates;
    collectCandidateTriangles(xz.x - cfg.radius - 0.1f, xz.x + cfg.radius + 0.1f,
        xz.y - cfg.radius - 0.1f, xz.y + cfg.radius + 0.1f,
        candidates);

    for (int iter = 0; iter < 3; ++iter) {
        for (uint32_t idx : candidates) {
            const auto& tri = triangles[idx];

            if (tri.maxY < yBottom || tri.minY > yTop) continue;
            if (tri.maxX < xz.x - cfg.radius || tri.minX > xz.x + cfg.radius ||
                tri.maxZ < xz.y - cfg.radius || tri.minZ > xz.y + cfg.radius) continue;

            // 바닥·문양·경사로 등 밟고 지나가는 완만한 면은 수평 벽 충돌에서 제외
            if (std::abs(tri.normal.y) >= 0.60f && tri.minY <= yBottom) continue;

            const glm::vec3 verts[3] = { tri.v0, tri.v1, tri.v2 };
            for (int e = 0; e < 3; ++e) {
                glm::vec2 closestXZ{};
                if (!closestPointOnClippedEdgeXZ(verts[e], verts[(e + 1) % 3], yBottom, yTop, xz, closestXZ)) {
                    continue;
                }

                const glm::vec2 diff = xz - closestXZ;
                const float distSq = glm::dot(diff, diff);
                if (distSq < cfg.radius * cfg.radius) {
                    const float dist = std::sqrt(distSq);
                    if (dist > 1e-6f) {
                        xz += (diff / dist) * (cfg.radius - dist);
                    }
                    else {
                        glm::vec2 pushDir(tri.normal.x, tri.normal.z);
                        if (glm::dot(pushDir, pushDir) > 1e-6f) {
                            xz += glm::normalize(pushDir) * cfg.radius;
                        }
                    }
                }
            }
        }
    }
}

glm::vec3 MeshCollider::resolveMovement(const glm::vec3& currentEyePos,
    const glm::vec3& desiredEyePos,
    const float deltaTime) {
    if (triangles.empty()) return desiredEyePos;

    // 첫 프레임에 실제 성당 바닥 높이를 탐색해 발 위치와 눈높이 자동 맞춤
    if (!initializedFoot) {
        currentFootY = currentEyePos.y - cfg.eyeHeight;
        if (auto ground = findGroundY(currentEyePos.x, currentEyePos.z, currentEyePos.y - 0.3f, true)) {
            currentFootY = *ground;
            cfg.eyeHeight = std::clamp(currentEyePos.y - currentFootY, 0.8f, 2.2f);
        }
        initializedFoot = true;
    }

    // 1. 벽/의자 수평 충돌 보정
    glm::vec2 nextXZ(desiredEyePos.x, desiredEyePos.z);
    resolveHorizontal(nextXZ, currentFootY);

    // 2. 바닥이 없는 성당 외부/허공 이탈 방지 (벽 타고 슬라이딩)
    auto nextGround = findGroundY(nextXZ.x, nextXZ.y, currentFootY, false);
    if (!nextGround.has_value()) {
        glm::vec2 slideX(desiredEyePos.x, currentEyePos.z);
        resolveHorizontal(slideX, currentFootY);
        auto groundX = findGroundY(slideX.x, slideX.y, currentFootY, false);

        glm::vec2 slideZ(currentEyePos.x, desiredEyePos.z);
        resolveHorizontal(slideZ, currentFootY);
        auto groundZ = findGroundY(slideZ.x, slideZ.y, currentFootY, false);

        if (groundX.has_value()) {
            nextXZ = slideX;
            nextGround = groundX;
        }
        else if (groundZ.has_value()) {
            nextXZ = slideZ;
            nextGround = groundZ;
        }
        else {
            nextXZ = glm::vec2(currentEyePos.x, currentEyePos.z);
            nextGround = findGroundY(nextXZ.x, nextXZ.y, currentFootY, false);
        }
    }

    // 3. 계단 오르내리기 높이 보정
    if (nextGround.has_value()) {
        const float targetFootY = *nextGround;
        if (targetFootY > currentFootY) {
            const float blend = std::min(1.0f, 18.0f * std::max(deltaTime, 0.001f));
            currentFootY = glm::mix(currentFootY, targetFootY, blend);
            if (targetFootY - currentFootY < 0.005f) currentFootY = targetFootY;
            verticalVelocity = 0.0f;
        }
        else if (targetFootY < currentFootY) {
            verticalVelocity -= 18.0f * deltaTime;
            currentFootY += verticalVelocity * deltaTime;
            if (currentFootY <= targetFootY) {
                currentFootY = targetFootY;
                verticalVelocity = 0.0f;
            }
        }
    }

    return glm::vec3(nextXZ.x, currentFootY + cfg.eyeHeight, nextXZ.y);
}