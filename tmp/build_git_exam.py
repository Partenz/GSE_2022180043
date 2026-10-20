from pathlib import Path
import html, json, re

OUT = Path('output/git_practice_exam.html')
questions = []
def question(title, intro, sources, script, asks, answers):
    rows=[]
    for raw in script.strip().splitlines():
        parts=raw.split(' | ',1)
        rows.append({'cmd':parts[0], 'note':parts[1] if len(parts)>1 else ''})
    assert len(rows)>=30, (title,len(rows))
    questions.append(dict(title=title,intro=intro,sources=sources,rows=rows,asks=asks,answers=answers))

question('파일 상태와 세 저장 공간',
 'a.txt의 내용을 a → ab → abc 순서로 바꾼다. 각 vim 행의 오른쪽 지시대로 파일 전체를 편집하고 저장한 뒤 다음 행으로 진행한다.',
 [(4,'8, 10, 12'),(5,'4~7, 10~12'),(9,'15~22')],
 '''git init
git status
vim a.txt | 전체 내용: a
git status
git add a.txt
git status
git diff --staged
git commit -m "a"
git status
git log
vim a.txt | 전체 내용: ab
git status
git diff
git add a.txt
git status
git diff --cached
vim a.txt | 전체 내용: abc
git status
git diff
git diff --staged
git commit -m "ab"
git status
git diff
git log
git add .
git status
git diff --staged
git commit -m "abc"
git status
git diff
git diff --cached
git log''',
 ['04·06·09행 직후 a.txt의 상태를 각각 적으시오.',
  '17행 직후 HEAD의 커밋·Staging Area·Working Directory에 있는 a.txt의 내용을 표로 적으시오.',
  '19행과 20행은 각각 어느 두 공간의 차이를 보여주는가? 이때 비교되는 내용을 적으시오.',
  '21행 커밋에 저장되는 내용과 22행에서 변경이 남는 이유를 설명하시오.',
  '28행 직후 세 공간의 내용과 최종 커밋 수를 적으시오.'],
 ['04행은 Untracked, 06행은 Staged, 09행은 커밋된 내용과 같아 변경이 없는 상태이다.',
  '17행 직후: HEAD의 커밋 a / Staging Area ab / Working Directory abc.',
  '19행 git diff: Staging Area ab와 Working Directory abc 비교. 20행 git diff --staged: HEAD의 커밋 a와 Staging Area ab 비교.',
  '21행은 스테이징된 ab를 커밋한다. Working Directory에는 abc가 있으므로 커밋 뒤에도 수정 사항이 남는다. 근거: Lecture 5, 6~7·11~12쪽.',
  '28행 직후 세 공간 모두 abc이며, 커밋은 a → ab → abc의 3개이다.'])

question('파일 이름 변경과 삭제',
 'a.txt와 b.txt를 만든 뒤 이름 변경·삭제를 수행한다. 각 구간에서 Working Directory와 Staging Area를 구분하시오.',
 [(4,'12'),(5,'4~5, 7~12')],
 '''git init
vim a.txt | 전체 내용: a
vim b.txt | 전체 내용: b
git status
git add .
git diff --staged
git commit -m "a b"
git status
git mv a.txt c.txt
git status
git diff --cached
git commit -m "mv a c"
git status
git log
git rm b.txt
git status
git diff --staged
git commit -m "rm b"
git status
git log
git rm --cached c.txt
git status
git diff --cached
git commit -m "cached c"
git status
git add c.txt
git status
git diff --staged
git commit -m "add c"
git status
git log
git diff''',
 ['09행의 git mv를 강의자료에 나온 3개의 명령으로 풀어 쓰시오.',
  '15행의 git rm을 강의자료에 나온 2개의 명령으로 풀어 쓰시오.',
  '15행과 21행 직후, 삭제 대상 파일이 Working Directory에 남는지를 비교하시오.',
  '24행 이후 26행에서 c.txt를 다시 추가할 수 있는 이유를 설명하시오.',
  '29행 직후 커밋 스냅샷에 포함되는 파일 이름과 내용을 적으시오.'],
 ['mv a.txt c.txt → git rm a.txt → git add c.txt. Lecture 5, 9쪽의 동등한 동작이다.',
  'rm b.txt → git add b.txt. Lecture 5, 8쪽의 동등한 동작이다.',
  '15행: b.txt는 stage와 working 양쪽에서 삭제된다. 21행: c.txt는 stage에서만 삭제되고 Working Directory에는 남는다.',
  'git rm --cached는 Working Directory의 파일을 지우지 않는다. 따라서 남아 있는 c.txt를 git add c.txt로 다시 추적할 수 있다.',
  'c.txt 하나이며 내용은 a이다. b.txt는 삭제되었고 a.txt는 c.txt로 이름을 바꾸었다.'])

