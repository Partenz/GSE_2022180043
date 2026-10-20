# 아르카디온 — OpenGL용 경량 모델

발을 다시 만든 경량 모델에 꼬리 가시·날개막·입의 수정 사항을 반영했습니다. 정확한 삼각형 수와 검증 결과는 `asset_stats.json`에 있습니다.

| 모델 | 삼각형 | 원본 대비 감소 |
| --- | ---: | ---: |
| 수정된 하이 폴리곤 | 1,317,304 | — |
| LOD0 · 근거리 | 77,955 | 94.08% |
| LOD1 · 원거리 | 27,932 | 97.88% |

arcmesh 파일 크기는 LOD0 약 4.71MB, LOD1 약 2.46MB입니다. GPU 업로드 후 텍스처 없이 한 번의 인덱스 그리기로 표시할 수 있습니다.

## 파일 선택

- **`Arcadion_GameReady.blend`**: 아르카디온 LOD0 메시 **한 개만** 들어 있는 편집용 모델. 카메라·조명·발판·배경·Empty·숨겨진 중복 몸체를 모두 제거했습니다. LOD1은 아래 별도 내보내기 파일에만 있습니다.
- **`Arcadion_LOD0.glb` / `Arcadion_LOD1.glb`**: glTF 로더가 있는 경우 사용할 범용 파일. 재질·노멀·좌표를 포함하고 외부 이미지 의존성이 없습니다.
- **`Arcadion_LOD0.obj` / `Arcadion_LOD1.obj`**: OBJ 로더용 파일. 각각 같은 이름의 `.mtl`과 함께 사용하세요.
- **`Arcadion_LOD0.arcmesh` / `Arcadion_LOD1.arcmesh`**: 아래 C++ 로더로 직접 읽을 수 있는 단일 인덱스 메시. 정점 색과 발광 값이 들어 있어 텍스처 없이 사용할 수 있습니다.
- **`Arcadion_GameReady_Beauty.png` / `Arcadion_Feet_Detail.png`**: 전체·발 확대 렌더.
- **`Arcadion_Tail_Fixed.png` / `Arcadion_Wing_Fixed.png` / `Arcadion_Mouth_Fixed.png`**: 수정한 꼬리 가시·날개·입 확대 이미지. 렌더용 카메라와 조명은 임시 생성 후 삭제하며 저장 모델에는 포함하지 않습니다.

`Arcadion_Feet_Front.png`와 `Arcadion_Hind_Feet.png`에서 앞발 정면과 뒷발 접합부를 추가로 확인할 수 있습니다.

## 꼬리·날개·입 수정

- 등과 꼬리 가시 25개의 뿌리를 실제 피부 안에 심었습니다. 꼬리가 옆으로 휘어진 위치까지 따라갑니다. `asset_stats.json`에 피부에 대한 부호 있는 거리를 기록했고, 모두 음수인 내부 위치입니다.
- 날개마다 여섯 구획의 경계 정점을 공유하는 **하나의 연결된 표면**을 만들었습니다. 어깨·몸통 연결부도 같은 표면에 포함했습니다. LOD0와 LOD1 모두 날개당 1,221정점·2,340삼각형을 유지하여 구획별 감량으로 생기던 틈을 방지했습니다.
- 치열 앞의 검은 원통형 입 선을 삭제했습니다.
- GLB·OBJ·arcmesh뿐 아니라 편집용 `.blend`에도 신체 외 오브젝트가 없습니다.

## 발과 발톱 수정

둥근 덩어리처럼 합쳐졌던 기존 발을 잘라내고 네 발을 다시 만들었습니다. 발마다 세 개의 앞발가락과 안쪽으로 벌어진 한 개의 발가락이 있으며, 발가락 사이에 틈이 있습니다. 발목에서 발바닥으로 이어지는 체중 지지 부위와 발가락 관절, 발가락 위의 넓은 비늘을 추가했습니다.

발톱은 마지막 발가락 마디 안쪽에서 시작하는 곡선형 각질 구조로 만들었습니다. 뿌리는 어둡고 두껍게, 끝은 밝고 가늘게 처리했습니다. 발톱이 모두 나란히 앞으로 나오는 형태를 없애고 발가락이 벌어진 방향에 맞춰 배치했습니다. 네 발 전체에 발톱은 16개입니다.

기존 발 윗부분이 발목 아래에 남지 않도록 절단 높이를 2.15m로 올렸습니다. 새 발목을 다리 기울기에 맞춰 연결하고, 접합 부위의 메시를 세분화한 뒤 국소적으로 평활화하여 돌출된 경계를 다듬었습니다. 발등에는 엇갈린 비늘, 발가락에는 가로 비늘, 발목에는 둘레를 감싸는 비늘을 추가했습니다. 비늘 가장자리는 실제 피부 표면에 맞춰 배치합니다. 각 발의 비늘 수는 `asset_stats.json`에 기록합니다.

비늘은 윤곽과 가운데 융기를 유지하는 단순 메시로 교체했습니다. 몸통·날개막·뿔·치아는 부위별 예산으로 줄여 발가락 디테일이 전역 감량 때문에 사라지지 않게 했습니다. 두 LOD 모두 명시적인 삼각형 메시입니다.

## 좌표와 재질

