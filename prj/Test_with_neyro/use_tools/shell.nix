{ pkgs ? import <nixpkgs> {} }:

let
  llvm = pkgs.llvmPackages_18;
in
pkgs.mkShell {
    packages = with pkgs; [
        gdb
        gnumake
        cmake
        cpr
        nlohmann_json
        curl
        pkg-config
        llvm.clang
        llvm."clang-tools"
    ];

    shellHook = ''
        echo Cpp environment is active!
        export PATH="${llvm."clang-tools"}/bin:$PATH"
    '';
}
