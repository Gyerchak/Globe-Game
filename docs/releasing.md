# Building and publishing Globe

Develop on `rebuild-vulkan`. A push whose head message contains `[build]` runs all installers without releasing them. A version tag builds that exact revision and publishes it after all jobs succeed. Ordinary commits are not release jobs.

1. Update VERSION, install/release.md and the game guide. Use the same three-part version throughout.
2. Run `make -j5 all test` and `./Globe --validate --smoke` from the root. Review the staged diff and ensure no private player files are included.
3. Commit, push the branch, then push a lightweight tag named `v` followed by VERSION. Never move a published tag.
4. Check the Actions jobs for data, Linux, Windows, macOS, Android, iOS, container and publishing. The publish job verifies ten installers or packages plus two helpers and SHA256SUMS. Check the release is public and the tag still identifies the tested commit.

## Expected assets

- Windows Inno Setup EXE and Apple Silicon DMG
- Android test APK and unsigned IPA, both ARM64
- Linux x86-64 AppImage, portable tarball, Arch, RPM, DEB and compressed container image
- Linux install helper and container launcher
- SHA256SUMS covering the twelve preceding files

The workflow downloads dependencies on ephemeral runners. The optional Android signing secrets are ANDROID_KEYSTORE_B64, ANDROID_KEYSTORE_PASS, ANDROID_KEY_ALIAS and ANDROID_KEY_PASS. Without these, each build can have a different test signature. Do not store signing keys in this repository.

## Recover a failed publish

If compilation failed, fix the failure and rerun checks before publishing. If only publication failed, inspect the tag and completed job artifacts before retrying. Do not publish a release built from another revision. Use the checked-out tag's `install/linux/helper.sh` to regenerate the Linux helper after collecting the container and native packages. Regenerate the checksums in an otherwise empty release folder with `bash install/verify.sh VERSION_NUMBER FOLDER`. A draft must stay private until all 13 files are uploaded. Check the uploaded asset digests against the manifest before announcing the release.
