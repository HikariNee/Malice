{
  description = "C++ development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { nixpkgs, ... }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
        "x86_64-darwin"
        "aarch64-darwin"
      ];

      forAllSystems = nixpkgs.lib.genAttrs systems;
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = import nixpkgs { inherit system; };
        in
        {
          default = pkgs.mkShell {
            packages = with pkgs; [
              gcc
              cmake
              clang-tools
              gdb
              wild
	      pkgconf
	      libuv
	      uriparser
            ];
	    
	    hardeningDisable = [ "all" ];
            shellHook = ''
              cat <<EOF > .clangd
              # Generated automatically by Nix. Do not commit to git.
              CompileFlags:
		Compiler: g++
		CompilationDatabase: build/
                Add: 
                  - "--query-driver=${pkgs.gcc}/bin/g++,${pkgs.gcc}/bin/gcc"
		  - "-std=c++26"
              EOF
              echo "Nix: Generated .clangd with query-driver pointing to GCC."
          '';
        };
      });
    };
}