question('브랜치 생성과 HEAD 이동',
 '초기 커밋 이후 현재 브랜치 이름은 master라고 가정한다. 커밋 메시지를 커밋의 식별 이름으로 사용한다. 모든 checkout은 변경 사항을 커밋한 상태에서 수행한다.',
 [(6,'4~6, 11'),(7,'4~15'),(9,'10')],
 '''git init
vim a.txt | 전체 내용: a
git add .
git commit -m "a"
git branch
git branch testing
git branch
git branch -v
git checkout testing
git status
vim a.txt | 전체 내용: ab
git diff
git add a.txt
git diff --staged
git commit -m "ab"
git status
git branch -v
git log
git checkout master
git status
git branch -v
git log
vim b.txt | 전체 내용: b
git add b.txt
git status
git commit -m "b"
git status
git branch -v
git checkout testing
git status
git branch -v
git log''',
 ['06행 직후 HEAD가 속한 브랜치와 두 브랜치가 가리키는 커밋을 적으시오.',
  '09행과 19행에서 HEAD 및 Working Directory의 기반이 어떻게 달라지는지 설명하시오.',
  '15행과 26행의 새 커밋이 각각 어느 브랜치에 만들어지는지, 부모 커밋은 무엇인지 적으시오.',
  '29행 직후 a.txt의 내용과 b.txt의 존재 여부를 적으시오.',
  '강의자료에서 checkout 시 확인한다고 한 두 가지 사항을 쓰시오.'],
 ['HEAD는 계속 master에 있다. master와 testing은 모두 커밋 a를 가리킨다. 브랜치 생성 자체는 이동이 아니다.',
  '09행: HEAD가 testing을 가리킨다. 이 시점에는 두 브랜치의 기반 커밋이 같다. 19행: HEAD는 master로 이동하고 Working Directory는 master의 커밋 a를 기반으로 한다.',
  '15행의 ab는 testing에, 26행의 b는 master에 만들어진다. 둘의 부모는 공통으로 첫 커밋 a이다. Lecture 6, 6쪽의 parent 관계를 적용한다.',
  'testing에는 a.txt의 내용 ab가 있고 b.txt는 없다. b.txt는 master에서 추가하고 커밋했기 때문이다.',
  'Staging Area가 비어 있는지, Working Directory 내용에 변화가 있는지를 확인한다. Lecture 7, 12~15쪽.'])

