# 코드 스타일

프로젝트 소스와 GLSL 셰이더는 줄바꿈을 넉넉히 사용하는 스타일로 작성한다.

- 들여쓰기는 공백 4칸을 사용한다.
- 함수, 클래스, 구조체, 조건문, 반복문의 여는 중괄호는 다음 줄에 둔다(Allman).
- 한 줄짜리 조건문과 반복문에도 중괄호를 작성한다.
- 짧은 함수, 접근자, 람다도 본문을 여러 줄로 펼친다.
- 한 줄에는 하나의 문장 또는 변수 선언을 작성한다. `for`문의 헤더는 예외다.
- 함수 정의와 논리적으로 구분되는 처리 사이에는 빈 줄을 둔다.
- 긴 인자 목록과 조건식은 약 100열을 기준으로 줄바꿈한다.
- 포인터·참조 기호는 타입에 붙인다(`Renderer*`, `const Color&`).
- include 순서를 자동 정렬하지 않는다. `.cpp`의 `stdafx.h`는 첫 include로 유지한다.
- 한글 소스는 UTF-8로 저장하고, 소스 파일 줄 끝은 CRLF를 사용한다.
- `SimpleGame/Dependencies`와 빌드 출력 폴더는 포맷 대상에서 제외한다.

`.clang-format`은 Visual Studio에 포함된 clang-format 22.1.3을 기준으로 작성했다.
변수 선언 분리와 의미에 따른 빈 줄은 자동 포맷과 별도로 작성한다.

```cpp
bool Renderer::IsInitialized() const
{
    return m_Program && m_MeshCache.IsInitialized() && m_InstanceVBO && m_VAO;
}

if (!renderer)
{
    return;
}
```

PowerShell에서 프로젝트 소스만 포맷하는 예시:

```powershell
$formatter = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe'
$sources = Get-ChildItem -LiteralPath 'SimpleGame' -File |
    Where-Object { $_.Extension -in '.cpp', '.h' }
$shaders = Get-ChildItem -LiteralPath 'SimpleGame/Shaders' -File |
    Where-Object { $_.Extension -in '.vs', '.fs' }
foreach ($file in @($sources) + @($shaders))
{
    & $formatter --style=file -i $file.FullName
}
```

이 명령은 소스 포맷만 수행한다. 빌드·실행은 포함하지 않는다.
