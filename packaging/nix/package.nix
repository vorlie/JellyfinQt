{
  lib,
  stdenv,
  cmake,
  ninja,
  pkg-config,
  wayland-scanner,
  wrapQtAppsHook,
  qtbase,
  qtdeclarative,
  qtwayland,
  qtsvg,
  qtimageformats,
  kirigami,
  kiconthemes,
  qqc2-desktop-style,
  qtkeychain,
  breeze-icons,
  mpv-unwrapped,
  wayland,
  wayland-protocols,
  hicolor-icon-theme,
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "jellyfinqt";
  version = "1.1.0";

  src = lib.fileset.toSource {
    root = ../..;
    fileset = lib.fileset.unions [
      ../../CMakeLists.txt
      ../../LICENSE
      ../../data
      ../../src
      ../../tests
    ];
  };

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    wayland-scanner
    wrapQtAppsHook
  ];

  buildInputs = [
    qtbase
    qtdeclarative
    qtwayland
    qtsvg
    qtimageformats
    kirigami
    kiconthemes
    qqc2-desktop-style
    qtkeychain
    breeze-icons
    mpv-unwrapped
    wayland
    wayland-protocols
    hicolor-icon-theme
  ];

  cmakeFlags = [
    (lib.cmakeBool "BUILD_TESTING" finalAttrs.doCheck)
  ];

  doCheck = true;

  checkPhase = ''
    runHook preCheck
    export HOME="$TMPDIR"
    ctest --output-on-failure
    runHook postCheck
  '';

  meta = {
    description = "Native Linux desktop client for Jellyfin built with Qt 6, Kirigami, and libmpv";
    homepage = "https://github.com/vorlie/JellyfinQt";
    license = lib.licenses.gpl3Plus;
    platforms = lib.platforms.linux;
    mainProgram = "jellyfinqt";
  };
})
