# Coloured Shadow Mapping — 스테인드글라스 색 그림자

장미창(`rose_window.obj`)을 통과한 빛이 **유리 색으로 물들어** 성당 바닥·벽과 공기 중 빛줄기에 나타나도록 하는 기능입니다.
기존 점광원 그림자 모듈(`shadow.md`)에 **투과색 큐브맵**을 하나 더 추가하는 방식으로 구현했습니다.

> 이 문서는 팀원이 구조를 이해하고, AI 도구에 프롬프트로 넘겨 작업할 때 참고하도록 작성되었습니다.
> 그림자 모듈 API의 세부 사항은 [`shadow.md`](shadow.md), 볼류메트릭 모듈은 [`volumetric.md`](volumetric.md)를 함께 봅니다.

---

## 1. 한눈에 보기

```text
                광원 ★ (-5.0, 7.5, -0.46)   ← 성당 바깥, 장미창 뒤쪽 약간 위
                    ╲
     벽 ─────────────╲─────────────
                  [장미창]          ← rose_window.obj (원본 창 부품은 제거됨)
     벽 ──────────────╲────────────
                       ╲  유리 색으로 물든 빛 (T)
                        ↘
          성당 내부 바닥에 색 그림자 + 공기 중 색 빛줄기
```

| 단계 | 하는 일 | 결과 |
|---|---|---|
| ① depth 패스 | 광원에서 6방향으로 **불투명 성당**의 거리를 저장 | 가시도 **V** (가려졌나?) |
| ② 투과 패스 | 광원에서 6방향으로 **유리만** 그려 색과 거리를 저장 | 투과색 **T** (무슨 색 유리를 지났나?) |
| ③ 메인 패스 | 표면마다 V, T를 조회해 `빛 × T × V` | 바닥/벽의 색 그림자 |
| ④ 볼류메트릭 | Ray Marching 샘플마다 V, T를 조회 | 색이 입혀진 빛줄기 |

①, ②는 광원·성당·유리가 모두 정적이므로 **프로그램 시작 시 1회**만 실행됩니다.

---

## 2. 원리

### 2.1 기호

| 기호 | 이름 | 의미 | 값 |
|---|---|---|---|
| **V** | Visibility, 가시도 | 이 점과 광원 사이를 불투명 물체가 가리는가 | 0(그림자) ~ 1(밝음) |
| **T** | Transmittance, 투과색 | 이 점에 닿은 빛이 지나온 유리의 색 | RGB |
| **τ** (tau) | 투과율 | 유리가 빛을 통과시키는 비율 | `kGlassTransmittance = 0.9` |
| **Kd** | 확산색 | `rose_window.mtl`에 적힌 유리 조각의 색 | 예: blue = (0.04, 0.20, 0.67) |

### 2.2 수식 (`how_it_works.md`와 같은 식)

```text
T_g      = τ · Kd                                   (유리를 통과한 빛의 색)
L_result = L_d ⊙ T(P) · V(P)                        (표면에 닿는 빛)

fshader.glsl 실제 계산:
diffuse  = max(N·L, 0) · lightColor · lightIntensity · T
result   = (ambient + V · diffuse) · texColor
```

### 2.3 큐브맵 두 장

점광원은 사방으로 빛을 내므로, 광원을 둘러싼 정육면체 6면에 장면을 렌더링한 **큐브맵**으로 "방향별 정보"를 저장합니다.
두 큐브맵은 **같은 투영(90°, near 0.1, far 30)과 같은 6면 방향(`kCubeFaces`)**으로 렌더링되므로, 셰이더에서 **같은 방향 벡터 하나(`위치 - lightPos`)로 둘 다 조회**할 수 있습니다.

| | depth 큐브맵 (기존) | 투과색 큐브맵 (추가) |
|---|---|---|
| 그리는 물체 | `gothic_no_window.obj` (불투명) | `rose_window.obj` (유리만) |
| 텍스처 형식 | `GL_DEPTH_COMPONENT24`, 비교 모드 | `GL_RGBA16F` |
| 저장 값 | 광원~가장 가까운 물체 거리 / 30 | RGB = τ·Kd, A = 광원~가장 가까운 유리 거리 / 30 |
| 아무것도 없을 때 | 1.0 (멀다 → 밝음) | (0, 0, 0, 0) (**유리 없음 → 빛 없음**) |
| 텍스처 유닛 / Uniform | 1 / `shadowMap` | 4 / `transmissionMap` |
| 셰이더 sampler | `samplerCubeShadow` | `samplerCube` |

