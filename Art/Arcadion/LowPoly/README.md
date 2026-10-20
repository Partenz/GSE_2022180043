# 아르카디온 로우폴리

수정된 GameReady 모델에서 파생한 별도 경량 버전입니다. 기존 모델은 변경하지 않았습니다.

- 삼각형: 14,968개 (GameReady 77,955개 대비 80.8% 감소)
- GPU 정점: 14,012개 (재질/노멀 경계 분리 포함)
- arcmesh: 908,264바이트
- 몸체 메시 한 개, 카메라·조명·발판 없음
- 날개 두 장은 각각 연결된 표면으로 유지. 발목 연결, 발가락과 발톱, 치열, 머리 뿔을 유지했습니다.
- 입체 비늘은 개수를 줄이고 남긴 비늘을 단순화된 피부에 맞췄습니다. 근접 촬영에서는 원본보다 윤곽이 각지고 비늘 밀도가 낮습니다.

## 파일

- Arcadion_LowPoly.blend: Blender 편집용, Z-up
- Arcadion_LowPoly.glb: glTF 2.0 로더용, 재질 포함
- Arcadion_LowPoly.obj + .mtl: OBJ 로더용
- Arcadion_LowPoly.arcmesh: 동봉 C++ 로더/셰이더용, 정점 색 포함
- Preview / Feet / Head PNG: 실제 모델 렌더

내보낸 좌표는 오른손 Y-up, 머리 방향 +Z, 단위 m입니다. 외부 텍스처 의존성이 없으며 UV는 겹치는 평면 좌표입니다. 스켈레톤과 애니메이션은 포함하지 않습니다.

## OpenGL

ArcMeshLoader.hpp로 CPU 데이터를 읽고 ArcMeshOpenGL.hpp로 업로드합니다. OpenGL 3.3과 C++17을 기준으로 합니다. OpenGL 함수 로더 헤더를 먼저 포함하세요. GLB는 별도의 glTF 로더로 읽으면 됩니다.

```cpp
auto cpu = arcadion::Load(L"Arcadion_LowPoly.arcmesh");
auto gpu = arcadion::Upload(cpu);
// 동봉 셰이더의 uMVP, uNormalMatrix, uLightDirection 설정
arcadion::Draw(gpu);
// OpenGL 컨텍스트가 살아 있는 동안 정리
arcadion::Destroy(gpu);
```

날개와 비늘은 양면 표시를 사용합니다. 동봉 fragment shader는 감마 변환을 하므로 GL_FRAMEBUFFER_SRGB와 중복 적용하지 마세요. 원본 GameReady README에 상세 통합 방법이 있습니다.

저장된 blend 재열기, 단일 몸체 검사, GLB/OBJ/arcmesh 삼각형 수 일치, 노멀, 날개 연결, C++ 로더 검증을 통과했습니다. 실제 게임에서의 프레임 성능은 측정하지 않았습니다. asset_stats.json, export_validation.json, blend_validation.json을 참고하세요.
