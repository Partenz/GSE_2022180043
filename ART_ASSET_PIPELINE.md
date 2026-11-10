# Blender 에셋 로딩 파이프라인

## 적용 범위

`Art/LowPolyWorld/README.md`, `Art/AnimatedCharacters/Metadata`의 리그·애니메이션 카탈로그, NPC 조합·팔레트, 기존 Actor/SceneGraph·렌더러 구조를 기준으로 구현했다.

Blender `.blend`는 편집 원본으로 보존하고 **glTF 2.0 바이너리 `.glb`를 게임용 교환 포맷으로 사용**한다. 게임 프로세스에 Blender나 Python을 설치할 필요가 없다. 현재 Art 폴더에 함께 제공된 GLB를 사용하며, `.blend` 변경을 자동 감지해 Blender를 실행하는 기능은 없다. Blender 수정 후 GLB도 다시 내보내야 한다.

| 계층 | 파일 | 역할 |
| --- | --- | --- |
| 배포 준비 | `tools/Prepare-ArtAssets.ps1` | Art 메타데이터 → 실행 폴더의 `Assets/art_catalog.tsv`, GLB 복사 |
| CPU 로더 | `SimpleGame/ArtAsset.cpp`, `ArtAsset.h` | 노드 계층, 메시, 재질 색, 스킨·역바인드 행렬, 애니메이션 채널 해석 |
| 애니메이션 | `SimpleGame/ArtAnimation.cpp` | TRS 합성, 부모 변환, 보간, 재생 시간과 루프, 본 팔레트 계산 |
| 리소스 관리 | `SimpleGame/ArtLibrary.cpp`, `ArtLibrary.h` | 파일 경로 기준 CPU/GPU 캐시, NPC 조합, 재질 팔레트, 실패 캐시 |
| 렌더링 | `Renderer::DrawArtAsset`, `Shaders/ArtModel.vs/fs` | GPU 스키닝, 쿼터뷰·탑뷰, HDR 출력 및 Bloom 입력 |

현재 실제 Actor에 연결한 항목:

- 플레이어: `Hero_Adventurer`. 이동 속도에 따라 Idle/Walk/Run, 이동 방향에 따른 회전, 피격 중 투명도 점멸.
- 일반 NPC: `NPC_Common`. 집에 배정된 주민은 `erdin_00`~`erdin_29`, `valtern_00`~`valtern_29` 조합을 사용한다. 백작·에드윈의 외형 번호는 성 거주 여부와 독립적으로 유지한다.
- 시민 AI: 기존 사냥·거래·휴식 동작을 유지하며 이동 결과로 시각 애니메이션을 선택한다.
- 몬스터: 카탈로그 `species_index` 0~6을 GLB에 연결한다. 레벨 보스는 `AshGuardian`을 사용한다. 공격 판정·체력바는 기존 로직을 유지한다.
- 자연물: 나무는 참나무·침엽수, 바위는 Rock_00~02를 좌표와 시드로 선택한다. 약초·기둥·제단에도 환경 GLB를 사용한다.
- 건물·시설: 마을 주택과 직업별 주택, 성채·탑·성벽, 매점·종탑·표지판·모닥불·텃밭 울타리 및 상자·축제 등불을 연결했다.

환경 에셋 42종은 모두 이름으로 로딩할 수 있다. 기존 Actor의 배치·충돌을 기준으로 환경 외형을 연결했으며 상세 매핑과 적용 범위는 `ENVIRONMENT_ART_INTEGRATION.md`에 기록했다. 실내나 자동 충돌 메시를 추가하지 않는다. 이야기 아르카디온의 비행 장면은 `Arcadion` 리그 GLB의 `Fly_Idle`을 반복 재생한다. 지상 전투와 유해 장면, 비행 GLB 로드 실패 시에는 기존 OBJ 경로를 사용한다.

## 빌드와 배포

Visual Studio 프로젝트에 새 소스와 셰이더를 등록했다. 사용자가 빌드하면 후처리 단계가 다음을 수행한다.

1. 기존 방식으로 `Shaders/*.vs`, `Shaders/*.fs`를 실행 폴더로 복사.
2. PowerShell 스크립트가 Art의 GLB를 하위 경로 그대로 `<실행 폴더>/Assets/`로 복사.
3. 이름·경로·애니메이션 공급자·NPC 조합과 팔레트를 기록한 UTF-8 카탈로그 생성.

이 구현 작업 중 **게임을 빌드하거나 실행하지 않았다.** 에셋 준비 스크립트와 원본 데이터 검사만 별도 `tmp/art-loader-validation/Assets`에서 수행했다.