### 2.4 T 판정 규칙 (`fshader.glsl`, `volumetric.frag` 공통)

```glsl
vec4 glass = texture(transmissionMap, 위치 - lightPos);
```

| 조건 | T | 의미 |
|---|---|---|
| `useTransmission == 0` | (1, 1, 1) | 투과 패스를 안 돌린 경우: 기존 흰빛과 동일 |
| `glass.a <= 0` | (0, 0, 0) | 이 방향엔 유리가 없음 → 창으로 들어온 빛이 아님 |
| `거리/30 <= glass.a` | (1, 1, 1) | 점이 유리보다 광원 쪽 (창 바깥) → 아직 유리를 안 지남 |
| 그 외 | `glass.rgb` | 유리를 지나온 빛 = τ·Kd |

`GL_LINEAR` 필터링 덕분에 유리 조각 경계와 창 가장자리는 색이 부드럽게 섞입니다. 창살(`lead`, Kd ≈ 0.02)은 T ≈ 0이 되어 바닥에 **검은 선 무늬**로 비칩니다.

---

## 3. 장면 배치 변경

### 3.1 원본 장미창 제거 → `data/gothic_no_window.obj`

Sketchfab 원본 `gothic.obj` 안에는 **원래의 장미창(창살 + 유리)**이 포함되어 있었고, 팀에서 추가한 `rose_window.obj`가 그 바로 안쪽(틈 약 0.004)에 겹쳐 있었습니다.
광원을 창 바깥으로 옮기면 원본 창 부품이 depth 패스에 들어가 빛을 막기 때문에, **원본 창 부품만 뺀 사본**을 만들었습니다.

| 항목 | 내용 |
|---|---|
| 원본 파일 | `data/gothic.obj` — **수정하지 않음** |
| 새 파일 | `data/gothic_no_window.obj` — 재질은 기존 `gothic.mtl` 그대로 사용 |
| 제거 대상 | 바운딩 박스가 장미창 영역 `x∈[-4.25,-3.9], y∈[3.9,6.8], z∈[-1.9,1.0]` 안에 **완전히** 들어가는 오브젝트 188개 |
| 내역 | `Material.002` 유리 조각 186개 (`Cube.4xx`, `Cylinder.4xx`, `Plane.002/003` 등) + `Material.001` 창살 2개 (`Cylinder.601` 등) |
| 면 수 | 54,427 → 36,845 (17,582면 제거) |
| 남긴 것 | 벽(`Cube.393`, `Cube.528`, `Cube.660`), 돌 테두리(`Cylinder.467`), 박공 장식(`Cone.*`) 등 창 영역에 **걸치기만** 하는 부품 |
| 방식 | 해당 오브젝트의 `f`(면) 줄만 삭제. `v/vt/vn`(정점)은 그대로 두어 다른 면의 인덱스가 깨지지 않음 |

오브젝트 이름은 Blender 기본 이름이라 "창문"이라는 표시가 없습니다. 위치와 재질로 골랐고, 정면 투영 그림으로 창살·유리만 정확히 선택된 것과 벽에 둥근 구멍이 원래 뚫려 있는 것을 확인했습니다.

다시 만들어야 할 때(예: `gothic.obj`가 바뀐 경우) 아래 스크립트를 `data/`에서 실행합니다.

```python
# data/ 폴더에서 실행: python make_gothic_no_window.py
src = open('gothic.obj', 'rb').read().split(b'\n')
objs, cur = {}, None
for l in src:                                   # 1) 오브젝트별 바운딩 박스
    if l.startswith(b'o '):
        cur = l[2:].strip(); objs[cur] = [[1e9]*3, [-1e9]*3]
    elif l.startswith(b'v '):
        p = list(map(float, l.split()[1:4]))
        for i in range(3):
            objs[cur][0][i] = min(objs[cur][0][i], p[i]); objs[cur][1][i] = max(objs[cur][1][i], p[i])
box = ((-4.25, -3.9), (3.9, 6.8), (-1.9, 1.0))  # 장미창 영역 (x, y, z)
rm = {n for n, (mn, mx) in objs.items()
      if all(box[i][0] <= mn[i] and mx[i] <= box[i][1] for i in range(3))}
out, cur = [], None
for l in src:                                   # 2) 제거 대상의 면(f)만 빼고 복사
    if l.startswith(b'o '): cur = l[2:].strip()
    if cur in rm and l.startswith(b'f '): continue
    out.append(l)
open('gothic_no_window.obj', 'wb').write(b'\n'.join(out))
print(len(rm), 'objects removed')               # 188이 나와야 함
```

