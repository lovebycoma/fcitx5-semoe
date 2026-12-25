> [!WARNING]
> 본 프로젝트는 개인이 만든 바이브 코딩 프로젝트입니다.

<div align="center">

# fcitx5-semoe

fcitx5에서 쓰는 세모이 자판(세벌식 모아치기 e)

</div>

&nbsp;

[세모이 자판](https://github.com/Sinseiki/Semo-e_keyboard)은 신세기 님이 만든 세벌식 자판으로, 한 음절의 글쇠를 한꺼번에 눌러 치는 속기형 입력을 일반 키보드에서 할 수 있게 해 줍니다. 지금까지는 윈도우의 날개셋 입력기에서 주로 쓰였는데, 이 프로젝트는 같은 자판을 리눅스의 fcitx5에서 쓸 수 있게 만든 입력기입니다.

자판 데이터는 세모이 원본 저장소의 날개셋 자판 파일에서 그대로 변환해 쓰고, 원본이 바뀌면 매일 자동으로 받아와 빌드와 테스트를 거친 뒤 새 릴리스로 올립니다.

## 목차

- [미리 알아 둘 것](#미리-알아-둘-것)
- [빠른 시작](#빠른-시작)
- [사용법](#사용법)
- [설정](#설정)
- [문제가 생겼을 때](#문제가-생겼을-때)
- [제거](#제거)
- [직접 빌드하기](#직접-빌드하기)
- [감사의 말](#감사의-말)
- [라이선스](#라이선스)

## 미리 알아 둘 것

날개셋과 완전히 똑같지 않을 수 있는 부분도 있습니다. 모아치기 타이머가 언제부터 시간을 재는지(마지막 키를 누른 때부터로 구현했습니다), 기호 약어를 치다가 BackSpace를 누를 때의 동작 같은 것은 날개셋과 나란히 비교해 보지 못했습니다. 다르게 동작하는 것을 찾으면 이슈로 알려 주세요.

아직 첫 버전입니다. 자판 데이터(결합 규칙 439개, 키 배열)는 다른 세모이 구현과 하나하나 맞춰 보았고, 입력기는 자동 테스트로 키를 누르고 떼는 것까지 확인했습니다. 하지만 여러 데스크톱 환경과 앱에서 실제로 오래 써 본 것은 아닙니다.

한 번에 모아치기는 키를 **뗀 순간**을 알아야 합니다. fcitx5는 보통 키를 뗀 정보를 입력기에 넘겨주지만, 넘겨주지 않는 앱에서는 마지막 키를 누르고 40ms가 지나면 음절을 완성하는 타이머만으로 동작합니다. 모아치기가 이상하게 끊기면 [문제가 생겼을 때](#문제가-생겼을-때)를 보세요.

## 빠른 시작

**준비:** fcitx5가 필요합니다. 이 입력기는 fcitx5-hangul과 따로 설치되므로, 이미 쓰고 있는 한글 입력기와 함께 둘 수 있습니다.

**설치:** 릴리스마다 미리 빌드한 패키지(x86_64)가 올라갑니다. 쓰는 배포판의 줄을 복사해 실행하면 됩니다.

```sh
# Arch, Artix
sudo pacman -U https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-arch-x86_64.pkg.tar.zst

# Debian 13
curl -fLO https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-debian13-amd64.deb
sudo apt install ./fcitx5-semoe-debian13-amd64.deb

# Ubuntu 24.04 이상
curl -fLO https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-ubuntu2404-amd64.deb
sudo apt install ./fcitx5-semoe-ubuntu2404-amd64.deb

# Fedora (현재 릴리스)
sudo dnf install https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-fedora-x86_64.rpm
```

파일을 직접 받으려면 아래 링크를 씁니다. 항상 최신 릴리스의 파일이며, 이전 버전은 [릴리스 페이지](https://github.com/lovebycoma/fcitx5-semoe/releases)에 있습니다.

| 시스템 | 파일 |
| --- | --- |
| Arch, Artix | [fcitx5-semoe-arch-x86_64.pkg.tar.zst](https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-arch-x86_64.pkg.tar.zst) |
| Debian 13 | [fcitx5-semoe-debian13-amd64.deb](https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-debian13-amd64.deb) |
| Ubuntu 24.04 이상 | [fcitx5-semoe-ubuntu2404-amd64.deb](https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-ubuntu2404-amd64.deb) |
| Fedora (현재 릴리스) | [fcitx5-semoe-fedora-x86_64.rpm](https://github.com/lovebycoma/fcitx5-semoe/releases/latest/download/fcitx5-semoe-fedora-x86_64.rpm) |

**NixOS:** flake를 inputs에 넣고, 패키지를 fcitx5 애드온에 더합니다. CI에서 빌드는 확인하지만 실제 NixOS 컴퓨터에서는 아직 써 보지 못했습니다.

```nix
# flake.nix inputs
fcitx5-semoe.url = "github:lovebycoma/fcitx5-semoe";

# configuration.nix
i18n.inputMethod = {
  enable = true;
  type = "fcitx5";
  fcitx5.addons = [
    inputs.fcitx5-semoe.packages.${pkgs.system}.default
  ];
};
```

**FreeBSD, OpenBSD:** 패키지가 따로 없어서, 아래 명령으로 빌드해 root 권한 없이 홈 디렉터리에 설치합니다. CI에서 두 시스템의 VM으로 빌드와 테스트, 설치를 확인하지만 실제 BSD 데스크톱에서는 아직 써 보지 못했습니다.

```sh
# FreeBSD
pkg install git rust cmake fcitx5
fetch -o - https://raw.githubusercontent.com/lovebycoma/fcitx5-semoe/main/install.sh | sh

# OpenBSD
pkg_add git rust cmake fcitx
ftp -o - https://raw.githubusercontent.com/lovebycoma/fcitx5-semoe/main/install.sh | sh
```

**그 밖의 시스템**(다른 배포판, 다른 아키텍처)은 [직접 빌드하기](#직접-빌드하기)에 있습니다.

**켜기:** fcitx5를 재시작한 뒤(`fcitx5 -rd`, 또는 로그아웃 후 다시 로그인) fcitx5 설정(`fcitx5-configtool`)의 입력기 목록에 **한글 - 세모이** 를 추가합니다.

**업데이트:** 설치와 방법이 같습니다. 쓰는 시스템의 줄을 다시 실행하고 fcitx5를 재시작합니다. FreeBSD와 OpenBSD의 줄은 최신 소스를 받아 다시 빌드합니다. NixOS에서는 `nix flake update fcitx5-semoe` 후 다시 빌드합니다. 설정은 그대로 남습니다.

## 사용법

자판 배열과 자세한 결합 규칙은 세모이 원본 저장소의 [배열도](https://github.com/Sinseiki/Semo-e_keyboard/blob/main/images/semo-e-layout.png)와 [자판 설명](https://blog.naver.com/eekdland/220526834927)을 보세요. 여기에는 이 입력기에서 달라지는 점만 적습니다.

**모아치기와 이어치기:** 기본은 한 번에 모아치기입니다. 누른 글쇠를 모두 떼거나, 마지막 글쇠를 누르고 40ms가 지나면 음절이 완성됩니다. 글쇠를 누른 채로 Space를 같이 누르면 음절 뒤에 띄어쓰기가 붙습니다(`ㄱ` `ㅏ` Space `ㅇ` → `강 `). 이어치기로 바꾸려면 [설정](#설정)에서 입력 방식을 고릅니다.

**약어:** 조합하는 동안 약어가 있는 글자는 약어로 보이고, 음절이 완성될 때 확정됩니다. 그래서 이어치기로 `ㄱ` `ㄱ`(종성)을 치면 `국가`가 보이고, 이어서 `ㅇ`(종성)을 치면 `공격`으로 바뀌며, BackSpace를 누르면 다시 `국가`가 됩니다. 약어 목록은 원본 저장소의 [약어 표](https://github.com/Sinseiki/Semo-e_keyboard/tree/main/%EC%84%B8%EB%AA%A8%EC%9D%B4%20%EC%9E%90%ED%8C%90%20%EC%84%A4%EB%AA%85)에 있습니다.

**옛한글:** Scroll Lock을 누르면 옛한글 모드가 켜지고 꺼집니다. 켜면 숫자열에서 옛한글 자모가 나오고 약어는 꺼집니다. 상태 표시줄의 `현`/`옛` 버튼으로도 바꿀 수 있고, 바꾸는 키는 설정에서 정할 수 있습니다.

**기호 확장:** Shift+J를 누른 뒤 Shift+K, Shift+L, Shift+;으로 1, 2, 3단계를 고르고, 다음 글쇠 하나로 기호를 넣습니다. Caps Lock을 켜면 윗글쇠 기호가 나옵니다.

## 설정

fcitx5 설정에서 **한글 - 세모이** 옆의 설정 버튼을 누릅니다.

| 설정 | 기본값 | 하는 일 |
| --- | --- | --- |
| 입력 방식 | 한 번에 모아치기 | 한 번에 모아치기, 이어치기 & 중종성 모아치기 중에서 고릅니다. |
| 모아치기 타이머 | 40ms | 마지막 글쇠를 누르고 이만큼 지나면 글쇠를 누르고 있어도 음절을 완성합니다. 원본 규격은 20~100ms를 권장합니다. |
| 약어 | 켜짐 | 낱자 약어와 기호 약어를 씁니다. |
| `/`를 홀소리 윗글쇠로도 쓰기 | 꺼짐 | 한 번에 모아치기에서 `/`를 다른 낱자와 함께 누르면 `.`(오른쪽 ㅗ)처럼 동작하고, 혼자 누르면 `/`가 나옵니다. `표`, `죠`, `뺨`처럼 `.`과 `ㅂ`·`ㅈ`이 같은 약지에 걸리는 글자를 새끼손가락으로 칠 수 있습니다. 원본 세모이에는 없는 기능입니다. |
| 옛한글 모드 전환 키 | Scroll Lock | 옛한글 모드를 켜고 끄는 키입니다. |

## 문제가 생겼을 때

| 증상 | 할 일 |
| --- | --- |
| 입력기 목록에 세모이가 없음 | 설치하거나 업데이트한 뒤 fcitx5를 재시작합니다(`fcitx5 -rd`). |
| 모아치기가 중간에 끊겨 두 글자가 됨 | 글쇠를 누르는 간격이 타이머보다 깁니다. 설정에서 모아치기 타이머를 60~100ms로 늘려 봅니다. |
| 다음 글자의 자모가 앞 글자에 붙음 | 글쇠를 빨리 이어 치는 경우입니다. 타이머를 조금 줄여 봅니다. |
| 특정 앱에서만 모아치기가 이상함 | 그 앱이 키를 뗀 정보를 넘겨주지 않는 것일 수 있습니다. 앱 이름과 함께 이슈로 알려 주세요. |
| 숫자 대신 옛한글이나 기호가 나옴 | Scroll Lock(옛한글 모드)이나 Caps Lock이 켜져 있는지 확인합니다. |

## 제거

`sudo pacman -R fcitx5-semoe`, `sudo apt remove fcitx5-semoe`, `sudo dnf remove fcitx5-semoe` 중 쓰는 시스템의 명령을 실행합니다. NixOS에서는 `fcitx5.addons`와 flake inputs에서 지우고 다시 빌드합니다. `install.sh`로 설치했다면(FreeBSD, OpenBSD) 설치할 때 쓴 줄 끝의 `| sh`를 `| sh -s -- uninstall`로 바꿔 실행합니다. 설정 파일(`~/.config/fcitx5/conf/semoe.conf`)은 직접 지웁니다.

## 직접 빌드하기

CMake 3.21 이상, C++20 컴파일러, Rust 1.75 이상(cargo), fcitx5 5.1 이상의 개발 파일이 필요합니다. 엔진은 Rust로 짜여 있고 외부 크레이트를 쓰지 않아 인터넷 없이 빌드됩니다. Python 3이 있으면 자판 데이터 변환기 테스트도 같이 돕니다.

```sh
git clone https://github.com/lovebycoma/fcitx5-semoe.git
cd fcitx5-semoe
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

받은 소스에서 패키지를 만들 수도 있습니다: `cd packaging/arch && makepkg -si`(Arch), `packaging/debian/build.sh`(Debian 13, Ubuntu 24.04 이상), `packaging/fedora/build.sh`(Fedora).

구조는 [AGENTS.md](AGENTS.md)와 [docs/DESIGN.md](docs/DESIGN.md), 할 일은 [TODO.md](TODO.md)에 있습니다.

## 감사의 말

멋진 세모이 자판을 만들고 자판 데이터를 누구나 쓸 수 있게 공개해 주신 신세기 님([ssgi.kr](https://ssgi.kr))께 깊이 감사드립니다. 이 입력기는 그 자판을 리눅스로 옮긴 것입니다.

구조를 잡을 때 참고한 [fcitx5-hangul](https://github.com/fcitx/fcitx5-hangul)과 [3beol의 libhangul](https://gitlab.com/3beol/libhangul), 자판 데이터를 맞춰 볼 때 쓴 [openwnn-korean](https://github.com/Sinseiki/openwnn-korean)을 만들고 가꿔 오신 분들께도 감사드립니다.

## 라이선스

- **코드:** [MIT](LICENSE)
- **자판 데이터**(`data/`, `third_party/semo-e/`): 신세기 님의 [세모이 자판](https://github.com/Sinseiki/Semo-e_keyboard)(ssgi.kr)에서 가져온 것으로 [CC BY-SA 4.0](data/LICENSE)을 따릅니다. `data/semoe.layout`은 원본을 이 입력기의 형식으로 변환한 파일입니다.

이 프로젝트는 세모이 자판 제작자, fcitx, libhangul과 공식적인 관련이 없습니다.
