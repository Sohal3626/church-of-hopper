# Interaction Attraction & 2D HUD (`docs/interaction.md`)

제단 위 소품(메뚜기·라이터·양초)과의 시야 기반 상호작용, 1인칭 양손 뷰모델 장착, 4단계 불 붙이기 어트랙션(`CandleAttraction`), 그리고 초기 버전 크로스 플랫폼 2D 안내 문구 렌더러(`HudText`)의 구현 문서입니다.

## 1. 관련 파일

* **상호작용 및 점화 어트랙션**: `include/interaction/CandleAttraction.h`, `src/interaction/CandleAttraction.cpp`
* **2D HUD 렌더러 (초기 버전)**: `include/renderer/HudText.h`, `src/renderer/HudText.cpp`
* **재질 및 셰이더 연동**: `data/props_unlit.mtl`, `data/props.mtl`, `shaders/fshader.glsl`

## 2. 2D HUD 안내 문구 렌더러 — 초기 버전 (`HudText`)

외부 UI 프레임워크(ImGui)나 폰트 라이브러리(FreeType) 없이 플랫폼 내장 리소스만을 활용해 화면 중앙 하단(`screenHeight * 0.22f`)에 흰색 한글 상호작용 프롬프트를 렌더링합니다.

### 2.1 크로스 플랫폼 텍스트 텍스처 생성 (`createTextTexture`)

* **Windows 환경 (`#ifdef _WIN32`)**: OS 내장 GDI API(`CreateCompatibleDC`, `CreateFontW`, `CreateDIBSection`, `DrawTextW`)를 호출합니다. `'맑은 고딕'`(34px Bold) 글꼴을 사용하며, OpenGL 텍스처 좌표계(Bottom-Up)에 맞춰 양수 높이 DIB 섹션을 할당하고 래스터화된 안티앨리어싱 밝기를 RGBA 텍스처의 Alpha 채널로 매핑합니다.
* **비-Windows / macOS 환경 (`#else`)**: 외부 폰트 엔진 없이 내장 $16 \times 16$ 비트맵 글리프 테이블(`uint16_t glyphs`)을 참조해 텍스처 픽셀 배열로 변환 및 업스케일링합니다.

### 2.2 2D 오버레이 렌더링 파이프라인 (`draw`)

3D 씬과 볼류메트릭 후처리 패스가 끝난 뒤 기본 프레임버퍼(`0`)에 최종 합성합니다.

1. `glDisable(GL_DEPTH_TEST)` 및 `glEnable(GL_BLEND)` (`GL_SRC_ALPHA`, `GL_ONE_MINUS_SRC_ALPHA`) 활성화
2. 단위 사각형 쿼드 VAO(`[0, 1] x [0, 1]`)와 `uRect`(픽셀 좌표 및 크기), `uScreenSize` 유니폼을 버텍스 셰이더(`kHudVertSrc`)에 전달해 NDC 좌표로 변환
3. 프래그먼트 셰이더(`kHudFragSrc`)에서 `uTextTex` 알파 채널을 샘플링하고 `alpha <= 0.01` 픽셀을 `discard` 처리한 뒤 `vec4(uColor.rgb, alpha)` 출력

## 3. 근접 및 시야 기반 상호작용 판정 (`CandleAttraction`)

매 프레임 `CandleAttraction::update()`에서 플레이어 위치와 제단 소품 간의 거리 및 시야 내 포함 여부를 평가하여 활성 프롬프트(`activePrompt`)를 결정하고, `'E'` 키 엣지 입력(`currentE && !prevE`) 시 상태를 전환합니다.

| `activePrompt` | 화면 출력 문구 | 발동 조건 | `E` 키 입력 시 동작 |
|---|---|---|---|
| `1` | `"e:상호작용"` | 메뚜기(`grasshopperPos`) 수평 거리 `1.15m` 이내, `Frustum::containsPoint` 통과, 시선 내적 `> 0.55f` | 메뚜기 숨김 처리 (`grasshopperVisible = false`) |
| `2` | `"e: 라이터 챙기기"` | 제단 위 라이터 미보유 상태에서 근접 및 시선 조건 충족 | `hasLighter = true`, 왼손 뷰모델 장착 |
| `3` | `"e: 양초 챙기기"` | 제단 위 양초 미보유 상태에서 근접 및 시선 조건 충족 | `hasCandle = true`, 오른손 뷰모델 장착 |
| `4` | `"e: 불 붙이기"` | `hasLighter && hasCandle` 보유 및 양초 미점화 상태 | `IgnitePhase::IgnitingLighter` 진입 (4단계 점화 시작) |