### 3.2 광원 위치

| | 이전 | 현재 |
|---|---|---|
| `lightPos` | (-4.0, 5.35, -0.46) — 장미창 **한가운데** | **(-5.0, 7.5, -0.46)** — 장미창 바깥, 약간 위 |
| 장미창 중심 | (-4.0, 5.35, -0.46) | 그대로 (`roseWindowCenter`) |

광원이 유리 평면 위에 있으면 성당 안쪽으로 가는 빛이 유리를 **통과하지 않아** 색이 입혀지지 않습니다. 그래서 광원을 창 뒤로 뺐습니다.
카메라는 충돌 감지로 밖에 나갈 수 없으므로 "내부만 표현한다"는 기존 방향은 그대로입니다.

위치는 메시에 직접 광선을 쏘는 시뮬레이션으로 골랐습니다 (장미창 원판 위 192점, 무작위 방향 4,000개).

| 후보 | 창으로 들어온 빛 중 테두리에 막힘 | 바닥(y≈0.5)에 닿은 광선 | 비고 |
|---|---|---|---|
| (-5.0, 5.35) | 7 / 192 | 6 | 거의 수평 → 무늬가 바닥에 거의 안 맺힘 |
| **(-5.0, 7.5)** | 16 / 192 | **101** | 바닥 x ≈ -2.2 ~ 0.2 (메뚜기 근처)에 무늬 |
| (-5.0, 8.5) | 43 / 192 | 17 | 너무 가팔라 테두리에 많이 막힘 |
| (-4.7, 7.0) | 10 / 192 | 85 | 무늬가 더 크게 퍼짐 (x ≈ -2.3 ~ 1.8) |

- 성당 **안쪽 표면**에 닿은 광선 중 창을 거치지 않은 것은 4,000개 중 **2개**뿐입니다. 벽이 나머지 방향을 막아 줍니다.
- x를 창(-4.0)에 가깝게 하면 바닥 무늬가 **커지고**, 멀게 하면 **작아집니다.** y를 높이면 무늬가 창 쪽 바닥으로 내려옵니다.

---

## 4. 파일별 동작

### 4.1 `ShadowMap.h / .cpp` — 투과색 큐브맵

```cpp
static constexpr float kGlassTransmittance = 0.9f;   // tau

void renderTransmission(Renderer& renderer, const Mesh& glassMesh, Material& glassMaterials,
                        const glm::mat4& glassModel, const glm::vec3& lightPos,
                        const Shader& glassShader);
```

- 생성자에서 1024×1024 `GL_RGBA16F` 큐브맵 + 전용 FBO + depth renderbuffer(가장 가까운 유리 선택용)를 만듭니다.
- `renderTransmission()`은 `render()`와 같은 투영·6면으로 유리만 그립니다. `Renderer::draw()`가 SubMesh마다 `material.diffuse`(Kd)를 넘겨 줍니다.
- clear color를 `(0,0,0,0)`으로 두어 "유리 없음"을 표시하고, 끝나면 clear color·컬링·depth test 상태를 되돌립니다.
- `bind()`는 유닛 1(depth)과 유닛 4(투과색)를 함께 바인딩하고, `applyUniforms()`는 `transmissionMap`, `useTransmission`도 설정합니다.
- 따라서 `VolumetricLight`는 **C++ 수정 없이** 투과색 큐브맵을 받습니다 (`render()` 안에서 이미 `bind()`/`applyUniforms()`를 호출).

### 4.2 `shaders/shadow_glass.frag` (새 파일) — 투과 패스

버텍스는 `shadow_depth.vert`를 재사용합니다 (`worldPosition` 출력).

```glsl
FragColor = vec4(glassTransmittance * material.diffuse,                         // RGB = tau * Kd
                 max(length(worldPosition - lightPos) / shadowFarPlane, 1e-4)); // A = 유리까지 거리
```