에셋만 바뀐 경우 프로젝트 루트 PowerShell에서 실행 폴더에 맞춰 실행한다.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\Prepare-ArtAssets.ps1 -ArtRoot .\Art -OutputRoot .\x64\Release\Assets
```

실행 중인 게임에서 **F8**을 누르면 카탈로그와 CPU/GPU 에셋·실패 캐시를 비우고 다음 Draw에서 최신 파일을 읽는다. 셰이더 프로그램 재컴파일은 F8의 범위가 아니므로 셰이더 수정 시 게임을 다시 실행한다. 파일 복사가 끝난 다음 F8을 누른다.

스크립트는 원본 Art 내부를 출력 대상으로 허용하지 않는다. `.blend`, 원본 GLB, 저장 파일을 수정하지 않는다. 삭제된 원본의 오래된 복사본은 자동 삭제하지 않으며 새 카탈로그에서 제외된다.

## 새 에셋 추가

### 공통 규격

- Blender에서 GLB/glTF Binary로 내보낸다. 메시를 삼각형으로 만들고 normals, materials를 포함한다.
- Blender Z-up에서 GLB Y-up으로 내보낸다. 현재 규격은 GLB 기준 정면 +Z이며 런타임에서 게임의 Z-up·정면 -Y로 변환한다.
- 미터 기준. 게임은 1m를 1타일의 가로 단위, 높이는 32픽셀로 투영한다. `scale` 또는 `fitWidth/fitDepth`로 조정할 수 있다.
- GLB 하나에 버퍼를 내장한다. 외부 `.bin`, 이미지 텍스처 및 압축 확장에 의존하지 않는다.
- 노드 이름은 파일 안에서 유일해야 한다. 노드의 부모·TRS·행렬을 로더가 유지한다.
- 캐릭터 원점은 발 중심. NPC 각 부위는 같은 원점을 공유한다. 런타임에서 부위별 중앙 정렬을 하지 않는다.
- 스켈레탈 모델은 JOINTS_0/WEIGHTS_0 최대 4개 영향과 역바인드 행렬을 내보낸다. 리그를 메시로 합쳐 스킨을 제거하지 않는다.

### 카탈로그

새 GLB를 Art 하위에 추가하면 준비 스크립트가 재귀 탐색하여 다음 ID를 자동 등록한다.

```text
Art/Custom/House.glb → file:Custom/House
```

새 ID로 로딩 가능해지는 것과 월드에 실제 배치하는 것은 별개다. Actor의 Draw에 해당 ID를 연결해야 화면에 나타난다.

정식 이름은 `AnimatedCharacters/Metadata/asset_catalog.json` 또는 `LowPolyWorld/Metadata/environment_catalog.json`에 추가한다. 몬스터의 species 번호와 새 전투 행동·스폰 지역은 게임 로직에도 명시적으로 연결해야 한다.

NPC 부위 추가는 `npc_rigged_part_catalog.json`의 슬롯·인덱스와 GLB 경로를 등록하고 `npc_recipes.json`을 수정한다. 필수 슬롯은 BODY/UPPER/LOWER이며 선택 슬롯 -1은 생략이다. 의복·체형·색상은 아트의 시각 제안으로 취급하고 스토리 설정 데이터는 변경하지 않는다.

### NPC 애니메이션 공유

각 `NPC/Parts_GLB` 파일에는 스킨만 있고 클립은 없다. `NPC_CommonRig.glb`가 애니메이션 공급자다. 런타임은 본 이름으로 채널을 연결하고 부모 이름과 바인드 TRS를 검사한다. 이름만 같고 리그 비율·축·부모가 다르면 실패 로그를 남기고 기존 표현으로 복귀한다.

팔레트는 정확히 `LP_skin`, `LP_hair`, `LP_cloth`, `LP_trim` 재질에만 적용한다. 가죽·금속 등 다른 재질은 원본 색을 유지한다. 값은 linear RGBA이며 HDR 패스에서 이중 감마 변환하지 않는다.

## 코드 사용 예

```cpp
ArtDrawRequest request;
request.asset = "ENV_ERD_House_Timber_A";
request.origin = world.Project(X(), Y());
request.zoom = worldZoom;
request.instance = Id();
request.fitWidth = 2.7f;
request.fitDepth = 2.3f;
if (!renderer.DrawArtAsset(request))
{
    // 기존 도형 표현 등 호출자가 선택한 대체 경로.
}
```

위 코드는 API 사용 예이며 `world.Project` 접근 권한과 줌 값은 해당 Actor에서 제공해야 한다. 모델 Draw는 원래 Actor 정렬 순서를 유지한다. 월드 환경 모델은 `World::DrawEnvironment`를 통해 크기·바닥 정렬·가림 처리를 연결한다. `opacity`는 호출자가 설정할 수 있으며 GLB는 `fadeOccluder`와 투영 경계 검사로 그리기 전에 투명도를 결정한다. 기존 `FadeOccluder`는 지연 프리미티브에 적용된다.

애니메이션은 Actor의 시뮬레이션에서 다음과 같이 진행한다. Draw나 미니맵에서 시간을 더하지 않는다.

```cpp
visualAnimation.Play("Walk");
visualAnimation.Update(dt);
request.animation = visualAnimation;
```

클립은 정확한 이름 또는 `Hero__Run`처럼 `__` 뒤의 이름으로 찾는다. LINEAR/STEP/CUBICSPLINE을 지원하며 회전 LINEAR는 최단 경로 quaternion slerp를 사용한다. 루프·정지·속도·단발 재생을 제공한다. 없는 클립은 Idle, 그것도 없으면 바인드 포즈로 대체하고 한 번 기록한다.

현재 데이터에는 Idle/Walk/Run/Turn/Jump 및 일부 Fly 클립이 있다. Attack/Hit/Death 클립은 없다. 공격·사망 애니메이션, 클립 간 블렌딩, 게임 입력과 점프·비행 상태 연결은 후속 작업이다. Turn 클립의 회전이나 root motion을 캐릭터 좌표·충돌에 자동 반영하지 않는다. NPC와 시민은 현재 틱의 실제 이동 결과로 시각 상태를 선택한다. 몬스터는 직전 틱의 위치 차이를 사용하며 첫 틱은 Idle로 시작한다.

일반 NPC는 `NpcLife`의 직업별 생활 일정에 따라 마을 전체의 일터·시장·광장·집을 오간다. 상세 동작·경로·경제·저장 규칙은 `NPC_DAILY_LIFE.md`를 참고한다. 경로를 찾지 못하거나 대화·충돌로 멈추면 실제 변위가 없으므로 Idle이 선택된다. 시민 경로는 격자 끝점 뒤에 원래 소수 좌표 목적지를 유지하고, 지나간 경유점은 같은 틱에 소모해 경유점마다 걷기가 끊기지 않도록 한다.

## 캐시와 성능 로그

- GLB를 canonical 파일 경로로 캐싱한다. 이름 별칭이 달라도 같은 파일은 한 번만 해석·GPU 업로드한다.
- 메시를 최초 로드 때만 삼각형 정점 배열로 전개해 정적 VBO에 올린다. 매 프레임 메시 파일 생성·읽기·재업로드를 하지 않는다.
- 여러 재질은 정점 색·재질 역할 값으로 묶어 GLB당 `glDrawArrays` 1회로 그린다. NPC 조합은 선택한 부위 수만큼 Draw가 필요하다.
- 메시·클립은 공유하고, 재생 시간·본 행렬은 인스턴스 ID별로 분리한다. 메인 화면과 미니맵은 동일 시뮬레이션 포즈를 재사용한다.
- 포즈 버퍼는 필요한 본 행렬만 갱신한다. 변경 없는 포즈가 GPU에 남아 있으면 중복 업로드를 생략한다. 120프레임마다 오래 사용하지 않은 포즈 캐시를 정리한다.
- GLB Draw도 `RenderProfiler::DrawArrays`를 거쳐 기존 프레임별 drawcall 통계에 포함된다.
- `art_catalog`: 카탈로그 이름·NPC 조합 수.
- `art_load`: ID, 정점·노드·스킨·클립 수, VBO 바이트, CPU 로딩+GPU 업로드 소요 시간.
- `art_window`: 120프레임 구간 Draw 합계·본 행렬 업로드 바이트·파일 캐시 수. 메인 화면과 미니맵 합계다.
- `art_failure`, `art_clip_missing`, `art_reload`: 실패 이유·대체 표현·재로드 기록.

이것은 GPU 스키닝과 공유 리소스 캐시다. 여러 캐릭터를 단일 GPU instanced draw로 합치는 기능은 아직 아니다. 다음 성능 개선은 NPC 부위 합성 캐시, 스켈레탈 인스턴싱용 본 팔레트 atlas, LOD, 초기 로딩 프리워밍을 실제 프로파일에 맞춰 추가하는 것이다. 현재 최초 화면 진입/F8 뒤에는 동기 로딩에 따른 끊김이 발생할 수 있다.

## 지원 범위와 검증

현재 백엔드는 삼각형·평면 색·정점 색·발광색 기반이다. 이미지 텍스처, PBR 텍스처, alpha blend/mask 재질, morph target, Draco 등 required 확장, JOINTS_1/WEIGHTS_1은 지원하지 않으며 실패 이유를 기록한다. 원본 GLB를 `.arcmesh`나 OBJ로 변환해 스킨·애니메이션을 버리지 않는다. 잘못된 인덱스·키 시간·가중치·파일 크기·리그 불일치를 검사한다.

데이터 검사를 재실행하려면:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\Prepare-ArtAssets.ps1 -OutputRoot .\tmp\art-loader-validation\Assets
node .\tools\validate_art_assets.mjs
```

결과는 `ART_ASSET_VALIDATION.json`에 기록한다. GLB 구조·접근자 범위·가중치·시간 키·NPC 공급 리그·배포 복사본 일치를 검사하며 C++ 로더 실행이나 셰이더 컴파일·화면 품질 검증을 대신하지 않는다. Visual Studio 빌드와 실제 플레이 결과 확인은 사용자에게 남겼다.

추가 의존성은 MIT 라이선스의 cgltf 1.15 단일 헤더이며 `SimpleGame/Dependencies/THIRD_PARTY.md`에 출처·해시를 기록했다.
