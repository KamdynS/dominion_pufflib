{
  description = "Dominion RL bot (PufferLib, CPU training)";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      python = pkgs.python312;
      # Prebuilt wheels (torch, numpy) expect these on the library path.
      runtimeLibs = with pkgs; [ stdenv.cc.cc.lib zlib llvmPackages.openmp libGL ompCompat ];
      # PufferLib's build.sh links `-lomp5` (Debian's name for LLVM libomp).
      ompCompat = pkgs.runCommand "libomp5-compat" { } ''
        mkdir -p $out/lib
        ln -s ${pkgs.llvmPackages.openmp}/lib/libomp.so $out/lib/libomp5.so
      '';
    in {
      # clangStdenv: CC=clang, CXX=clang++ (build.sh uses clang-only flags,
      # and one compiler means one OpenMP runtime).
      devShells.${system}.default = (pkgs.mkShell.override { stdenv = pkgs.clangStdenv; }) {
        packages = with pkgs; [
          python
          uv
          llvmPackages.openmp
          ompCompat
          gdb
          valgrind
          hyperfine      # simulator benchmarking
        ];

        env = {
          # Use Nix's Python; uv's downloaded Pythons don't run on NixOS.
          UV_PYTHON = "${python}/bin/python";
          UV_PYTHON_DOWNLOADS = "never";
          NIX_ENFORCE_NO_NATIVE = "0"; # allow -march=native for the simulator
          LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath runtimeLibs;
          LIBRARY_PATH = pkgs.lib.makeLibraryPath [ ompCompat pkgs.llvmPackages.openmp ];
        };

        shellHook = ''
          [ -d .venv ] && source .venv/bin/activate
        '';
      };
    };
}
