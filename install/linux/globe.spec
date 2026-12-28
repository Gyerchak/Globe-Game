%global debug_package %{nil}
%global __os_install_post %{nil}
%global _build_id_links none
%global _binary_payload w3.zstdio

Name: globe
Version: %{game_version}
Release: 1
Summary: Globe strategy game and dedicated server
License: MIT
URL: https://github.com/Gyerchak/Globe-Game
ExclusiveArch: x86_64
AutoReqProv: no
Requires: glibc >= 2.39
Requires: vulkan-loader, libX11, libxkbcommon, libwayland-client

%description
Includes Globe, the multiplayer server and the world map for offline play.

%install
mkdir -p "%{buildroot}"
cp -a "%{_topdir}/payload/usr" "%{buildroot}/"

%files
%defattr(-,root,root,-)
/usr/bin/globe
/usr/bin/globe-server
/usr/lib/globe
/usr/share/applications/globe.desktop
/usr/share/icons/hicolor/*/apps/globe.png
/usr/share/doc/globe
