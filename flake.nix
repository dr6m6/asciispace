{
  description = "asciispace · native ASCII wallpapers for Noctalia";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";
  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
    in {
      devShells.${system}.default = pkgs.mkShell {
        nativeBuildInputs = with pkgs; [ pkg-config wayland-scanner nodejs_22 gnumake ];
        buildInputs = [ pkgs.wayland ];
        WAYLAND_PROTOCOLS = "${pkgs.wayland-protocols}/share/wayland-protocols";
      };
    };
}