A = 0은 "유리 없음" 표시이므로 최솟값 `1e-4`를 둡니다.

### 4.3 `shaders/fshader.glsl` — 표면 색 그림자

- `lightTransmittance()` 추가 (2.4절 규칙).
- 확산광을 `diff * lightColor * lightIntensity * T`로 계산하고, 기존 그림자 `lightVisibility()`(1탭)는 그대로 곱합니다.
- 새 Uniform: `transmissionMap`, `useTransmission`, `lightColor`, `lightIntensity`.
- **PCF는 아직 적용하지 않았습니다** (9절 참고).

### 4.4 `shaders/glass.glsl` — 장미창 표면

광원이 창 뒤에 있으므로, 안에서 보이는 유리 색 = 유리를 통과해 들어온 빛입니다.

```glsl
color = glassTransmittance * Kd * lightColor * lightIntensity   // 투과광 (바닥 색 그림자와 같은 식)
      + 0.15 * Kd                                               // 빛이 약해도 완전히 검지 않게
      + 0.25 * Ke;                                              // 기존 MTL 발광색을 약하게 유지
```

이전에는 광원과 무관하게 `0.55·Kd + Ke`로 고정 색이었습니다.

### 4.5 `shaders/volumetric.frag` — 색 빛줄기 (Ray Marching)

기존 Ray Marching 루프(카메라→표면 128샘플)에서 **빛이 닿는 샘플만** 투과색을 조회해 곱합니다.

```glsl
vec3 glassColor = visibility > 0.0 ? getGlassTransmittance(samplePos - lightPos, distanceToLight)
                                   : vec3(0.0);
scattering += lightColor * glassColor * visibility * attenuation * SCATTERING * transmittance * stepSize;
```

- 루프 안(비균일 제어 흐름)이라 `textureLod(..., 0.0)`로 조회합니다.
- 기존 변수 `transmittance`는 **안개에 의한 감쇠**(exp(-EXTINCTION·거리))이고, 유리 색은 `glassColor`입니다. 이름을 혼동하지 않도록 주의합니다.
- 빛줄기 색은 이제 유리가 담당하므로, `main.cpp`는 `amber`의 Ke 대신 `lightColor * volumetricStrength`를 넘깁니다.

### 4.6 `src/main.cpp`

```cpp
Mesh gothic(getPath("data/gothic_no_window.obj"));          // 원본 창 제거본

constexpr glm::vec3 roseWindowCenter{-4.0f, 5.35f, -0.46f}; // 장미창(유리 메시) 위치
constexpr glm::vec3 lightPos{-5.0f, 7.5f, -0.46f};          // 창 바깥 광원
constexpr glm::vec3 lightColor{1.0f, 0.95f, 0.85f};         // 유리를 지나기 전 빛 색
constexpr float lightIntensity = 1.5f;
constexpr float volumetricStrength = 0.6f;

shadowMap.render(renderer, gothic, model, lightPos, depthShader);                 // ① V
shadowMap.renderTransmission(renderer, stgl, stgl_material, glassModel, lightPos,  // ② T
                             glassShadowShader);
shadowMap.bind();
shadowMap.applyUniforms(shader, lightPos);
shader.setVec3("lightColor", lightColor);
shader.setFloat("lightIntensity", lightIntensity);
// glass_shader에도 lightColor, lightIntensity, glassTransmittance 설정
...
volumetric.render(..., shadowMap, lightPos, lightColor * volumetricStrength);
```

`gothic` 메시는 충돌 감지(`collider.build`)에도 쓰이므로 충돌 메시에서도 원본 창 자리가 비게 됩니다 (8절).

---

## 5. 렌더링 순서

```text
[시작 시 1회]
  render()              : gothic_no_window → depth 큐브맵 (유닛 1)
  renderTransmission()  : rose_window      → 투과색 큐브맵 (유닛 4)
  bind() / applyUniforms() + lightColor, lightIntensity 설정

[매 프레임]
  beginScene()
    gothic      (fshader.glsl)  : V, T 조회 → 색 그림자
    rose_window (glass.glsl)    : 투과광으로 빛나는 유리
    grasshopper (fshader.glsl)
  endScene()
  volumetric.render()           : Ray Marching, 샘플마다 V, T 조회 → 색 빛줄기
```

---

## 6. 조절 가능한 값

