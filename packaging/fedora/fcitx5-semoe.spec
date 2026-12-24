Name:           fcitx5-semoe
Version:        0.1.0
Release:        1%{?dist}
Summary:        Semoe (Sebeolsik Moachigi e) Korean chord keyboard for fcitx5
License:        MIT AND CC-BY-SA-4.0
URL:            https://github.com/lovebycoma/fcitx5-semoe
Source0:        %{name}-%{version}.tar.gz
ExclusiveArch:  x86_64 aarch64

BuildRequires:  cargo
BuildRequires:  rust
BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules
BuildRequires:  fcitx5-devel >= 5.1
# The integration test loads fcitx5's test frontend addon.
BuildRequires:  fcitx5
BuildRequires:  python3
Requires:       fcitx5 >= 5.1

%description
An fcitx5 input method for the Semoe keyboard, a three-set Hangul layout
that can be typed as chords (all keys of a syllable at once) or
sequentially, with about 1,300 abbreviations.

%prep
%autosetup

%build
%cmake -DCMAKE_BUILD_TYPE=Release
%cmake_build

%check
%ctest

%install
%cmake_install

%files
%license LICENSE
%license data/LICENSE
%doc README.md
%{_libdir}/fcitx5/libsemoe.so
%{_datadir}/fcitx5/addon/semoe.conf
%{_datadir}/fcitx5/inputmethod/semoe.conf
%{_datadir}/fcitx5/semoe/

%changelog
* Mon Dec 21 2026 fcitx5-semoe contributors - 0.1.0-1
- First release: chord and sequential Semoe input, abbreviations, Old
  Hangul mode, and symbol extension.
