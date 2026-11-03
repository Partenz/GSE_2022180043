# 렌더링 배치·메시 캐시·프로파일링 개선 보고서

작성일: 2026-09-22

## 1. 측정 근거와 현재 결론

사용자가 제공한 기존 실행 로그는 프레임당 glDraw 호출 **2,205회**, FPS 약 **60.2~61.0**,
평균 프레임 간격 약 **16.40~16.61ms**였다. 이 값은 개선 전 관찰값이다.
이번 변경 후의 실측 성능·렌더링 결과는 아직 확인하지 않았다. 사용자 요청에 따라 빌드와 실행을 수행하지 않았다.

소스에서 확인한 직접 원인은 `Renderer::Flush()`의 **인접한 같은 메시끼리만 묶는 방식**이다.
예를 들어 `Quad → Triangle → Ellipse → Quad`가 반복되면 각각 다른 드로우콜이 발생한다.
기존 코드는 이미 인스턴싱을 사용했지만, 월드의 깊이 순서와 도형 구성 때문에 배치가 자주 끊긴다.

`MeshCache::Initialize()`의 기본 삼각형·사각형·20분할 타원 메시 생성과 정적 GPU 업로드는
기존에도 초기화 시 수행됐다. 매 프레임 주로 생성되는 것은 화면 좌표·색상·발광값을 담은 **Instance 데이터**다.
이 둘을 분리해서 측정해야 한다. 메시 파일 캐시만으로 2,205회의 호출이 줄어들지는 않는다.

2026-11-03 GLFW 전환으로 `glutTimerFunc(16, ...)`는 제거되었다. 시뮬레이션은 60Hz이며 렌더링에 별도 소프트웨어 상한은 없다. 기본 VSync와 버퍼 교환 대기는 FPS에 영향을 준다. 현재 분석 절차는 GLFW_MIGRATION.md도 참고한다.
약 60 FPS라는 사실만으로 GPU가 한계에 도달했다고 판단할 수 없다.

## 2. 적용한 일괄 렌더링

### 순서를 유지하는 혼합 메시 인스턴싱

1. Actor들이 요청한 도형을 기존 순서대로 `m_Instances`에 누적한다.
2. 삼각형·사각형·타원의 정점을 GPU texture buffer에 종류별 고정 슬롯으로 저장한다.
3. 인스턴스 속성으로 메시 종류를 전달한다.
4. 정점 셰이더가 `메시 종류 × 60 + gl_VertexID`로 캐시 정점을 조회한다.
5. `glDrawArraysInstanced` 한 번으로 여러 종류의 인스턴스를 그린다.
6. 한 호출의 인스턴스는 최대 16,384개로 제한하며, 넘으면 연속 구간으로 나눈다.

메시 종류별 전체 정렬을 하지 않는다. SceneGraph가 정한 월드 깊이 순서, Actor 내부 도형 순서,
반투명 그림자·연기·가림 효과의 블렌딩 순서를 유지한다. 기존 타원의 20분할 외곽과
사각형의 정점 색 보간도 유지한다. GPU 메시를 프레임마다 새로 생성하지 않는다.

배치 경계는 월드→후처리→UI와 비트맵 텍스트 출력이다. 후처리는 이전 패스의 결과 텍스처에
의존하므로, 서로 다른 프레임버퍼 패스를 한 번의 도형 드로우로 합치지 않는다.
텍스트 호출 전 Flush도 도형과 글자의 겹침 순서를 유지하기 위해 남긴다.

### 예상 호출 수 계산

```text
기존 geometry draw = 각 Flush에서 인접 메시 종류 구간 수의 합
새 geometry draw   = 각 비어 있지 않은 Flush에서 ceil(instance 수 / 16384)의 합
전체 draw          = geometry draw + 실제 실행한 post-processing draw
```

따라서 메시 종류 전환 수에 비례하던 호출이 큐 크기와 상태 경계 수에 비례하게 바뀐다.
월드 큐가 16,384개 이하면 월드 geometry는 1회다. 기본 후처리 옵션이 모두 켜져 있고
후처리가 정상 초기화됐다면 소스상 후처리는 18회다(Bloom 12 + edge blur 5 + composite 1).
UI 호출 수와 큰 큐 분할 수는 장면에 따라 달라지므로 **최종 호출 수를 실측값처럼 예고하지 않는다**.

### 절충: 정점 처리량

종류별 슬롯은 60정점이다. 삼각형의 나머지 57정점과 사각형의 나머지 54정점은
같은 위치로 채워 면적 0인 삼각형이 된다. 픽셀 면적은 만들지 않지만 정점 셰이더 비용은 발생한다.

- 기존 삼각형: 3정점 → 새 배치: 60정점
- 기존 사각형: 6정점 → 새 배치: 60정점
- 기존 타원: 60정점 → 새 배치: 60정점

이는 OpenGL 3.3 범위에서 임의 도형의 기존 표현과 투명 순서를 유지하기 위한 선택이다.
CPU 제출 비용 감소가 예상되지만 GPU 성능 향상은 보장할 수 없다.
`submitted_vertices / useful_vertices`, CPU 시간, 실제 프레임 간격을 함께 비교해야 한다.

