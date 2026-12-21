# SPDX-License-Identifier: MIT
{
  lib,
  stdenv,
  cmake,
  extra-cmake-modules,
  cargo,
  rustc,
  python3,
  fcitx5,
}:

stdenv.mkDerivation {
  pname = "fcitx5-hangul-semoe";
  version = "0.1.0";

  src = lib.cleanSource ../..;

  # CMake runs cargo itself; the crates have no dependencies, so the build
  # needs no network and no vendored sources.
  nativeBuildInputs = [ cmake extra-cmake-modules cargo rustc python3 ];
  buildInputs = [ fcitx5 ];

  cmakeFlags = [
    "-DCMAKE_BUILD_TYPE=Release"
    # nixpkgs' fcitx5 does not ship the TestFrontend module the integration
    # test needs; the Rust and converter tests still run.
    "-DENABLE_FCITX_TEST=OFF"
  ];

  doCheck = true;

  meta = {
    description = "Semoe (Sebeolsik Moachigi e) Korean chord keyboard for fcitx5";
    homepage = "https://github.com/lovebycoma/fcitx5-hangul-semoe";
    license = with lib.licenses; [ mit cc-by-sa-40 ];
    platforms = lib.platforms.linux;
  };
}
