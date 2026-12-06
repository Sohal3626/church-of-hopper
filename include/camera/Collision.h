#ifndef CHURCH_OF_HOPPER_COLLISION_H
#define CHURCH_OF_HOPPER_COLLISION_H

#include <cstdint>
#include <optional>
#include <vector>
#include <glm/glm.hpp>

#include "resource/Mesh.h"

// 충돌 설정값
struct ColliderConfig {
    float radius = 0.25f;        // 플레이어 충돌 반지름
    float eyeHeight = 1.50f;     // 바닥~카메라 눈높이
    float playerHeight = 1.75f;  // 플레이어 키
    float stepHeight = 0.35f;    // 계단으로 올라갈 수 있는 최대 턱 높이
    float maxDropHeight = 3.0f;  // 내려갈 수 있는 최대 낙차
};

// 성당 메시 기반 충돌 처리 클래스
class MeshCollider {
public:
    explicit MeshCollider(ColliderConfig config = {});

    void build(const Mesh& mesh, const glm::mat4& model = glm::mat4(1.0f));

    void clear();
    void addMesh(const Mesh& mesh, const glm::mat4& model = glm::mat4(1.0f));

    // 벽/의자/제단 충돌 + 계단 오르내리기 반영한 최종 카메라 위치 반환
    [[nodiscard]] glm::vec3 resolveMovement(const glm::vec3& currentEyePos,
        const glm::vec3& desiredEyePos,
        float deltaTime);

private:
    struct Triangle {
        glm::vec3 v0;
        glm::vec3 v1;
        glm::vec3 v2;
        glm::vec3 normal;
        float minX, maxX;
        float minY, maxY;
        float minZ, maxZ;
    };

    ColliderConfig cfg{};
    std::vector<Triangle> triangles;

    // 탐색 속도용 2D XZ 그리드
    float cellSize = 0.5f;
    float gridMinX = 0.0f;
    float gridMinZ = 0.0f;
    int gridWidth = 0;
    int gridDepth = 0;
    std::vector<std::vector<uint32_t>> grid;

    float verticalVelocity = 0.0f;
    bool initializedFoot = false;
    float currentFootY = 0.0f;

    void collectCandidateTriangles(float minX, float maxX, float minZ, float maxZ,
        std::vector<uint32_t>& outIndices) const;
    [[nodiscard]] std::optional<float> sampleSingleGroundY(float x, float z, float footY, bool initialSnap) const;
    [[nodiscard]] std::optional<float> findGroundY(float x, float z, float footY, bool initialSnap = false) const;
    void resolveHorizontal(glm::vec2& xz, float footY) const;
};

#endif //CHURCH_OF_HOPPER_COLLISION_H