question('Fast forward 병합과 브랜치 관리',
 '초기 커밋 뒤 브랜치 이름은 master이다. master에서는 새 커밋을 만들지 않고 testing에서만 작업한 뒤 병합한다.',
 [(4,'12'),(5,'4~7, 10'),(7,'4~8'),(8,'4~10'),(9,'7, 10')],
 '''git init
vim a.txt | 전체 내용: a
git add .
git commit -m "a"
git branch testing
git branch -v
git checkout testing
vim a.txt | 전체 내용: ab
git status
git add a.txt
git diff --staged
git commit -m "ab"
git status
git log
git branch -v
git checkout master
git status
git branch -v
git branch --merged
git branch --no-merged
git merge testing
git status
git branch -v
git log
git branch --merged
git branch --no-merged
git branch -d testing
git branch
git branch -v
git status
git diff
git log''',
 ['20행에서 testing이 출력되는 이유를 두 브랜치의 커밋 관계로 설명하시오.',
  '21행은 강의자료의 어떤 병합 Case인가? 새 병합 커밋이 필요한지와 master가 가리킬 커밋을 적으시오.',
  '21행 직후 a.txt의 내용 및 master와 testing이 가리키는 커밋을 적으시오.',
  '25행과 26행에서 master와 testing의 출력 여부를 적으시오.',
  '27행 뒤 남는 브랜치를 쓰고, 강의자료에 제시된 강제 삭제 옵션도 쓰시오.'],
 ['testing의 마지막 커밋 ab는 아직 master에 병합되지 않았다. master는 a에 남아 있다.',
  'Lecture 8의 Case 1, Fast forward merge이다. 새 병합 커밋 없이 master가 testing의 마지막 커밋 ab로 이동한다.',
  'a.txt는 ab이다. master와 testing은 모두 커밋 ab를 가리킨다.',
  '25행 --merged에는 master와 testing 모두 나온다. 26행 --no-merged에는 두 브랜치 모두 나오지 않는다. 근거: Lecture 9, 10쪽.',
  'master만 남는다. 강제 삭제 옵션은 -D이다. 삭제되는 대상은 testing 브랜치이다.'])

question('갈라진 브랜치의 Three way merge',
 '초기 커밋 뒤 현재 브랜치는 master이다. 공통 커밋에서 갈라져 testing은 a.txt만, master는 b.txt만 변경한다. 병합이 완료되면 다음 행으로 진행한다.',
 [(4,'12'),(5,'4~7, 10~11'),(6,'6'),(7,'4~8'),(8,'13~17'),(9,'10')],
 '''git init
vim a.txt | 전체 내용: a
vim b.txt | 전체 내용: b
git add .
git commit -m "a b"
git branch testing
git checkout testing
vim a.txt | 전체 내용: ab
git status
git diff
git add a.txt
git diff --staged
git commit -m "ab b"
git status
git log
git checkout master
git status
vim b.txt | 전체 내용: bc
git diff
git add b.txt
git diff --cached
git commit -m "a bc"
git status
git branch -v
git branch --no-merged
git merge testing
git status
git branch -v
git log
git branch --merged
git branch --no-merged
git diff''',
 ['26행 직전 두 브랜치의 마지막 커밋과 공통 기준 커밋을 메시지로 적으시오.',
  '26행이 Fast forward 병합과 다른 이유와 강의자료의 병합 명칭을 쓰시오.',
  '병합이 비교하는 세 스냅샷의 a.txt·b.txt 내용을 각각 적으시오.',
  '병합 결과 a.txt·b.txt의 내용을 적으시오.',
  '이 문제의 병합 결과 커밋과 두 브랜치의 마지막 커밋 관계를 그림으로 나타내시오.'],
 ['master: a bc / testing: ab b / 공통 기준: a b.',
  '두 브랜치가 공통 기준 이후 각자 별도의 커밋을 만들었다. Lecture 8의 Case 2, Three way merge에 해당한다. 공통 기준 커밋을 이용해 두 끝의 변경을 합친다.',
  '공통 기준: a.txt=a, b.txt=b. master: a.txt=a, b.txt=bc. testing: a.txt=ab, b.txt=b.',
  'a.txt=ab, b.txt=bc. 각 브랜치에서 다른 파일에 만든 변경을 합친 결과이다. Lecture 8, 13~17쪽의 세 스냅샷 병합 방식을 적용한 구성 문제이다.',
  '공통 a b에서 master의 a bc와 testing의 ab b가 갈라진다. 두 끝을 합친 결과 커밋을 master가 가리키며 testing은 ab b에 남는다. Lecture 8, Case 2의 그래프를 적용한다.'])

