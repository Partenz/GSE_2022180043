# Actor와 SceneGraph 구조

화면에 배치되는 게임 객체의 수명과 위치는 `Actor`와 `SceneGraph`가 관리한다.
`LevelOne.h`에는 레벨 1의 안전 구역·보스 조건과 진행 상태만 남긴다.

## 책임 분리

| 파일 | 역할 |
| --- | --- |
| `SimpleGame/Actor.h`, `.cpp` | 위치, 부모·자식, 활성화·표시, 충돌 영역, 갱신·렌더링·상호작용 인터페이스 |
| `SimpleGame/SceneGraph.h`, `.cpp` | Actor 소유, 생성·조회·부모 변경·지연 삭제, 갱신 순서, 렌더링 정렬, 충돌 공간 인덱스 |
| `SimpleGame/WorldActor.h` | 월드 서비스를 사용하는 Actor의 공통 기반 |
| `SimpleGame/PlayerActor.*` | 입력에 따른 이동, 이동 기록, 플레이어 표시 |
| `SimpleGame/Enemy.*` | 적 추적, 공격, 사망 보상, 일반 적·늑대·보스 표시 |
| `SimpleGame/Projectile.*` | 발사체 이동, 수명, 충돌과 피해 |
| `SimpleGame/Loot.*` | 드롭 표시, 자석 이동, 습득 효과, 소멸 |
| `SimpleGame/WorldActors.*` | 일반 NPC, 건물, 모닥불, 배치물, 지형 청크, 지면 효과, HUD |
| `SimpleGame/LegacyNPC.*` | 이전 삶의 기록과 대화를 가진 NPC |
| `SimpleGame/PlayerProgress.*`, `LifeRecord.h` | 캐릭터 성장 수치와 삶의 기록 |
| `SimpleGame/WorldSession.h`, `NavigationField.h` | 세션 데이터와 공유 경로 탐색 데이터 |
| `SimpleGame/WorldScene.cpp` | 씬 구성, 초기 배치, 렌더링 패스 연결 |
| `SimpleGame/World.cpp`, `WorldGameplay.cpp` | 절차적 월드·카메라·공통 표현, 경로 탐색, 레벨 진행과 전승 등 월드 서비스 |

## 현재 씬 계층

```text
Root
├─ Terrain
│  └─ TerrainChunkActor (16 × 16)
│     ├─ PropActor (나무, 바위, 상자, 약초, 기록석, 성소)
│     └─ Actor (물 타일의 비시각 충돌 노드)
├─ Village
│  ├─ NPCActor
│  ├─ HouseActor
│  └─ HearthActor
├─ PlayerActor
├─ Enemies → Enemy
├─ Projectiles → Projectile
├─ Loot → Loot
├─ Legacies → LegacyNPC
├─ WorldEffectsActor
└─ HUDActor
```

지형은 청크 Actor 하나가 타일들을 묶어서 그린다. 나무·상자 같은 독립 배치물은
청크의 자식 Actor다. UI의 개별 글자와 장식은 HUDActor의 렌더링 구성 요소다.
Actor마다 GPU 메시를 만들지 않으며 기존 MeshCache와 외부 셰이더를 공유한다.

## 소유와 수명

- `Spawn<T>(parentId, ...)`가 생성하고 SceneGraph가 `unique_ptr`로 단독 소유한다.
- 장기간 보관할 참조는 `ActorId`를 사용하고 `Get<T>(id)`로 다시 조회한다.
  ID는 같은 SceneGraph 안에서 재사용하지 않으며, 없거나 삭제 예약된 노드는 `nullptr`다.
- `FindAll<T>()`는 활성 노드의 스냅샷을 반환한다. 기반 타입으로 조회하면 파생 타입도 포함한다.
  타입 목록은 생성·삭제 시 갱신하여 반복 조회 때 전체 노드에 RTTI 검색을 수행하지 않는다.
- `Destroy()`는 자신과 하위 노드를 즉시 조회·갱신·렌더링·충돌 대상에서 제외한다.
  실제 메모리 해제는 순회 밖의 `CollectDestroyed()`에서 일어난다.
  반환된 포인터는 소유권이 없으며 다음 수거 이후 보관해서 사용하면 안 된다.
- 부모 삭제 시 자식도 함께 삭제한다. 루트 삭제와 순환 부모 관계는 허용하지 않는다.
- 청크 해제 시 배치물과 물 충돌 노드도 해제된다. 상자 사용 기록은 월드 좌표 키로 별도 보관한다.
  재시작은 적·발사체·드롭 그룹을 비우고 전승 NPC 그룹은 유지한다.
