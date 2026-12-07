{
  description = "JellyfinQt - Native Linux desktop client for Jellyfin (Qt 6 / Kirigami / libmpv)";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs =
    {
      self,
      nixpkgs,
    }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAllSystems =
        f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      overlays.default = _final: prev: {
        jellyfinqt = prev.kdePackages.callPackage ./packaging/nix/package.nix { };
      };

      packages = forAllSystems (pkgs: rec {
        jellyfinqt = pkgs.kdePackages.callPackage ./packaging/nix/package.nix { };
        default = jellyfinqt;
      });

      apps = forAllSystems (
        pkgs:
        let
          pkg = self.packages.${pkgs.stdenv.hostPlatform.system}.jellyfinqt;
        in
        rec {
          jellyfinqt = {
            type = "app";
            program = nixpkgs.lib.getExe pkg;
            inherit (pkg) meta;
          };
          default = jellyfinqt;
        }
      );

      checks = forAllSystems (pkgs: {
        inherit (self.packages.${pkgs.stdenv.hostPlatform.system}) jellyfinqt;
      });

      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          inputsFrom = [ self.packages.${pkgs.stdenv.hostPlatform.system}.jellyfinqt ];
          packages = with pkgs; [
            clang-tools
            gdb
            desktop-file-utils
            appstream
          ];
        };
      });
    };
}