question('reset의 세 옵션과 저장 공간 비교',
 'file.txt를 v1 → v2 → v3로 커밋한다. <C2>와 <C3>는 20행 git log에서 확인한 v2·v3의 실제 커밋 ID로 대체한다. 꺾쇠 표기 자체는 입력하지 않는다. 강의자료의 예시 ID를 실행 시 그대로 쓸 수 있다는 뜻은 아니다. 각 비교는 HEAD·Index·Working Directory가 모두 v3인 상태에서 시작한다.',
 [(4,'12'),(5,'4~7, 10~11'),(9,'16~26')],
 '''git init
vim file.txt | 전체 내용: v1
git status
git add .
git status
git commit -m "v1"
git status
vim file.txt | 전체 내용: v2
git diff
git add .
git diff --staged
git commit -m "v2"
git status
vim file.txt | 전체 내용: v3
git diff
git add .
git diff --cached
git commit -m "v3"
git status
git log
git reset --soft <C2>
git status
git diff --staged
git diff
git reset --hard <C3>
git status
git reset --mixed <C2>
git status
git diff --cached
git diff
git reset --hard <C3>
git status
git reset --hard <C2>
git status
git diff --staged
git diff
git log''',
 ['将21·27·33행 직후 HEAD가 가리키는 커밋·Index·Working Directory의 file.txt 내용을 표로 적으시오.'.replace('将',''),
  '21·27·33행에서 각각 어느 공간까지 업데이트되는지 강의자료의 1·2·3단계로 설명하시오.',
  '23행과 24행 중 차이를 보여주는 쪽을 고르고, 비교되는 내용을 쓰시오.',
  '29행과 30행 중 차이를 보여주는 쪽을 고르고, 비교되는 내용을 쓰시오.',
  '25행과 31행이 필요한 이유 및 34~36행의 상태를 설명하시오.'],
 ['21행 --soft: HEAD v2 / Index v3 / Working Directory v3. 27행 --mixed: HEAD v2 / Index v2 / Working Directory v3. 33행 --hard: 세 공간 모두 v2.',
  '--soft는 1단계 HEAD 브랜치 이동. --mixed는 1단계와 2단계 Index 업데이트. --hard는 1·2단계와 3단계 working dir 업데이트. Lecture 9, 24~26쪽.',
  '23행 --staged가 HEAD v2와 Index v3의 차이를 보여준다. 24행은 Index와 Working Directory가 모두 v3이므로 차이가 없다.',
  '30행 git diff가 Index v2와 Working Directory v3의 차이를 보여준다. 29행은 HEAD와 Index가 모두 v2이므로 차이가 없다.',
  '25·31행은 다음 옵션을 같은 초기 조건인 v3/v3/v3에서 비교하도록 되돌린다. 34행은 변경 없는 상태이며 35·36행 모두 차이가 없다.'])

def esc(s): return html.escape(str(s))
cards=[]
for i,q in enumerate(questions,1):
    lines=''.join(f'<div class="cmdrow"><span class="ln">{j:02}</span><code>{esc(r["cmd"])}</code>{"<span class=note>"+esc(r["note"])+"</span>" if r['note'] else ""}</div>' for j,r in enumerate(q['rows'],1))
    asks=''.join(f'<li><label for="q{i}a{j}">{esc(a)}</label><textarea id="q{i}a{j}" aria-label="문제 {i} 소문항 {j} 답안" placeholder="답안을 적으세요."></textarea></li>' for j,a in enumerate(q['asks'],1))
    answers=''.join('<li>'+esc(a)+'</li>' for a in q['answers'])
    sources=' · '.join(f'Lecture {n}, PDF {p}쪽' for n,p in q['sources'])
    cards.append(f'''<article class="question" id="q{i}"><div class="qtop"><span class="eyebrow">QUESTION {i:02}</span><span class="pill">명령 {len(q['rows'])}줄 · 5문항</span></div><h2>{esc(q['title'])}</h2><p class="intro">{esc(q['intro'])}</p><div class="terminal"><div class="terminalbar"><span class="dots">● ● ●</span> 명령 순서 <span>오른쪽 설명은 입력하지 않음</span></div>{lines}</div><div class="tasks"><h3>풀이</h3><ol>{asks}</ol></div><details class="solution"><summary>정답 · 해설 보기</summary><ol>{answers}</ol></details><footer class="sources">출처: {esc(sources)}</footer></article>''')