내보낸 GLB·OBJ·arcmesh는 **오른손 좌표계, Y-up, 머리 방향 +Z, 단위 m**입니다. Blender 편집 장면은 Z-up이며 변환식은 `(x, y, z) → (x, z, -y)`입니다. 원점은 기존 모델의 바닥 중심입니다.

색은 linear RGB이며 비늘의 입체감은 메시로 유지됩니다. Blender 전용 절차형 노이즈·범프는 범용 재질에서 제거했습니다. 제공 UV는 겹치는 평면 좌표이므로 텍스처 페인팅용 UV 아틀라스가 아닙니다. 현재 모델에는 텍스처 베이크, 스켈레톤, 스킨 웨이트와 애니메이션이 없습니다.

## OpenGL에 직접 올리기

현재 프로젝트의 `MeshCache`는 기본 도형을 위한 자체 캐시입니다. 이번 작업에서 게임 소스의 렌더링 경로나 VS 프로젝트는 변경하지 않았습니다. 아래 파일은 모델을 읽고 별도의 3D 그리기 경로에 연결할 수 있는 예제입니다.

1. 사용하는 OpenGL 로더 헤더(`glew.h` 등) 뒤에 `ArcMeshOpenGL.hpp`를 포함하세요. C++17 이상이 필요합니다.
2. OpenGL 컨텍스트가 활성화된 상태에서 로드·업로드하고, GPU 버퍼를 계속 재사용하세요.

```cpp
auto cpu = arcadion::Load(L"Art/Arcadion/GameReady/Arcadion_LOD0.arcmesh");
auto gpu = arcadion::Upload(cpu);
// 셰이더와 아래 uniform, depth test 등을 설정한 뒤:
arcadion::Draw(gpu);
// OpenGL 컨텍스트가 종료되기 전:
arcadion::Destroy(gpu);
```

`Arcadion.vs`와 `Arcadion.fs`는 OpenGL 3.3용 정점 색·발광 예제입니다. `uMVP`, `uNormalMatrix`, `uLightDirection`을 설정하세요. `uNormalMatrix`는 `transpose(inverse(mat3(model)))`이고, 광원 방향은 표면에서 광원을 향하는 월드 방향입니다. 깊이 검사를 켜고, 얇은 날개와 비늘의 양면을 표시하려면 face culling을 끄세요. 예제 fragment shader는 감마 변환까지 수행하므로 `GL_FRAMEBUFFER_SRGB`를 끄세요. 기존 HDR 후처리에 연결할 경우 톤 매핑과 감마 변환 부분을 제거하고 linear 색을 출력하세요.

arcmesh는 재질 색·발광을 정점에 저장하므로 모델 전체를 **한 번의 `glDrawElements`**로 그립니다. GLB는 재질별 primitive로 나뉩니다. 버퍼는 `GL_STATIC_DRAW`, 인덱스 타입은 `GL_UNSIGNED_INT`입니다. `GpuMesh`를 복사해도 GL 자원의 소유권이 새로 생기는 것은 아니므로 한 곳에서만 해제하세요. 업로드와 그리기 예제는 VAO·VBO 바인딩을 변경하므로 기존 렌더러의 상태를 다시 설정해야 합니다.

## arcmesh 바이너리 형식

모든 숫자는 little-endian입니다. 파일 헤더는 24바이트입니다.

| 오프셋 | 데이터 |
| --- | --- |
| 0 | 8바이트 magic `ARCADM01` |
| 8 | uint32 version = 1 |
| 12 | uint32 정점 수 |
| 16 | uint32 인덱스 수 |
| 20 | uint32 정점 stride = 52 |
| 24 | 정점 배열, 다음에 uint32 인덱스 배열 |

정점 하나는 float32 13개입니다.

| 속성 위치 | 바이트 오프셋 | 값 |
| --- | --- | --- |
| 0 | 0 | position xyz |
| 1 | 12 | normal xyz |
| 2 | 24 | uv |
| 3 | 32 | color rgba |
| 4 | 48 | emission strength |

좌표가 같은 정점이라도 노멀·재질이 다르면 별도 GPU 정점입니다. 따라서 GPU 정점 수는 Blender의 메시 정점 수와 다를 수 있습니다. LOD0/LOD1은 같은 포맷이므로 두 버퍼를 미리 올리고 화면에서 차지하는 크기에 따라 선택할 수 있습니다.

## 검증 및 재생성

생성 과정에서 유효한 정점 좌표, 인덱스 범위, 퇴화 삼각형 제거와 바이너리 재읽기를 검사합니다. `check_loader.cpp`는 실제 C++ 로더로 파일을 읽는 검증 도구이며 `check_opengl_compile.cpp`는 이 프로젝트의 GLEW 선언과 업로드 예제의 컴파일 호환성을 검사합니다. 게임 실행 중 GPU 렌더링과 FPS 측정은 별도입니다.

최종 검증에서 GLB·OBJ·arcmesh의 삼각형 수 일치, GLB 및 arcmesh의 모든 노멀 길이, 정상 파일의 C++ 로드, 잘못된 형식의 거부를 확인했습니다. C++17 로더와 이 프로젝트 GLEW를 사용하는 업로드 예제의 컴파일 검사도 통과했습니다. `export_validation.json`에 기록했습니다. 전체와 발 확대 렌더를 확인했습니다.

프로젝트 루트에서 다음 명령으로 원본으로부터 다시 만들 수 있습니다. 출력 경량 파일은 덮어씁니다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python 'Art\Arcadion\create_game_asset.py'
```
