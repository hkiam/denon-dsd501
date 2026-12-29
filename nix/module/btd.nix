# btd (module/bt): Bluetooth's side of denon-bt, on BTstack (os.toml [bluetooth]), static. $out/bin/btd.
{
  stdenv,
  fetchgit,
  src,
  os,
}:
stdenv.mkDerivation {
  name = "btd";
  src = src [
    "module/bt"
    "module/bthci"
  ];
  makeFlags = [
    "-f"
    "module/bt/Makefile"
    "BTSTACK=${fetchgit { inherit (os.bluetooth.btstack) url rev hash; }}"
    "OUT=out"
    "LDFLAGS=-static"
  ];
  enableParallelBuilding = true;
  stripAllList = [ "bin" ]; # symbols too: the rootfs is RAM
  installPhase = ''
    runHook preInstall
    install -Dm755 out/btd $out/bin/btd
    runHook postInstall
  '';
}
