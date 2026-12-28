"""Fill a Globe.app built by CMake with Apple metadata and platform icons."""
import plistlib
import subprocess
import sys
from pathlib import Path


def icon(dest, side):
    subprocess.run(["sips", "-z", str(side), str(side), "install/icon.png",
                    "--out", str(dest)], check=True, stdout=subprocess.DEVNULL)


def populate(platform, version, minimum, app):
    info = dict(CFBundleName="Globe", CFBundleDisplayName="Globe",
                CFBundleExecutable="Globe", CFBundleIdentifier="io.github.gyerchak.globe",
                CFBundleInfoDictionaryVersion="6.0", CFBundlePackageType="APPL",
                CFBundleShortVersionString=version, CFBundleVersion=version)
    if platform == "ios":
        contents = app
        info.update(CFBundleSupportedPlatforms=["iPhoneOS"], MinimumOSVersion=minimum,
                    LSRequiresIPhoneOS=True, UIDeviceFamily=[1, 2],
                    NSLocalNetworkUsageDescription="Host a Globe match or connect to a nearby host.",
                    UIRequiredDeviceCapabilities=["arm64", "metal"],
                    UISupportedInterfaceOrientations=["UIInterfaceOrientationLandscapeLeft",
                                                      "UIInterfaceOrientationLandscapeRight"],
                    UIRequiresFullScreen=True, UIStatusBarHidden=True, UILaunchScreen={})
        for idiom, sizes in [("", [(60, 2), (60, 3)]), ("~ipad", [(76, 2), (83.5, 2)])]:
            names = []
            for side, scale in sizes:
                name = f"Icon{side}x{side}"
                icon(app / f"{name}@{scale}x.png", int(side * scale))
                if name not in names:
                    names.append(name)
            info["CFBundleIcons" + idiom] = {"CFBundlePrimaryIcon": {"CFBundleIconFiles": names}}
    else:
        contents = app / "Contents"
        info.update(CFBundleSupportedPlatforms=["MacOSX"], LSMinimumSystemVersion=minimum,
                    NSHighResolutionCapable=True, CFBundleIconFile="Globe.icns",
                    NSLocalNetworkUsageDescription="Host a Globe match or connect to a nearby host.")
        icons = app.parent.parent / "Globe.iconset"
        icons.mkdir(exist_ok=True)
        for side in [16, 32, 128, 256, 512]:
            icon(icons / f"icon_{side}x{side}.png", side)
            icon(icons / f"icon_{side}x{side}@2x.png", side * 2)
        subprocess.run(["iconutil", "-c", "icns", str(icons), "-o",
                        str(contents / "Resources/Globe.icns")], check=True)

    with (contents / "Info.plist").open("wb") as stream:
        plistlib.dump(info, stream)


if __name__ == "__main__":
    populate(*sys.argv[1:4], Path(sys.argv[4]))
