#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include "renderer/Renderer.h"
#include "renderer/Shader.h"
#include "resource/Material.h"
#include "resource/Mesh.h"

// 점광원용 큐브맵 그림자 맵(Point Shadow Map) + 투과색 큐브맵(Transmission Map).
//
// 1) depth 큐브맵 (텍스처 유닛 1, shadowMap)
//    광원에서 6방향으로 불투명 메시의 거리를 저장한다. -> 가시도 V
// 2) 투과색 큐브맵 (텍스처 유닛 4, transmissionMap)  -- Coloured Shadow Mapping
//    광원에서 6방향으로 스테인드글라스 메시만 렌더링해
//    RGB = 유리를 통과한 빛의 색(tau * Kd), A = 광원~유리 거리 / far plane 을 저장한다. -> 투과색 T
//    유리가 없는 방향은 (0, 0, 0, 0)으로 남아 "빛이 들어오지 않음"으로 해석된다.
//
// 표면/볼류메트릭 셰이더는 같은 방향 벡터(샘플 위치 - lightPos)로 두 큐브맵을 조회해
// 최종 빛 = lightColor * T * V 로 계산한다. 자세한 내용은 docs/color_shadow.md 참고.
class PointShadowMap {
public:
    // 유리 투과율 tau. 셰이더(fshader_glass.glsl)와 투과색 큐브맵이 같은 값을 쓰도록 여기서 관리한다.
    static constexpr float kGlassTransmittance = 0.9f;

    PointShadowMap();
    ~PointShadowMap();

    PointShadowMap(const PointShadowMap&) = delete;
    PointShadowMap& operator=(const PointShadowMap&) = delete;

    // 광원 위치에서 mesh의 depth를 큐브맵 6면에 렌더링한다.
    // 호출 후 기본 프레임버퍼(0)가 바인딩되며, viewport는 호출자가 다시 설정해야 한다.
    void render(Renderer& renderer, const Mesh& mesh, const glm::mat4& model,
                const glm::vec3& lightPos, const Shader& depthShader) const;

    // 광원 위치에서 유리 메시만 투과색 큐브맵 6면에 렌더링한다. (Coloured Shadow Mapping)
    // glassShader: shaders/shadow_depth.vert + shaders/shadow_glass.frag
    // 유리 메시는 render()의 depth 패스에 넣지 않는다. (넣으면 유리 뒤가 전부 그림자가 됨)
    // 호출 후 기본 프레임버퍼(0)가 바인딩되며, viewport는 호출자가 다시 설정해야 한다.
    void renderTransmission(Renderer& renderer, const Mesh& glassMesh, Material& glassMaterials,
                            const glm::mat4& glassModel, const glm::vec3& lightPos,
                            const Shader& glassShader);

    // depth 큐브맵(유닛 1)과 투과색 큐브맵(유닛 4)을 바인딩한다.
    void bind() const;

    // 그림자 관련 uniform(shadowMap, shadowFarPlane, lightPos,
    // transmissionMap, useTransmission)을 설정한다. 내부에서 shader.use()를 호출한다.
    void applyUniforms(const Shader& shader, const glm::vec3& lightPos) const;

private:
    GLuint depthCube = 0;
    GLuint framebuffer = 0;

    GLuint transmissionCube = 0;
    GLuint transmissionFramebuffer = 0;
    GLuint transmissionDepth = 0;   // 투과 패스 전용 depth renderbuffer (가장 가까운 유리 선택용)
    bool transmissionReady = false; // renderTransmission() 호출 전에는 셰이더가 T = 1을 사용
};