| 값 | 위치 | 기본값 | 효과 |
|---|---|---|---|
| `lightPos` | `main.cpp` | (-5.0, 7.5, -0.46) | 바닥 무늬의 위치·크기 (3.2절) |
| `lightColor` | `main.cpp` | (1.0, 0.95, 0.85) | 유리를 지나기 전 빛 색 (따뜻한 햇빛) |
| `lightIntensity` | `main.cpp` | 1.5 | 바닥 색 그림자 + 유리 밝기 |
| `volumetricStrength` | `main.cpp` | 0.6 | 빛줄기 세기 |
| `kGlassTransmittance` | `ShadowMap.h` | 0.9 | τ. 바닥·유리·빛줄기에 공통 적용 |
| `kGlassAmbient` | `glass.glsl` | 0.15 | 유리 최소 밝기 |
| `kEmissionScale` | `glass.glsl` | 0.25 | MTL Ke 반영 비율 |
| `ambientStrength` | `fshader.glsl` | 0.3 | 실내 전체 밝기 (기존 값). 낮출수록 색 그림자가 또렷해짐 |

- 장면 버퍼는 `RGBA16F`라 1.0보다 밝은 값도 저장되지만 **톤매핑이 없어** 최종 화면에서 1.0으로 잘립니다. 유리가 하얗게 날아가면 `lightIntensity`를 낮춥니다.
- MTL의 `d`(dissolve)가 모든 유리에서 1.0이라 τ는 재질별 값 대신 상수 하나를 씁니다.

---

## 7. 변경 파일 목록

| 파일 | 변경 |
|---|---|
| `data/gothic_no_window.obj` | **새 파일** — 원본 장미창 부품 188개 제거본 |
| `include/renderer/ShadowMap.h` | `renderTransmission()`, `kGlassTransmittance`, 투과 리소스 멤버 추가 |
| `src/renderer/ShadowMap.cpp` | 투과색 큐브맵 생성/해제/렌더링, `bind()`·`applyUniforms()` 확장 |
| `shaders/shadow_glass.frag` | **새 파일** — 투과 패스 Fragment Shader |
| `shaders/fshader.glsl` | T 조회, `lightColor`·`lightIntensity` 적용 |
| `shaders/glass.glsl` | 투과광 기반 유리 색 |
| `shaders/volumetric.frag` | Ray Marching 샘플마다 T 적용 |
| `src/main.cpp` | 로드 경로, 광원 위치·색·세기, 투과 패스 호출, Uniform 설정 |
| `docs/shadow.md` | API·Uniform·텍스처 유닛 표 갱신 |

`Renderer`, `VolumetricLight.h/.cpp`, `CMakeLists.txt`, `build.bat`은 수정하지 않았습니다. (새 `.cpp` 없음, 셰이더는 실행 시 로드)

---

## 8. 제약 및 주의사항

- **광원은 반드시 창 바깥**에 있어야 합니다. 안쪽에 두면 실내로 가는 빛이 유리를 지나지 않아 T = 0(어둠) 또는 색 없는 빛이 됩니다.
- **유리를 depth 패스(`render()`)에 넣지 않습니다.** 넣으면 유리 뒤가 전부 그림자가 됩니다.
- **원본 `gothic.obj`로 되돌리면** 원본 창 부품이 빛을 막아 색 그림자가 사라집니다.
- **충돌 메시 구멍:** 원본 창을 뺐으므로 충돌 감지에서도 높이 약 4.15~6.55 m의 창 자리가 비어 있습니다. 카메라가 그 높이에 갈 수 있다면 밖으로 나갈 수 있으니 확인이 필요합니다.
- **그림자를 드리우는 메시는 성당 하나뿐**입니다. 메뚜기는 아직 그림자를 만들지 않습니다 (`render()`가 메시 1개만 지원, `shadow.md` 8절).
- **정적 전용:** 광원·유리를 움직이려면 매 프레임 `render()`와 `renderTransmission()`을 다시 호출해야 합니다 (유리 6.8만 면 × 6방향이라 비쌈).
- **볼류메트릭 비용:** 빛이 닿는 샘플마다 텍스처 조회가 1회 늘어납니다 (최대 128회/픽셀). 느리면 `STEP_COUNT`를 줄입니다.
- 셰이더는 실행 시 컴파일됩니다. GLSL 오류는 실행 직후 콘솔(`build-cl/run.log`)에 `Shader compilation failed`로 출력됩니다.

