# FreeGLUT → GLFW 전환 보고서

## 변경 결과

창 생성·OpenGL 컨텍스트·입력·리사이즈·이벤트 루프·버퍼 교환·종료 처리를 GLFW로 바꿨다. 게임과 링크 설정의 FreeGLUT 의존성 및 기존 헤더/라이브러리/DLL은 제거했다. 렌더링 셰이더·메시 캐시·배칭·HDR/Bloom·NPC AI는 유지한다.

GLFW는 공식 **3.4** 소스 패키지로 고정했다. 소스 167개 파일 전체와 라이선스·예제·문서·의존 파일을 `SimpleGame/Dependencies/GLFW/glfw-3.4/`에 포함했다. 원본 파일은 수정하지 않았으며 개별 해시는 `upstream-manifest.json`에 기록했다. `.gitattributes`에서 원본의 줄바꿈 자동 변환을 막아 다른 PC에서도 해시가 유지된다.

`GLFW.vcxproj`는 공식 CMake의 Windows 구성과 같은 C 소스 21개를 정적으로 빌드한다. 솔루션과 게임의 ProjectReference에 연결했으므로 소스에서 만들어지는 `glfw3.lib`도 게임과 같은 아키텍처·CRT·도구 집합을 사용한다. GLFW를 별도로 설치하거나 미리 빌드한 바이너리를 다운받을 필요가 없다. 빌드 시 인터넷·CMake·vcpkg·Git submodule도 필요하지 않다. 생성되는 .lib 자체는 컴파일러별 산출물이므로 커밋하지 않고 재현에 필요한 소스·프로젝트를 모두 커밋한다.

공식 출처:

