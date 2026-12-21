# fcitx5-hangul-semoe

[신세기](https://github.com/Sinseiki/Semo-e_keyboard) 님의
**세모이 자판**(세벌식 모아치기 e)을 위한 [Fcitx 5](https://fcitx-im.org) 입력기입니다.

세모이는 일반 키보드에서 속기처럼 입력할 수 있도록 설계된 세벌식 한글 자판입니다.

- **한 번에 모아치기**: 한 음절의 글쇠를 순서와 상관없이 한꺼번에 누릅니다.
  글쇠를 모두 떼면 음절이 완성됩니다.
- **이어치기 & 중종성 모아치기**: 글쇠를 하나씩 치되, 중성과 종성은 순서와
  상관없이 입력할 수 있습니다.
- **약어**: 약 1,300개의 약어로 한 번의 입력을 낱말로 펼칩니다.
  (예: 초성 ㄱ + 종성 ㄱ → 국가)

> **상태:** 개발 초기 단계입니다. 엔진과 Fcitx 5 애드온은 동작하고 자동 테스트를
> 통과하지만, 실제 데스크톱 환경에서의 검증은 아직입니다. [TODO.md](TODO.md)를 참고하세요.

## 설치

### Arch Linux

저장소를 받은 뒤 `packaging/arch/`에서 패키지를 만들어 설치합니다.
(커밋된 HEAD를 빌드합니다. AUR 등록은 예정입니다.)

```sh
cd packaging/arch
makepkg -si
```

### 다른 배포판

Debian, Ubuntu, Fedora, FreeBSD 패키지도 계획하고 있습니다.

### 소스에서 빌드

필요한 것: CMake 3.21 이상, C++20 컴파일러, Fcitx 5 개발 파일,
extra-cmake-modules, gettext, Python 3(자판 데이터를 다시 만들 때만).

```sh
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

Fcitx 5를 다시 시작한 뒤 Fcitx 5 설정에서 **Hangul (Semoe)** 를 추가하세요.

## 개발

작업 규칙은 [AGENTS.md](AGENTS.md), 구조는 [docs/DESIGN.md](docs/DESIGN.md),
데이터 형식은 [docs/DATA_FORMAT.md](docs/DATA_FORMAT.md)를 참고하세요.
개발 문서는 영어로 작성합니다.

## 라이선스

- 코드: [LGPL-2.1-or-later](LICENSES/LGPL-2.1-or-later.txt)
- 자판 데이터(`data/`, `third_party/semo-e/`):
  [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt). 신세기 님의 세모이 자판에서
  가져왔습니다(ssgi.kr).

이 프로젝트는 세모이 자판 제작자, Fcitx, libhangul과 공식적인 관련이 없습니다.