## 4. 1인칭 양손 뷰모델 및 점화 전 불꽃 숨김

* **카메라 역뷰 행렬(`invView`) 기반 뷰모델 배치**: 획득한 소품은 카메라 로컬 공간의 기본 대기 위치(왼손 `leftHandRest`, 오른손 `rightHandRest`)에 배치된 뒤 `invView = glm::inverse(view)` 행렬을 곱해 월드 행렬을 산출합니다. 이를 통해 시점 회전이나 이동 중에도 화면 좌·우측 하단에 고정됩니다.
* **점화 전 불꽃 서브메시 제거**: `candle.obj`의 `Candle_Flame` 서브메시가 초기 상태에서 보이지 않도록 `data/props_unlit.mtl`에서 불투명도를 `d 0.0`으로 지정하고 `shaders/fshader.glsl`에서 알파 컷오프(`if (alpha <= 0.01) discard;`)를 수행합니다. 점화 완료(`candleLit == true`) 시 원본 `data/props.mtl`로 교체되어 불꽃이 나타납니다.

## 5. 4단계 불 붙이기 애니메이션 (`IgnitePhase`)

`igniteTimer` 누적 시간과 `smoothStep01` 보간 함수를 사용해 손동작 애니메이션을 수행합니다.

1. **`IgnitingLighter` (`0.00초 ~ 0.45초`)**: 왼손 라이터를 살짝 들어 올리며 점화 동작을 취하고, `0.25초` 시점에 라이터 3D 불꽃을 켭니다(`lighterLit = true`).
2. **`MovingToCandle` (`0.00초 ~ 0.70초`)**: 불 켜진 라이터가 양초 심지 높이(`leftHandIgniteTarget = (0.085, -0.10, -0.46)`)로 이동하며 Z축 기준 `-34도` 기울어지고, 오른손 양초도 중앙(`rightHandCandleTarget = (0.15, -0.19, -0.46)`)으로 모입니다.
3. **`LightingCandle` (`0.00초 ~ 0.50초`)**: 라이터 불꽃을 심지 옆에 유지하며, `0.30초` 시점에 양초 점화(`candleLit = true`)를 완료합니다.
4. **`Returning` (`0.00초 ~ 0.55초`)**: 라이터가 왼손 기본 위치로 복귀하며 소등(`lighterLit = false`)되고, 오른손의 양초는 점화된 상태를 유지합니다.

## 6. 3D 라이터 불꽃 및 플리커링 보조 점광원 연출

* **절차적 3D 불꽃 메시 (`initFlameVisual`, `drawFlame`)**: 16 슬라이스 × 10 스택의 눈물방울 회전체 메시를 생성하고, 버텍스 셰이더에서 높이 제곱(`pos.y * pos.y`)에 비례한 실시간 삼각함수 스웨이(Sway) 변위를 적용해 흔들리는 불꽃을 표현합니다.
* **성당 내부 동적 조명 피드백 (`torchLit`)**: 라이터 또는 양초에 불이 켜져 있을 때(`isAnyFlameLit()`), 불꽃 월드 좌표(`activeTorchPos`)와 플리커링 세기(`torchIntensity`)를 `shaders/fshader.glsl`에 전달해 따뜻한 오렌지빛(`torchColor = (1.0, 0.62, 0.22)`) 거리 감쇠 조명을 주변 건축물에 비춥니다.

```glsl
// shaders/fshader.glsl 점광원 감쇠 및 누적 처리
if (torchLit) {
    vec3 toTorch = torchPos - FragPos;
    float distTorch = length(toTorch);
    vec3 torchDir = toTorch / max(distTorch, 0.0001);
    float diffTorch = max(dot(norm, torchDir), 0.0);
    float attenuation = 1.0 / (1.0 + 0.9 * distTorch + 2.2 * distTorch * distTorch);
    result += diffTorch * torchColor * torchIntensity * attenuation * baseColor;
}
```