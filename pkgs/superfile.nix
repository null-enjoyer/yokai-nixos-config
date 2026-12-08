{ makeWrapper, pkg-config, qt6, stdenv, symlinkJoin, superfile }:
let
  clipboard = stdenv.mkDerivation {
    pname = "superfile-clipboard";
    version = "1";
    dontUnpack = true;
    nativeBuildInputs = [ pkg-config qt6.wrapQtAppsHook ];
    buildInputs = [ qt6.qtbase ];
    buildPhase = ''
      $CXX -std=c++17 -Wall -Wextra $(pkg-config --cflags Qt6Gui Qt6DBus) \
        ${./superfile-clipboard.cpp} -o superfile-clipboard $(pkg-config --libs Qt6Gui Qt6DBus)
    '';
    installPhase = ''
      install -Dm755 superfile-clipboard "$out/bin/superfile-clipboard"
    '';
  };
  patchedSuperfile = superfile.overrideAttrs (old: {
    patches = (old.patches or []) ++ [ ./superfile-system-clipboard.patch ];
  });
in
symlinkJoin {
  name = "superfile-${superfile.version}";
  inherit (superfile) version;
  paths = [ patchedSuperfile ];
  nativeBuildInputs = [ makeWrapper ];
  postBuild = ''
    wrapProgram "$out/bin/superfile" \
      --set SUPERFILE_SYSTEM_CLIPBOARD ${clipboard}/bin/superfile-clipboard
    ln -s superfile "$out/bin/spf"
  '';
  meta = superfile.meta // { mainProgram = "spf"; };
}