**F7**은 통합 배치와 기존 인접 메시 구간 배치를 전환한다. 동일한 장면에서 비교할 수 있다.
참조 모드도 새 texture-buffer 셰이더와 파일 캐시를 사용하므로 변경 전 실행 파일의 완전한 재현은 아니다.
기존 호출 분할 정책과 신규 정책의 비교용이다.

## 3. 파일 기반 메시 캐시

위치: **실행 파일 폴더/Cache/primitives_v1.bin**

| 항목 | 동작 |
| --- | --- |
| 파일 없음·읽기 실패 | 기본 메시 3개 생성 후 저장 시도 |
| 정상 파일 | 정점 데이터를 읽고 GPU에 한 번 업로드 |
| 손상·버전 불일치 | 크기·헤더·버전·체크섬·정점 범위 검사 후 재생성 |
| 저장 실패 | 오류를 로그에 기록하고 메모리 캐시로 실행 지속 |
| 저장 중단 방지 | 프로세스별 임시 파일을 닫은 후 대상 파일 교체 |

파일에는 float32 XY 정점 69개와 16바이트 헤더를 저장한다(현재 형식 568바이트).
GPU에는 슬롯 패딩을 포함해 180정점, 1,440바이트를 업로드한다.
CPU 원본 정점은 가림 판정을 위해 유지한다.
정점 구성·분할 수·생성 규칙이 바뀌면 캐시 버전/파일명과 셰이더 슬롯 규칙도 함께 갱신해야 한다.

화면 좌표, 카메라 이동, 애니메이션, 체력 표시, 반투명도는 매 프레임 바뀌므로 Instance 데이터로 유지한다.
현재 파일 캐시는 기본 메시 템플릿 단위다. 적이나 건물 전체의 로컬 메시를 자산화하는 작업,
Actor별 CPU 도형 명령 캐시와 정적 청크의 인스턴스 업로드 생략은 후속 개선 범위다.

## 4. 지속적으로 남기는 분석 자료

실행 파일 폴더의 **Logs**에 실행 시각·밀리초·PID가 포함된 파일을 만든다.

```text
render_YYYYMMDD_HHMMSS_mmm_PID_events.log
render_YYYYMMDD_HHMMSS_mmm_PID_frames_0.csv
render_YYYYMMDD_HHMMSS_mmm_PID_frames_1.csv
```

- 이벤트 로그: GPU vendor/renderer/OpenGL 버전, Debug/Release, 컴파일 시각,
  캐시 hit/miss/손상/저장/업로드, 월드 시드, F7 전환, 1초 요약, 종료 프레임 수.
- CSV: 매 프레임 기록. 스트림 버퍼를 사용하고 1초 요약과 정상 종료 시 flush한다.
  파일은 60,000프레임마다 분할하며, 전체 보관 용량은 자동 제한하지 않는다.
- 콘솔: 1초 구간의 FPS, draw 평균/최소/최대와 마지막 프레임의 상세 정보를 출력한다.
  `last W/P/UI` 이하 항목은 구간 평균이 아니라 마지막 프레임 값이다.
- 파일 생성·쓰기 실패 시 콘솔에 알린다. 캐시/로그는 Git 추적에서 제외한다.

| CSV 컬럼 | 의미와 분석 용도 |
| --- | --- |
| frame, elapsed_s, frame_interval_ms | 프레임 번호, 세션 경과 시간, 완료 프레임 간격; 첫 프레임은 초기 구간 |
| batching | 1=통합 배치, 0=인접 메시 참조 방식 |
| width, height, fx_mask, exposure | 렌더링 조건 기록 |
| camera_x, camera_y, zoom, chunks | 장면 위치·시야·로드된 청크 수 |
| draw_calls | 실제 계측된 glDraw 호출 합계 |
| world_draws, post_draws, ui_draws | 렌더링 단계별 호출 수; 합은 draw_calls |
| flushes, empty_flushes, text_barriers | 배치 종료 요청과 텍스트 경계; 빈 Flush는 draw가 아님 |
| instances, triangle_instances, quad_instances, ellipse_instances | 제출한 도형 수와 종류별 비율 |
| reference_geometry_draws | 같은 프레임을 인접 메시 방식으로 그릴 때 필요한 geometry 호출 수 |
| instance_upload_bytes | 실제 glBufferSubData에 전달한 인스턴스 바이트 합계 |
| instance_buffer_reallocs | 용량 부족에 따른 glBufferData 호출 횟수; 메시 재생성과 구분 |
| useful_vertices, submitted_vertices | 원본 도형 정점 수와 패딩 포함 제출 정점 수; 실측 GPU 실행 횟수는 아님 |
| glyph_misses | 한국어 글리프 캐시 미스; 메시 캐시와 구분 |
| update_cpu_ms | 직전 표시 이후 World::Update들의 CPU 경과 시간 합계 |
| draw_cpu_ms | world.Draw 전체 CPU 경과 시간; 큐 작성·정렬·업로드·GL 제출·텍스트 포함 |
| swap_cpu_ms | glfwSwapBuffers CPU 경과 시간; 동기화/대기가 포함될 수 있음 |

