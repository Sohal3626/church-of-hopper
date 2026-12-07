# Mesh-based 3D Collision (`docs/collision.md`)

성당 건축물 및 제단 등 정적 3D 메시의 삼각형 데이터를 공간 분할 그리드로 색인하여 실시간 1인칭 충돌 해결, 계단 보정, 성당 외부 이탈 방지를 처리하는 `MeshCollider` 모듈 명세입니다.

## 1. 관련 파일

* `include/camera/Collision.h`
* `src/camera/Collision.cpp`

## 2. 다중 메시 등록 및 공간 분할 구조

* **메시 누적 등록 (`build`, `addMesh`)**: `MeshCollider::build()`로 기존 버퍼를 초기화하고 베이스 성당 메시(`gothic_no_window.obj`)를 등록한 뒤, `MeshCollider::addMesh()`를 호출해 추가 장식 오브젝트(`altar.obj` 등)를 단일 충돌 공간에 병합합니다.
* **월드 정점 전처리**: 등록 시 전달된 `model` 변환 행렬을 적용해 모든 삼각형 정점을 월드 좌표계로 즉시 변환하고, 단위 법선(`normal`) 및 축 정렬 바운딩 박스(AABB)를 사전에 캐싱합니다.
* **2D XZ 공간 분할 그리드**: 전체 월드를 `cellSize = 0.5f` 단위의 2D 균일 그리드로 분할해 삼각형 인덱스를 배치합니다. 충돌 검사 시 `collectCandidateTriangles()`가 플레이어 AABB와 겹치는 셀의 삼각형만 `std::unordered_set`으로 중복 제거 수집합니다.

## 3. 수평 원기둥 충돌 해결 (`resolveHorizontal`)

* **플레이어 충돌체 모델링**: 반지름 `radius = 0.25f`, 유효 수직 높이 구간 `[footY + stepHeight, footY + playerHeight]` (기본값 `[0.35f, 1.75f]`)의 수평 원기둥 형태로 단순화합니다.
* **바닥면 필터링 및 에지 클리핑**: 단위 법선의 Y 성분 절대값 $\lvert \text{normal}.y \rvert \ge 0.60$인 완만한 경사면은 벽 충돌 대상에서 제외합니다. 벽체 삼각형은 충돌 원기둥의 높이 구간으로 절단(Clip)한 에지와 플레이어 XZ 좌표 간 최단 거리(`closestPointOnClippedEdgeXZ`)를 계산하고, 관통 깊이만큼 수평 방향으로 밀어냅니다.
* **모서리 끼임 방지**: 두 벽면이 만나는 코너에서 진동하거나 끼이는 현상을 막기 위해 프레임당 최대 3회의 이완(Relaxation) 반복 루프를 수행합니다.

## 4. 지면 높이 추적, 계단 보정 및 외부 이탈 방지 (`resolveMovement`)

* **다중 프로브 지면 검출 (`findGroundY`)**: 바닥 메시의 버텍스 틈새나 요철로 인한 판정 누락을 막기 위해 플레이어 중심점과 사방 4개 지점(`offset = radius * 0.5f`)을 교차 샘플링(`sampleSingleGroundY`)합니다.
* **계단 오르내리기 및 중력 보정**: 검출된 지면 높이(`targetFootY`)가 현재 발바닥보다 높고 `stepHeight` (`0.35f`) 이내일 경우 `glm::mix`를 통해 부드럽게 상승합니다. 지면이 더 낮을 경우 중력 가속도($18.0\text{ m/s}^2$)를 적용해 자연스럽게 하강 낙하를 처리합니다.
* **벽면 슬라이딩을 통한 외부 이탈 방지**: 목표 위치 아래에 지면 삼각형이 존재하지 않는 경우(성당 외부 낭떠러지 영역)를 감지해, X축 단독 이동(`slideX`) 및 Z축 단독 이동(`slideZ`)의 유효성을 각각 검증한 뒤 허용된 축으로만 미끄러지도록 위치를 제한합니다.

## 5. 주요 파라미터

| 파라미터 | 기본값 | 설명 |
|---|---|---|
| `radius` | `0.25f` | 플레이어 수평 충돌 원기둥 반지름 ($\text{m}$) |
| `playerHeight` | `1.75f` | 발바닥 기준 플레이어 시점 높이 ($\text{m}$) |
| `stepHeight` | `0.35f` | 계단 및 단차 자동 등반 허용 높이 ($\text{m}$) |
| `cellSize` | `0.5f` | 2D XZ 공간 분할 그리드 셀 크기 ($\text{m}$) |
| 중력 가속도 계수 | `18.0f` | 지면 미착지 시 초당 낙하 속도 보정값 ($\text{m/s}^2$) |