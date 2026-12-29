# The SSH server (os.toml [dropbear]), static: the Denon DSD-501's way in for a person and denon/tools/dev.py. By key
# (ed25519) or with the speaker's password (zd1-settings, password.rs), no forwarding. $out/bin/dropbear.
{
  stdenv,
  fetchurl,
  writeText,
  os,
}:
let
  d = os.dropbear;
  options = writeText "localoptions.h" ''
    #define DROPBEAR_SVR_PASSWORD_AUTH 1
    #define DROPBEAR_SVR_PUBKEY_AUTH 1
    #define DROPBEAR_SVR_LOCALTCPFWD 0
    #define DROPBEAR_SVR_REMOTETCPFWD 0
    #define DROPBEAR_SVR_LOCALSTREAMFWD 0
    #define DROPBEAR_SVR_AGENTFWD 0
    #define DROPBEAR_SVR_DROP_PRIVS 0
    #define DROPBEAR_RSA 0
    #define DROPBEAR_ECDSA 0
    #define DROPBEAR_ECDH 0
    #define DROPBEAR_DH_GROUP14_SHA256 0
    #define DROPBEAR_SNTRUP761 0
    #define DROPBEAR_SK_KEYS 0
    #define DROPBEAR_SFTPSERVER 0
    #define ED25519_PRIV_FILENAME "/data/zd1/ssh/host_ed25519"
  '';
in
stdenv.mkDerivation {
  pname = "dropbear";
  inherit (d) version;
  src = fetchurl { inherit (d) url sha256; };

  postPatch = "cp ${options} localoptions.h";
  configureFlags = [
    "--enable-static"
    "--disable-zlib"
    "--disable-lastlog"
    "--disable-utmp"
    "--disable-utmpx"
    "--disable-wtmp"
    "--disable-wtmpx"
  ];
  env.CFLAGS = "-Os";
  makeFlags = [ "PROGRAMS=dropbear" ];
  enableParallelBuilding = true;
  stripAllList = [ "bin" ]; # symbols too: the rootfs is RAM

  installPhase = ''
    runHook preInstall
    install -Dm755 dropbear $out/bin/dropbear
    runHook postInstall
  '';
}
