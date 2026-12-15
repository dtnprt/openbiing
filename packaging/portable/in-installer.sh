# runs inside ubuntu:24.04: makensis builds the Windows installer from the windows package and the import tools
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq && apt-get install -y -qq --no-install-recommends nsis >/dev/null
W=/src/extracted/portable
makensis -V2 -INPUTCHARSET UTF8 -DVERSION="$VERSION" -DSTAGE=$W/stage/Biing-windows-x86_64 -DTOOLS=$W/installer/import \
    -DOUTFILE=$W/installer/setup.exe /src/packaging/portable/windows-installer/installer.nsi