---

## 9. 다음 작업 후보

- **3×3 PCF** — `fshader.glsl`의 `lightVisibility()`만 바꾸면 됩니다. 비교를 위해 `usePCF` Uniform + 키 토글을 두는 방법을 권장합니다.
- 메뚜기 등 여러 메시를 depth 패스에 추가.
- 톤매핑(`Compositer`)으로 밝은 유리가 하얗게 잘리는 문제 개선.
- 볼류메트릭 문서(`volumetric.md`)의 "Colored Shadow는 아직 구현되지 않음" 문단 갱신 (모듈 담당자 확인 필요).

---

## 10. 문제 해결

| 증상 | 원인 후보 | 확인 |
|---|---|---|
| 실내가 ambient만 있고 직사광이 전혀 없음 | 투과 큐브맵이 비어 있음 (유리가 안 그려짐), 광원이 창 안쪽 | `renderTransmission()` 호출 여부, `glassModel`이 메인 패스와 같은지, `lightPos` |
| 색 없이 흰빛만 들어옴 | `useTransmission == 0`, 셰이더 Uniform 이름 불일치 | `applyUniforms()`가 `renderTransmission()` **뒤**에 호출되는지 |
| 바닥 무늬가 안 보임 | 무늬가 다른 곳(벽)에 맺힘 | `lightPos`의 y를 높이거나 x를 창에 가깝게 (3.2절 표) |
| 창 전체가 그림자 | 원본 창 부품이 남아 있음 / 유리가 depth 패스에 들어감 | `gothic_no_window.obj` 로드 여부, `render()` 인자 |
| 빛줄기가 너무 밝거나 하얗게 뜸 | 세기 과다 | `volumetricStrength`, `lightIntensity` 낮추기 |
| 유리가 하얗게 날아감 | 톤매핑 없음 | `lightIntensity` 낮추기 |
| 무늬가 반대로/어긋나게 맺힘 | 두 큐브맵의 투영·면 방향 불일치 | `kCubeFaces`, 투영 행렬을 `render()`와 동일하게 유지 |

---

## 11. AI / 협업 작업 지침

이 문서를 프롬프트로 사용할 때 지켜야 할 규칙입니다.

- 색 그림자 관련 GPU 리소스(큐브맵, FBO)는 `ShadowMap.h/.cpp`에만 둡니다. `main.cpp`에는 호출과 조절 상수만 둡니다.
- main의 호출 순서: `render()` → `renderTransmission()` → `bind()` → `applyUniforms()` → `lightColor`/`lightIntensity` 설정.
- 두 큐브맵은 **같은 투영과 같은 `kCubeFaces`**를 써야 합니다. 한쪽만 바꾸지 않습니다.
- T 판정 규칙(2.4절)은 `fshader.glsl`과 `volumetric.frag`에 같은 내용으로 들어 있습니다. 한쪽을 바꾸면 다른 쪽도 같이 바꿉니다.
- τ는 `PointShadowMap::kGlassTransmittance` 하나로 관리하고, `glass.glsl`에는 `glassTransmittance` Uniform으로 전달합니다. 셰이더에 숫자를 따로 적지 않습니다.
- 텍스처 유닛 0~4는 예약되어 있습니다 (4 = `transmissionMap`).
- 유리 메시는 depth 패스에 넣지 않습니다. 원본 창이 포함된 `gothic.obj`를 다시 쓰지 않습니다.
- `volumetric.frag`의 `transmittance`(안개 감쇠)와 `glassColor`(유리 투과색)를 혼동하지 않습니다.
- Uniform 이름: `transmissionMap`, `useTransmission`, `lightColor`, `lightIntensity`, `glassTransmittance`, `material.diffuse`.

---

**모듈 책임 요약**

- **Shadow (`PointShadowMap`)**: depth 큐브맵(V) + 투과색 큐브맵(T) 생성·렌더링·바인딩·Uniform 설정
- **표면 셰이더 (`fshader.glsl`)**: `빛 × T × V` 합성
- **유리 셰이더 (`glass.glsl`)**: 투과광으로 빛나는 장미창
- **볼류메트릭 (`volumetric.frag`)**: Ray Marching 샘플마다 `빛 × T × V` 누적
- **main**: 장면 배치(광원 위치, `gothic_no_window.obj`)와 조절 상수
