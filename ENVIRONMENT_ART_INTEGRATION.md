# 환경 모델 월드 적용

2026-11-06. 기존 Art GLB를 Actor의 실제 Draw 경로에 연결했다. Blender 원본과 배치·충돌·주민 소유권·저장 형식은 수정하지 않았다.

## 연결 범위

| 월드 대상 | 사용하는 모델 |
| --- | --- |
| 에르딘 민가 | House_Timber_A / B, 집 번호에 따른 고정 선택 |
| 대장장이·약초상·여관지기의 집 | Smithy / Herbalist / Inn_Lantern |
| 발테른 주택·본관·탑·성벽 | Townhouse / Keep_Hall / Tower_Square / Wall_4m |
| 시장 매점 | Market_Stall, 기존 매점 회전 유지 |
| 종탑 | BellTower_Intact / Ruined, 퀘스트 진행에 따라 교체 |
| 나무·바위 | Oak / Pine, Rock_00~02, 월드 시드와 타일 좌표로 고정 선택 |
| 약초·기록 기둥·제단 | Bush_Harvest / Green, Ruined_Pillar, Primal_Altar |
| 표지판·모닥불 | Signpost / Campfire_Unlit, 불꽃은 기존 Bloom 효과 |
| 텃밭 울타리·상자 | Fence_2m / Crate |
| 축제 지원 후 종탑 장식 | Festival_Lantern |

현재 대응 모델이 없는 보물상자의 개폐 표현, 밭 작물과 밭고랑·수로, 지형·도로·광장 바닥, UI와 불꽃 등 효과는 기존 표현을 유지한다. 환경 카탈로그 42개를 모두 임의 배치하는 작업은 아니다. 파일을 읽을 수 없는 경우 `art_failure`와 함께 기존 도형 표현으로 대체한다.

## 배치와 렌더링

- `World::DrawEnvironment`가 동일한 `ArtLibrary` CPU/GPU 캐시를 사용한다. 새 모델 파일을 프레임마다 생성하지 않는다.
- `fitHeight`, `stretchToFit`, `groundCentered`를 추가했다. 건물·성벽은 기존 배치의 가로·세로·높이에 맞추고, 자연물은 비율을 보존한다. 환경 모델의 바닥 최소 높이를 지면으로 맞춘다. 캐릭터와 NPC 부품의 공유 원점은 유지한다.
- 원본 정면 -Y를 마을 진입면 +Y로 돌린다. 매점에는 기존 90도 회전 횟수도 적용한다. 세로 성벽은 로컬 축을 교환하여 길이와 두께를 유지한다.
- 성벽 몸체는 4m, 돌출 상단은 4.1m이므로 몸체 기준으로 연결 길이를 보정했다. 기존 짧은 성벽 Actor 분할과 SceneGraph 정렬을 유지한다.
- 모델에 비균일 크기를 적용할 때 법선에는 역스케일을 적용한다. 바닥 위 장식의 높이도 메인 화면·미니맵 모두 같은 3D 변환에 반영한다.
- 플레이어 이후 그려지는 환경 모델의 투영 경계가 플레이어 영역과 겹치면 투명도를 20%로 낮춘다. 경계 상자 기준이므로 수관의 빈 공간에서도 투명해질 수 있다. 반투명 모델은 깊이 전용 패스를 먼저 그려 뒷면까지 겹쳐 진해지는 현상을 줄인다. 미니맵에는 가림 투명화를 적용하지 않는다.
- 캐릭터와 마찬가지로 미니맵도 동일 Actor/모델을 탑뷰로 그린다.
- 환경 모델의 `LP_ember`, `LP_glass`에 원본 emissive 값이 없을 때만 발광을 보완한다. Bloom은 기존 후처리에서 수행한다.

## 성능과 확인

모델 하나의 재질은 기존처럼 정적 VBO 하나로 합쳐 보통 draw 1회다. 반투명 가림 모델만 깊이 패스 1회가 추가된다. CPU/GPU 메시와 정적 포즈를 공유하지만, 서로 다른 Actor를 하나의 GLB instanced draw로 합치지는 않는다. 기존 도형 배칭과 draw 횟수가 달라질 수 있으며 실제 FPS 개선·유지는 아직 측정하지 않았다. 최초 진입/F8 이후 동기 로드 비용도 존재한다.

120프레임 간격의 `art_window`에 `environment_draws`, `fade_depth_draws`를 추가했다. 기존 `draws`, `pose_upload_bytes`, `cached_files` 및 전체 glDraw/frame 로그와 함께 비교할 수 있다. 미니맵 Draw도 합산한다.

소스·데이터 확인 명령:

```powershell
node .\tools\validate_environment_art.mjs
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\Prepare-ArtAssets.ps1 -OutputRoot .\tmp\art-loader-validation\Assets
node .\tools\validate_art_assets.mjs
```

검사 보고서는 `ENVIRONMENT_ART_VALIDATION.json`, `ART_ASSET_VALIDATION.json`에 기록한다. 컴파일·셰이더 컴파일·실행·화면 검증을 대신하지 않는다.

빌드 후 기존 저장 파일을 그대로 사용할 수 있다. 이번에는 C++와 셰이더도 변경되었으므로 F8만 누르는 대신 게임을 다시 빌드하고 실행해야 한다. 기존 빌드 후처리가 GLB/카탈로그/셰이더를 실행 폴더로 복사한다. 빌드와 플레이 확인은 사용자가 진행한다.
