# 중단 작업 재개 완료 기록 (2026-10-16)

## 성 지붕과 돌쌓기 벽

CityStructureActor의 지붕을 네 경사면으로 닫고 성 본관에는 길게 이어지는 용마루를 추가했다. 탑은 같은 지점으로 모이는 네 지붕 면을 사용한다. 처마·석재 코니스·슬레이트 줄눈을 추가하여 뒤쪽 지붕이 빠진 듯한 빈 영역을 없앴다. 벽은 앞뒤 네 면에 가로 단과 엇갈린 세로 줄눈을 동일하게 적용하여 안쪽과 바깥쪽 모두 돌쌓기 형태를 표시한다. 기존 한 면의 가로줄만 그리던 코드는 제거했다. 충돌체와 건물 배치는 유지한다.

## 조사 장소

MAIN_09 '사냥꾼이 남긴 것'의 목표를 회색고개 사냥터에서 에델 숲 경계 (0,-20)로 옮겼다. 설명은 '에델 숲 경계에서 침입 흔적 6개 중 3개 조사'다. 숲 경계 시설과 퀘스트가 ForestBoundaryX/Y 상수를 공유한다. 실제 표식 위치로 생성하는 증거·화살표·미니맵 안내도 함께 이동하며 기존 증거 수집 기록은 유지한다. 사용자 원본 설계서는 수정하지 않았다.

## 덩굴거미

species=3의 직립 적 공통 분기를 거미 전용 분기로 대체했다. 낮고 둥근 복부·두흉부·작은 머리, 8개의 관절 다리, 여러 눈과 독니를 표시하고 추격 시 다리가 서로 다른 위상으로 움직인다. 이전의 양팔·두 다리·사람형 턱은 거미에서 그리지 않는다. 해당 거미의 독립 메시 캐시 파일은 없었으며, 공통 Triangle/Quad/Ellipse 캐시는 다른 모든 Actor가 쓰는 기본 도형이라 삭제하지 않았다. 잘못된 거미 형상을 만들던 소스 분기를 제거한 것이 수정 내용이다. 적의 AI·체력·드롭·세이브 타입은 유지한다.

## 제공 Blender 아르카디온

원본 Art/Arcadion/GameReady/Arcadion_GameReady.blend를 Blender 5.2.1의 백그라운드 CLI로 읽어 SimpleGame/Models/Arcadion/Arcadion.obj 및 Arcadion.mtl로 새로 내보냈다. 원본은 저장/수정하지 않았다. export_manifest.json에 SHA-256, 축, 재질과 정점/삼각형 수를 기록한다.

- 삼각형: 77,955개
- 위치 정점: 72,274개
- 코너 노멀: 233,865개
- 사용 재질: 14개
- 원본 좌표는 Y-up, 머리 +Z이며 게임 로더가 Z-up, 머리 +X로 변환한다.

ObjModel은 OBJ/MTL을 한 번 읽고 정점·코너 노멀·linear RGB·발광을 정적 VBO에 올린다. 프레임마다 CPU 투영 메시를 만들거나 파일을 읽거나 VBO를 다시 업로드하지 않는다. 아르카디온 본체는 RenderProfiler를 거치는 glDrawArrays 1회로 제출한다. 이 경로의 정점 수는 233,865개, VBO 데이터는 약 11.2MB다. 별도 깊이 버퍼로 모델 내부의 얼굴·동공·날개 겹침을 처리한다. HDR 월드에는 linear 색과 발광을 출력하여 기존 Bloom과 연결하고, 후처리 비활성화 시에는 모델 셰이더에서 SDR 출력 변환을 한다.

이전 절차적 DragonVisual 생성 및 v1/v2/v3 surface 로더는 게임 경로에서 제거했다. 과거 아르카디온 캐시 파일은 더 이상 읽지 않는다. OBJ/MTL/셰이더가 없으면 예전 모델로 몰래 되돌리지 않고 게임 내 오류 문구 및 로그를 표시한다. VS 빌드가 OBJ/MTL/manifest와 두 독립 셰이더를 실행 파일 옆으로 복사한다.

제공 OBJ에는 리깅과 애니메이션이 없다. 비행 중에는 코드 기반의 약한 날개 굽힘·상하 이동을 적용한다. 사망 시 낮게 쓰러진 형태, 유해 단계에는 같은 제공 모델을 퇴색한 색으로 표시한다. 과거 절차적 갈비뼈 메시를 제공 Blender 모델의 실제 스켈레톤으로 취급하지 않는다. 본격적인 리깅 애니메이션 또는 피부가 사라진 별도 골격 모델은 이번 파일에 포함돼 있지 않다.

## 검증과 실행

Tools/validate_arcadion_obj.mjs로 내보낸 OBJ의 삼각형 수·인덱스 범위·노멀 유한값/길이·MTL 참조·원본 Blender SHA-256 일치를 확인했다. validation.json에 통과 결과를 기록했다. VS 프로젝트 XML 등록, 수정 소스 형식과 diff 공백 오류를 점검했다. Blender 파일 변환과 데이터 구조 검증은 실행했지만, 사용자의 기존 요청에 따라 게임 빌드·실행·화면 결과 확인은 하지 않았다.

재내보내기:

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background Art/Arcadion/GameReady/Arcadion_GameReady.blend --python Tools/export_arcadion_obj.py -- SimpleGame/Models/Arcadion
node Tools/validate_arcadion_obj.mjs
```

사용자 실행 시 성의 네 지붕 면과 안팎 돌 줄눈, 숲 경계 증거 3개 조사 및 목표 복귀, 덩굴거미의 여덟 다리, OBJ 로드 이벤트의 triangles=77955/upload=once, 드래곤의 동공·발광·깊이 가림·후처리 ON/OFF·줌·사망/유해 상태를 확인한다. 렌더 FPS/glDraw, 초기 OBJ 로드 시간과 GPU 업로드 이벤트를 함께 비교한다.