- [GLFW 3.4 소스](https://github.com/glfw/glfw/tree/3.4)
- [GLFW 빌드 안내](https://www.glfw.org/docs/latest/build_guide.html)
- [창과 이벤트 루프 안내](https://www.glfw.org/docs/latest/quick.html)

## 다른 PC에서 빌드

지원 대상은 **Windows 10/11, Visual Studio 2022/2026, Win32 또는 x64**다. Visual Studio의 **C++를 사용한 데스크톱 개발** 워크로드와 Windows SDK가 필요하다. GPU 드라이버는 OpenGL 3.3 compatibility profile을 지원해야 한다. 기존 게임에 GDI/WGL/WinSock/Windows 저장 경로가 남아 있으므로 macOS/Linux/MinGW까지 이식한 것은 아니다.

1. 일반 Git clone으로 저장소를 받는다. 추가 GLFW 다운로드나 의존성 초기화 명령은 없다.
2. `SimpleGame.sln`을 연다. 게임과 GLFW 두 프로젝트가 보인다.
3. Debug/Release와 x64/x86을 선택해 빌드한다. 솔루션 x86은 프로젝트 Win32에 매핑된다.
4. GLFW는 자동으로 먼저 빌드되어 게임에 링크된다. 기존 Art/셰이더/모니터 HTML 복사도 유지된다.
5. 기존 GLEW의 아키텍처별 DLL은 `Dependencies/GLEW/bin/Win32|x64/`에서 실행 파일 옆으로 자동 복사된다.

Developer PowerShell에서 사용자가 직접 실행할 수 있는 예:

```powershell
msbuild SimpleGame.sln /m /p:Configuration=Release /p:Platform=x64
```

Debug와 x86도 같은 솔루션 구성으로 선택한다. `v145` 고정 설정을 제거해 설치된 Visual Studio 기본 도구 집합을 사용한다. 필요하면 `/p:PlatformToolset=v143` 등으로 두 프로젝트에 같은 도구 집합을 지정할 수 있다. 프로젝트 경로는 `$(ProjectDir)` 기준이며 개인 경로를 포함하지 않는다.

출력 위치는 기존과 같다.

| 구성 | 실행 파일 위치 |
| --- | --- |
| x64 | `x64/Debug/`, `x64/Release/` |
| x86 | `Debug/`, `Release/` |
| GLFW 정적 라이브러리 | `SimpleGame/Dependencies/GLFW/build/<Platform>/<Configuration>/glfw3.lib` |

GLFW와 게임의 중간 파일은 프로젝트·아키텍처·구성별로 분리한다. 두 프로젝트 모두 Debug와 Release에서 `/MD`와 `/O2`를 사용한다. Debug는 PDB를 생성하고 `assert()`를 활성화한다. 게임 Debug에는 `/Zo`를 적용해 최적화된 코드의 디버깅 정보를 보강한다. 최적화로 인해 일부 지역 변수와 줄 단위 실행이 원본 소스와 다르게 보일 수 있다.

오래된 FreeGLUT 실행 파일을 그대로 실행하는 대신 변경 후 반드시 다시 빌드해야 한다. FreeGLUT DLL을 새 빌드에 복사할 필요는 없다.

## 기능 보존과 변경점

| 항목 | 변경 내용 |
| --- | --- |
| OpenGL | 기존과 같은 3.3 compatibility profile. core profile로 바꾸지 않음 |
| 렌더 타깃 | 이중 버퍼·24bit depth. MSAA/sRGB를 임의로 켜지 않아 기존 HDR 계산 유지 |
| 창 크기 | 논리 창 크기 대신 framebuffer 픽셀 크기로 Renderer를 초기화/리사이즈 |
| 입력 | 물리 키 코드 기반 WASD·방향키·양쪽 Shift 및 기존 단축키 보존. 반복 입력 무시 |
| 포커스 | 포커스 상실/복귀 시 입력 초기화. 매 틱 Win32 전경 프로세스 조회 제거 |
| 휠 | 소수 스크롤 누적. 수평 스크롤 무시, 큰 이벤트는 제한된 횟수만 처리 |
| 종료 | Esc/창 닫기 모두 루프 종료 → 모니터 중지·종료 저장 1회 → GL 리소스 해제 → 창 해제 |
| 글자 | 한글 캐시 유지. 영문은 FreeGLUT Helvetica 대신 캐시된 Arial 12/18 bitmap display list 사용 |

영문 폰트는 크기와 계열을 맞췄지만 Helvetica와 Arial의 글자 폭이 완전히 같지는 않다. 한글은 기존 맑은 고딕 16/20과 캐시를 유지한다. 캐시가 비어 있는 최초 문자에서만 GDI 글리프를 생성하고 이후 재사용한다. 텍스트의 glDraw 계수 제외 정책은 유지한다.

## 프레임 루프와 성능 보존 설계

- FreeGLUT의 `glutTimerFunc(16)` → Redisplay 예약 방식을 제거했다. 이벤트 처리 → 시뮬레이션 → 렌더 → Swap의 단일 루프다.
- 렌더링에 별도의 60FPS 소프트웨어 상한은 없다. 기본 VSync는 on(`glfwSwapInterval(1)`)이다. 실제 상한은 모니터 주사율·드라이버·부하에 따라 달라진다.
- **F11**로 VSync on/off를 전환하며 로그에 기록한다. off는 성능 비교용이며 GPU 사용량이 높아질 수 있다.
- 시뮬레이션은 누적 시간 기반 **60Hz**로 분리했다. 144/240Hz 또는 VSync off에서 렌더링 횟수만큼 NPC/경로 탐색을 반복하지 않는다. 입력은 매 렌더 루프에서 받아 다음 시뮬레이션 틱에 반영한다.
- 한 번에 처리하는 새 경과 시간은 50ms로 제한하여 긴 창 이동·디버깅 정지·느린 프레임 뒤 무한 따라잡기를 막는다. 제한 때문에 버린 시간은 별도 기록한다. 기존 코드도 dt를 50ms로 제한했다.
- 고주사율에서 위치/카메라는 60Hz 시뮬레이션 상태를 사용한다. 추가 렌더 보간은 구현하지 않았다.
- 최소화된 동안 렌더링·FBO 재생성을 건너뛰고 `glfwWaitEventsTimeout(1/60)`으로 대기한다. NPC·모니터링·자동 저장은 계속 갱신한다.
- 셰이더·메시·드로우 배칭 경로는 바꾸지 않았다. GLFW 교체 때문에 추가되는 glDraw 호출은 없다. 실제 장면/시뮬레이션 상태 변화에 따른 drawcall 차이는 있을 수 있다.

## 분석 로그

기존 CSV 열을 유지하고 끝에 세 열을 추가했다(35열, schema 2).

- `event_poll_cpu_ms`: GLFW 이벤트 처리 시간. 리사이즈나 입력에서 요청한 저장/작업도 포함할 수 있다.
- `simulation_steps`: 해당 렌더 루프에서 실행한 시뮬레이션 횟수.
- `simulation_dropped_ms`: 따라잡기 제한을 넘어서 버린 경과 시간.

기존 `update_cpu_ms`, `draw_cpu_ms`, `swap_cpu_ms`, `draw_calls`, `glyph_misses`, 업로드 바이트도 유지한다. `swap_cpu_ms`에는 VSync/드라이버 대기가 포함될 수 있다. 시작·F11 이벤트에 GLFW 버전, swap interval, 60Hz 갱신 정책을 남긴다. CPU 시간은 GPU 타이머 결과가 아니다.

## 실제 성능 비교 절차

이 작업에서는 사용자의 기존 방침에 따라 **컴파일·게임 실행·실측 벤치마크를 수행하지 않았다.** 따라서 “FPS 저하 없음”을 실측으로 확정하지 않는다. 다음 조건으로 사용자가 비교할 수 있다.

1. 전환 전/후 Release에서 같은 PC·해상도·줌·저장 상태·NPC 수·배칭·후처리·VSync 조건을 사용한다.
2. 마을 광장, 시장, 성도, 전투 밀집 구간을 같은 경로로 각각 30초 이상 기록한다. 최소화/다른 창 전환 구간은 제외한다.
3. 처음 10초의 셰이더·모델·글리프 초기화를 제외하고 FPS, p95/p99 프레임 시간, draw CPU, update CPU, swap 대기와 drawcall을 비교한다.
4. VSync on에서 FPS만 같다고 성능이 같다고 판단하지 않는다. F11 off 구간도 따로 기록하며 서로 다른 VSync 모드는 직접 비교하지 않는다.
5. 실제 CSV로 실행한다.

```powershell
node tools/compare_framework_profiles.mjs BEFORE_frames_0.csv AFTER_frames_0.csv framework-comparison.json
```

도구는 처음 10초를 제외하고 통계와 증감률을 계산한다. p95 draw/프레임 시간이 10% 이상 증가하거나 평균 drawcall이 5% 이상 달라지면 `reviewRequired`로 표시한다. 이는 자동 원인 진단이나 성능 보장이 아니다. 고주사율에서는 갱신 없는 렌더 프레임이 있으므로 프레임당 update CPU 평균만 비교해서는 안 된다. 기존 `Analyze-RenderProfile.ps1`도 계속 쓸 수 있다.

## 수행한 검증

- 공식 아카이브 167개 파일 수와 개별 SHA-256 확인.
- GLEW Win32/x64 DLL의 PE 아키텍처 확인.
- GLFW Windows 소스 21개, 정적 라이브러리 설정, 네 솔루션 구성 및 프로젝트 참조 확인.
- 게임/GLFW 각각 Debug/Release × Win32/x64의 **MSBuild `/pp` 전처리 평가 8개 성공**. 이 명령은 컴파일·링크·후처리 타깃을 실행하지 않는다.
- 게임 소스에 남은 FreeGLUT 호출/헤더/링크 의존성이 없는지 검사.
- 키 상수·API 선언, compatibility context, 포커스·반복 입력·프레임버퍼·종료 경로와 CSV 열 수 정적 검사.
- C++ 코드 형식·XML 파싱·Git diff 공백 검사.
- CSV 비교 도구는 생성한 입력으로 정상/회귀 감지 동작만 확인한다. 생성 입력 결과는 게임 실측치가 아니다.

검사 도구: `node tools/validate_glfw_migration.mjs`. 결과: `GLFW_MIGRATION_VALIDATION.json`. 빌드 성공과 실제 GPU/입력/DPI/글꼴/최소화 성능 확인은 사용자 실행 결과가 필요하다.