fx_mask 비트: 1=FX enabled, 2=Bloom, 4=Vignette, 8=EdgeBlur, 16=HDR tone map, 32=FX available.
설정 비트이므로 enabled/available이 꺼져 있으면 나머지 옵션이 켜져 있어도 후처리가 실행되지 않는다.

시간은 steady_clock의 CPU 경과 시간이다. GPU timestamp 측정은 추가하지 않았고 glFinish도 넣지 않았다.
CSV 기록 자체의 CPU·디스크 비용은 존재하며 다음 프레임 간격에 영향을 줄 수 있다.
프레임 간격에는 16ms 타이머, 업데이트, 메시지 처리, swap 대기까지 포함된다.
glDrawBuffer는 상태 설정이므로 draw_calls에서 제외한다. 기존 glBitmap/glCallList 글자 경로도 제외한다.

## 5. 비교 절차와 자동 요약

1. 같은 빌드 설정, 해상도, 줌, 후처리 설정을 사용한다. 우선 Release로 장면을 관찰한다.
2. 첫 실행에서 `generated=3`, `file_saved=1`; 다음 실행에서 `file_hit=3 generated=0`를 확인한다.
3. 한 실행 안에서 P로 장면을 정지한 뒤 잠시 기다려 글리프/청크 초기 비용을 제외한다.
4. F7로 각각 30초 이상 수집한다. 배치 전환 직후를 포함한 1초 요약은 혼합될 수 있으므로 CSV를 기준으로 본다.
5. 이동·전투·줌 변경·구조물 뒤 가림·한국어 대화·FX on/off는 별도 구간으로 수집한다.
6. 표시 순서와 반투명 효과가 같은지 확인하고, 호출 수와 CPU 시간 및 p95/p99를 함께 비교한다.

`tools/Analyze-RenderProfile.ps1`은 게임을 실행하지 않고 CSV를 읽어 Markdown을 만든다.
사용 예(실제 출력 폴더와 세션 이름으로 바꿔 실행):

```powershell
.\tools\Analyze-RenderProfile.ps1 `
    -Path '.\x64\Release\Logs\render_20260922_120000_000_1234_frames_*.csv' `
    -SkipSeconds 5 `
    -OutputPath '.\render-analysis.md'
```

실행 세션·배치 모드·해상도·FX·노출·줌별로 묶고 평균/최대 draw, 프레임 간격 p50/p95/p99,
geometry 호출 감소율, 정점 증가 비율, 업로드량, 재할당, CPU 시간을 요약한다.
같은 그룹 내 카메라/전투 변화는 자동으로 통제하지 않으므로 동일 장면 구간을 비교해야 한다.
퍼센타일은 nearest-rank 방식이며 입력 CSV는 메모리로 읽는다. 긴 실행은 필요한 파일을 선택한다.
이 스크립트도 이번 작업에서는 실행하지 않았다.

## 6. 후속 최적화 선택 기준

| 방법 | 기대 효과 | 고려할 점 / 먼저 볼 로그 |
| --- | --- | --- |
| 불투명/투명 패스 분리와 깊이 버퍼 | 불투명 도형을 메시별 대량 배치 | 현재 painter 방식과 레이어 의미를 변경; 가림·alpha 검증 필요 |
| 정적 청크/Actor 로컬 도형 명령 캐시 | 매 프레임 CPU 좌표·색상 명령 생성 감소 | 카메라와 로컬 변환 분리, 변경 dirty 관리; draw_cpu_ms와 upload_bytes |
| 가변 길이 vertex pulling 또는 간접 다중 드로우 | 패딩 정점 낭비 감소 | 인덱스/드로우 데이터 설계와 지원 버전 검토; submitted/useful 비율 |
| 글리프 atlas + instanced quads | 비트맵 글자 경계와 UI Flush 감소 | 한국어 atlas 관리, 줄바꿈과 픽셀 정렬 보존; text_barriers/ui_draws |
| 동적 버퍼 ring/orphaning | 업로드 시 CPU-GPU 동기화 대기 완화 | 재할당과 stalls를 구분; upload_bytes/draw_cpu_ms 및 GPU 계측 |
| Bloom 해상도·패스 조절 | 후처리 GPU 비용 감소 | 빛 분위기 변화; post_draws와 GPU timer query를 함께 확인 |
| 비동기 GPU timer query | CPU 제출 비용과 GPU 비용 분리 | 결과가 준비된 뒤 읽어 대기 방지; 현재 로그만으로 GPU 병목 단정 금지 |

다음 변경에서도 동일한 세션 로그와 CSV 스키마를 유지하고, 스키마/캐시 규칙을 변경하면 버전을 올린다.
실측 자료가 생기면 이 보고서에 실행 환경과 평균·p95/p99·시각적 확인 결과를 추가해 판단 근거를 누적한다.