total=sum(len(q['rows']) for q in questions)
nav=''.join(f'<a href="#q{i}"><span>{i:02}</span>{esc(q["title"])}</a>' for i,q in enumerate(questions,1))
page=r'''<!doctype html><html lang="ko"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Git 예비 시험 | 게임 소프트웨어 공학</title><style>
:root{--ink:#182b37;--muted:#526773;--paper:#f4f6f4;--teal:#087f72;--line:#dce4df}*{box-sizing:border-box}html{scroll-behavior:smooth;scroll-padding-top:24px}body{margin:0;background:var(--paper);color:var(--ink);font-family:"Malgun Gothic","Apple SD Gothic Neo",sans-serif;line-height:1.75}header{background:#102c31;color:white;padding:54px max(24px,calc((100% - 1120px)/2)) 44px}.eyebrow{font-size:12px;font-weight:700;letter-spacing:.13em;color:var(--teal)}header .eyebrow{color:#7cdbbf}h1{font-size:clamp(30px,5vw,48px);line-height:1.25;letter-spacing:-.04em;margin:14px 0}header p{color:#bfd0d2;max-width:750px}.stats{display:flex;gap:28px;margin-top:26px}.stats strong{font-size:27px;color:white}.stats span{font-size:13px;color:#b5d1cc;margin-left:8px}.layout{max-width:1168px;padding:32px 24px 60px;margin:auto;display:grid;grid-template-columns:220px minmax(0,1fr);gap:30px}aside{position:sticky;top:24px;align-self:start}aside h2{font-size:12px;letter-spacing:.12em;color:var(--muted)}nav a{display:flex;align-items:baseline;gap:10px;color:var(--ink);text-decoration:none;padding:10px 0;font-size:13px;border-bottom:1px solid var(--line)}nav a span{color:var(--teal);font-weight:700}button{cursor:pointer;border:1px solid var(--line);background:white;color:var(--ink);padding:10px 13px;border-radius:7px;font:inherit;font-size:12px}button:hover{border-color:var(--teal);color:var(--teal)}.controls{display:flex;flex-wrap:wrap;gap:7px;margin-top:22px}.scope{background:#e6efea;border:1px solid #cdded3;border-radius:12px;padding:23px 26px;margin-bottom:25px}.scope h2{font-size:17px;margin:0 0 9px}.scope p,.scope li{font-size:13px}.scope ul{padding-left:20px;margin-bottom:0}.question{background:white;border:1px solid var(--line);border-radius:14px;padding:29px;margin-bottom:26px;overflow:hidden}.qtop{display:flex;justify-content:space-between;gap:12px;align-items:center}.pill{font-size:11px;background:#e9f5ee;color:#256852;padding:4px 10px;border-radius:20px}h2{font-size:24px;letter-spacing:-.035em;margin:13px 0}.intro{font-size:14px;color:var(--muted)}.terminal{border-radius:9px;overflow:hidden;background:#152b35;color:#e6f1ef;margin:23px 0;font-size:13px}.terminalbar{font-size:11px;background:#203a44;padding:10px 14px;color:#a2bcbf;display:flex;gap:10px}.terminalbar>span:last-child{margin-left:auto;font-size:10px}.dots{color:#83baaa;font-size:9px;letter-spacing:2px}.cmdrow{display:flex;gap:12px;padding:3px 14px;min-height:28px;align-items:baseline}.cmdrow:nth-child(odd){background:#ffffff03}.cmdrow:last-child{padding-bottom:14px}.cmdrow:nth-child(2){padding-top:13px}.ln{width:22px;flex-shrink:0;color:#88a0a9;font:11px Consolas,monospace;text-align:right;user-select:none}code{font-family:Consolas,"Courier New",monospace;white-space:pre-wrap;overflow-wrap:anywhere;min-width:0}.note{font-size:11px;color:#a5d1bd;margin-left:auto;padding-left:8px}h3{font-size:16px}.tasks ol,.solution ol{padding-left:24px}.tasks li{font-size:14px;padding-left:3px;margin:16px 0}.tasks label{display:block}textarea{display:block;margin-top:9px;width:100%;min-height:85px;border:1px solid #d8e2dc;border-radius:7px;padding:12px;font:13px/1.7 "Malgun Gothic",sans-serif;resize:vertical;background:#fbfcfa;color:var(--ink)}textarea:focus{outline:2px solid #8ac4ae;outline-offset:1px}.solution{background:#f0f6f1;border:1px solid #d8e6dc;border-radius:8px;padding:14px 18px;margin-top:23px}.solution summary{font-size:13px;font-weight:700;cursor:pointer;color:#256852}.solution li{font-size:13px;margin:12px 0}.sources{font-size:11px;color:#62716c;border-top:1px solid var(--line);margin-top:22px;padding-top:14px}.endnote{color:var(--muted);font-size:12px;padding:0 5px}.save-status{display:block;font-size:11px;color:var(--muted);margin-top:12px}a:focus-visible,button:focus-visible,summary:focus-visible{outline:2px solid var(--teal);outline-offset:4px}@media(max-width:800px){.layout{grid-template-columns:1fr;padding:20px 14px}aside{position:static}nav{display:grid;grid-template-columns:1fr 1fr;gap:0 16px}.question{padding:20px 16px}.cmdrow{padding-left:8px;padding-right:8px;gap:8px}.note{font-size:10px;max-width:110px}header{padding:36px 24px}.terminalbar>span:last-child{display:none}}@media print{@page{size:A4;margin:15mm}body{background:white;font-size:11px}header{background:white;color:#182b37;padding:0 0 15px}header p,header .eyebrow,.stats strong,.stats span{color:#182b37}.layout{display:block;padding:0}aside,.controls,.save-status{display:none}.question{padding:14px 0;border:0;border-radius:0;break-before:page;overflow:visible}.scope{background:white}h2{font-size:21px}.terminal{background:#f5f5f5;color:black;border:1px solid #ccc;break-inside:avoid;font-size:10px}.terminalbar{background:#eee;color:#333}.cmdrow{min-height:17px;padding-top:0;padding-bottom:0}.ln,.note{color:#555}.note{font-size:9px}.cmdrow:last-child{padding-bottom:7px}textarea{min-height:65px;background:white}.solution{background:white;break-inside:avoid}.solution:not([open]){display:none}.sources{color:#444}.tasks li{break-inside:avoid}.qtop{break-after:avoid}}
</style></head><body><header><div class="eyebrow">GAME SOFTWARE ENGINEERING / GIT PRACTICE</div><h1>Git 예비 시험</h1><p>명령을 따라가며 파일의 상태, HEAD의 위치, 브랜치와 스냅샷의 변화를 설명해 보세요.</p><div class="stats"><div><strong>6</strong><span>대문제</span></div><div><strong>30</strong><span>소문항</span></div><div><strong>__TOTAL__</strong><span>명령줄</span></div></div></header><div class="layout"><aside><h2>문제 바로가기</h2><nav>__NAV__</nav><div class="controls"><button id="toggle">모든 해설 열기</button><button id="print">인쇄 / PDF 저장</button><button id="download">답안 내려받기</button></div><span class="save-status" id="saveStatus">답안은 이 브라우저에 자동 저장됩니다.</span></aside><main><section class="scope"><h2>출제 범위와 풀이 조건</h2><p>제공된 Lecture 1~9를 확인하고 Git 실습 내용이 있는 Lecture 4~9의 명령·개념만 사용했습니다. 아래 문제는 원문에 실린 시험문제가 아니라, 해당 범위의 예제를 조합한 연습 문제입니다. 파일 내용과 커밋 메시지는 상태 추적을 위한 문제 조건입니다.</p><ul><li>각 대문제는 독립적입니다. 새 실습 폴더에서 시작하며 작성자 설정 등 커밋 준비는 끝난 상태로 가정합니다. master가 필요한 문제는 해당 브랜치 이름을 전제로 합니다.</li><li>번호가 붙은 한 행은 명령 한 줄입니다. vim 편집 지시, 설명, 소문항은 명령줄 수에 포함하지 않았습니다. vim은 파일을 편집·저장하고 종료한 뒤 계속 진행합니다.</li><li>PDF의 인쇄용 긴 대시·따옴표·명령어 대소문자는 입력 가능한 표기로 정리했습니다. Lecture 5의 staged|cached는 --staged와 --cached를 각각 사용했습니다.</li><li>정확한 커밋 해시나 상태 출력 문구를 외우기보다 내용·상태·커밋 관계를 답하세요. reset 문제의 ID는 문제에서 지정한 실제 ID로 바꿉니다.</li><li>출처 쪽수는 표지부터 센 PDF 페이지입니다. 해설은 기본으로 접혀 있으며 인쇄 시 현재 펼친 해설만 포함됩니다.</li></ul></section>__CARDS__<p class="endnote">외부 문서·웹 자료는 출제에 사용하지 않았습니다. 제공 PDF에 명령 형식이 없는 원격 작업, rebase, stash, tag 등의 명령은 포함하지 않았습니다.</p></main></div><script>
const fields=[...document.querySelectorAll('textarea')];const key='tuk-git-exam-v1';const status=document.getElementById('saveStatus');try{const saved=JSON.parse(localStorage.getItem(key)||'{}');fields.forEach(f=>f.value=saved[f.id]||'')}catch{status.textContent='자동 저장을 사용할 수 없습니다. 답안 내려받기를 이용하세요.'}fields.forEach(f=>f.addEventListener('input',()=>{try{localStorage.setItem(key,JSON.stringify(Object.fromEntries(fields.map(x=>[x.id,x.value]))));status.textContent='답안 저장됨 · 이 브라우저'}catch{status.textContent='자동 저장 불가 · 답안을 내려받으세요.'}}));document.getElementById('toggle').onclick=()=>{const ds=[...document.querySelectorAll('.solution')],open=ds.some(d=>!d.open);ds.forEach(d=>d.open=open);document.getElementById('toggle').textContent=open?'모든 해설 닫기':'모든 해설 열기'};document.getElementById('print').onclick=()=>window.print();document.getElementById('download').onclick=()=>{const text=[...document.querySelectorAll('.question')].map(q=>q.querySelector('h2').textContent+'\n'+[...q.querySelectorAll('.tasks li')].map((li,i)=>(i+1)+'. '+li.querySelector('label').textContent+'\n'+li.querySelector('textarea').value).join('\n\n')).join('\n\n--------------------\n\n');const url=URL.createObjectURL(new Blob([text],{type:'text/plain;charset=utf-8'}));const a=document.createElement('a');a.href=url;a.download='Git_예비시험_내답안.txt';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000)};
</script></body></html>'''
page=page.replace('__TOTAL__',str(total)).replace('__NAV__',nav).replace('__CARDS__',''.join(cards))
OUT.write_text(page,encoding='utf-8')
Path('tmp/git_exam_manifest.json').write_text(json.dumps(questions,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps({'output':str(OUT.resolve()),'command_lines':[len(q['rows']) for q in questions],'total':total},ensure_ascii=True))
