{
  description = "Live ASCII wallpapers and a standalone studio for Linux";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";
  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      tools = with pkgs; [ pkg-config wayland-scanner nodejs_22 gnumake ];
      libraries = with pkgs; [ wayland qt6.qtbase qt6.qtsvg ];
      protocols = "${pkgs.wayland-protocols}/share/wayland-protocols";
      runtimePath = pkgs.lib.makeBinPath [ pkgs.coreutils pkgs.nodejs_22 pkgs.ffmpeg-headless ];
    in {
      devShells.${system}.default = pkgs.mkShell {
        nativeBuildInputs = tools;
        buildInputs = libraries;
        WAYLAND_PROTOCOLS = protocols;
      };

      packages.${system}.default = pkgs.stdenv.mkDerivation {
        pname = "asciispace";
        version = pkgs.lib.removeSuffix "\n" (builtins.readFile ./VERSION);
        src = ./.;
        nativeBuildInputs = tools ++ [ pkgs.qt6.wrapQtAppsHook ];
        nativeCheckInputs = [ pkgs.ffmpeg-headless pkgs.desktop-file-utils ];
        buildInputs = libraries;
        dontWrapQtApps = true;
        preFixup = ''
          wrapQtApp "$out/lib/asciispace/desktop/asciispace-studio"
        '';
        buildFlags = [ "studio" ];
        WAYLAND_PROTOCOLS = protocols;
        enableParallelBuilding = true;
        doCheck = true;
        checkTarget = "check-desktop";
        postCheck = "desktop-file-validate packaging/asciispace.desktop";
        installFlags = [ "PREFIX=$(out)" ];
        postInstall = ''
          substituteInPlace "$out/lib/asciispace/asciispace" \
            --replace-fail 'set -eu' 'set -eu
          export PATH="${runtimePath}:$PATH"'
        '';
        doInstallCheck = true;
        installCheckPhase = ''
          bash packaging/check-install.sh "$out"
        '';
        meta = {
          description = "Animated ASCII wallpapers for Linux";
          homepage = "https://github.com/dr6m6/asciispace";
          license = pkgs.lib.licenses.gpl3Only;
          mainProgram = "asciispace";
          platforms = [ system ];
        };
      };
    };
}