- 현재 플레이어 포인터는 월드가 유지하는 비소유 참조다. 재시작 때 플레이어 Actor를 삭제하지 않고
  성장 상태와 위치를 초기화한다.

## 위치·표시·충돌

- `SetLocalPosition`은 부모 기준, `SetWorldPosition`은 월드 기준이다.
  현재 변환은 2.5D 월드의 XY 평행 이동이며 회전·스케일 계층은 포함하지 않는다.
- `Reparent(childId, parentId, true)`는 월드 위치를 유지한다. `false`면 기존 로컬 위치를 유지한다.
  갱신·렌더링 순회 중 부모 변경은 `false`를 반환하므로 프레임 사이에 적용한다.
- 부모가 비활성화되면 자식의 갱신·렌더링·상호작용·충돌도 중단된다.
  `SetVisible(false)`는 표시만 숨기며 갱신과 충돌은 유지한다.
- 충돌은 `SetCollisionBox(반너비, 반높이)` 또는 `SetCollisionCircle(반지름)`으로 설정한다.
  크기 0은 충돌을 끈다. 부모 이동, 활성화, 생성·삭제 시 공간 인덱스를 무효화하고
  다음 충돌 조회에서 재구성한다. 실제 이동과 발사체 판정은 `World::Walkable`을 통해 이를 사용한다.
- 절차적 지형의 스트리밍·저장 키는 고정 월드 격자 기준이다. 청크와 자식의 렌더링·충돌은
  부모 이동을 따르지만, 무한 지형 전체를 이동 가능한 맵으로 바꾸는 스트리밍 기능은 포함하지 않는다.
  현재 Terrain 그룹과 청크 앵커는 생성된 격자 위치에서 사용한다.

## 갱신과 렌더링

갱신이 필요한 Actor는 `tickEnabled = true`로 설정하고 `Update(float dt)`를 구현한다.
현재 순서는 플레이어(0), 마을 NPC(10), 발사체(20), 적(30), 드롭(40)이다.
갱신 도중 생성된 Actor는 다음 갱신부터 동작하며 해당 프레임 렌더링에는 참여할 수 있다.
지형과 건물 등 정적 노드는 매 프레임 빈 Update를 호출하지 않는다.

렌더링은 Terrain → GroundEffects → World → 후처리 → UI 순서다.
World Actor는 월드 X + Y + depthOffset, drawOrder, ID 순으로 정렬한다.
부모 계층과 별도로 월드 깊이를 정렬하므로 서로 다른 청크와 그룹의 객체도 함께 정렬된다.
플레이어 이후 그려지는 `occludesPlayer` 객체에는 기존 가림 반투명 처리를 적용한다.
HDR·Bloom은 월드 패스에, HUD는 후처리 이후에 적용한다.

## 새 Actor 추가 예시

렌더링이 필요한 객체는 `drawable = true`, 갱신이 필요한 객체는 `tickEnabled = true`로 설정한다.
다음은 게임 월드와 독립적으로 재사용할 수 있는 SceneGraph의 기본 사용 예다.

```cpp
class MovingActor : public Actor
{
public:

    MovingActor()
    {
        tickEnabled = true;
    }

    void Update(float dt) override
    {
        Translate(dt, 0.0);
    }
};

SceneGraph scene;
auto& group = scene.Spawn<Actor>(scene.Root());
group.SetLocalPosition(10.0, 5.0);

auto& actor = scene.Spawn<MovingActor>(group.Id());
actor.SetLocalPosition(2.0, 0.0); // 월드 위치 (12, 5)
const ActorId actorId = actor.Id();

scene.Update(0.1f);
scene.Destroy(actorId);
scene.CollectDestroyed();
```

실제 월드 배치는 `World::InitializeScene` 또는 해당 생성 서비스에서 수행한다.
새 클래스의 `Draw(Renderer&)`와 상호작용 가상 함수를 구현하면 씬 그래프의 타입 분기나
렌더링 목록을 수정할 필요가 없다. 월드 좌표 투영·게임 규칙 연동은 WorldActor와 월드 서비스를 사용한다.
새 소스는 Visual Studio 프로젝트와 필터에 등록한다.

Actor 구조 변경에서 빌드·실행·렌더링 확인은 수행하지 않았다. 외부 AI 대화는 아직 연결하지 않았다.
이후 추가된 SaveGame/WorldSave는 데이터 스냅샷을 파일에 저장하고, 불러올 때 SceneGraph로
Actor를 다시 생성한다. 포인터나 Actor ID는 영구 저장하지 않는다. 자세한 내용은 SAVE_SYSTEM.md 참고.
