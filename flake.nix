{
  description = "HoverRaceWeb development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";
  };

  outputs = { self, nixpkgs }:
    let
      supportedSystems = [ "x86_64-linux" "aarch64-linux" "x86_64-darwin" "aarch64-darwin" ];
      forAllSystems = nixpkgs.lib.genAttrs supportedSystems;

      # The container image (and the emscripten/dockerTools toolchain it needs)
      # is Linux-only.
      linuxSystems = [ "x86_64-linux" "aarch64-linux" ];
      forLinuxSystems = nixpkgs.lib.genAttrs linuxSystems;
    in
    {
      packages = forLinuxSystems (system:
        import ./nix {
          pkgs = nixpkgs.legacyPackages.${system};
          # A path (not `self`, which is string-like) so lib.fileset can filter it.
          src = ./.;
        });

      devShells = forAllSystems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
          deps = import ./nix/deps.nix { inherit pkgs; };
          linuxLibs = pkgs.lib.optionals pkgs.stdenv.isLinux [
            pkgs.libGL
            pkgs.libx11
            pkgs.libxcursor
            pkgs.libxrandr
            pkgs.libxi
            pkgs.libxext
            pkgs.libxfixes
            pkgs.libxcb
            pkgs.wayland
            pkgs.wayland-scanner
            pkgs.libffi
            pkgs.libdecor
            pkgs.libxkbcommon
            pkgs.alsa-lib
            pkgs.libpulseaudio
            pkgs.dbus
          ];
        in
        {
          default = pkgs.mkShell {
            packages = [
              # Web (Node server + React client)
              pkgs.nodejs

              # C++ build
              pkgs.cmake
              pkgs.gcc
              pkgs.gnumake
              pkgs.pkg-config

              # Extract and repack texture archives
              (pkgs.python3.withPackages (p: [ p.pillow ]))

              # Emscripten (web/WASM build)
              pkgs.emscripten
            ] ++ linuxLibs;

            # Keep Mesa on the shell's glibc even when NixOS has newer drivers.
            LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath
              (linuxLibs ++ pkgs.lib.optional pkgs.stdenv.isLinux pkgs.mesa);
            __EGL_VENDOR_LIBRARY_DIRS = pkgs.lib.optionalString pkgs.stdenv.isLinux
              "${pkgs.mesa}/share/glvnd/egl_vendor.d:/run/opengl-driver/share/glvnd/egl_vendor.d";

            # Use the pinned sources and Nix-compatible shader compiler.
            HOVERRACE_CMAKE_CACHE = pkgs.lib.optionalString pkgs.stdenv.isLinux
              (toString deps.cmakeCache);

            shellHook = ''
              echo "HoverRaceWeb dev shell — Node $(node --version), CMake $(cmake --version | head -1)"
            '';
          };
        });
    };
}
