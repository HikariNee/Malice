{
  description = "Rust development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

    rust-overlay.url = "github:oxalica/rust-overlay";
    rust-overlay.inputs.nixpkgs.follows = "nixpkgs";
  };

  outputs = { nixpkgs, rust-overlay, ... }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
        "x86_64-darwin"
        "aarch64-darwin"
      ];

      forAllSystems = nixpkgs.lib.genAttrs systems;
      overlays = [ (import rust-overlay) ];
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = import nixpkgs { inherit system overlays; };
	  toolchain = (pkgs.rust-bin.selectLatestNightlyWith (toolchain: toolchain.default.override {
		extensions = [ "rust-src" "rustc-codegen-cranelift-preview" "rust-analyzer" ]; 
	  }));
        in
        {
          default = pkgs.mkShell {
            packages = with pkgs; [
	      wild
	      toolchain
	      openssl
	      pkgconf
            ];
	    
	    hardeningDisable = [ "all" ];
        };
      });
    };
}
