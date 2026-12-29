# Release automation

Use **Actions → Pronto installers → Run workflow** on main for a rehearsal. This produces two downloadable artifacts without creating a tag or a release. Artifacts expire after 14 days.

## Version tags

1. Set the numeric project version in CMakeLists.txt and update CHANGELOG.md.
2. Merge the changes into main and check the manual build.
3. Create and push a new tag such as `v1.0.0` on that commit. Push one tag at a time.

The workflow checks that the tagged commit is reachable from main and that the tag matches the CMake version exactly. It ignores updates and deletions. A tag on an older commit already in main is valid. Only use trusted commits and restrict creation of version tags to maintainers.

The macOS and Windows jobs run in parallel. Both build Release, run CTest and check VST3 with pluginval at strictness 10. macOS also runs auval and verifies both architectures before packaging. The draft job runs only after both jobs succeed on a new version tag. It attaches both installers and SHA256SUMS.txt. Only this job needs repository write access.

The draft uses the matching level-two version heading in CHANGELOG.md. Review the notes and test both installers before publishing manually. The workflow does not sign installers or notarize macOS packages. Operating systems may warn or block installation. No signing credentials are required for these builds.

## Local builds

From the repository root run `bash scripts/build.sh` with Xcode on macOS or Git Bash and Visual Studio 2022 with the C++ workload on Windows. The script accepts additional CMake arguments, builds in build/release and leaves installed plug-ins untouched.

For version 1.0.0, run the matching command below after building. Substitute the current CMake version for later builds.

- macOS with Xcode tools — `bash scripts/package-mac.sh 1.0.0`
- Windows with Inno Setup 6 on PATH — `ISCC.exe /DVersion=1.0.0 scripts/windows.iss`

Find the packages in dist. The universal macOS package targets macOS 12 or later and installs AU and VST3 in the system Library. The Windows x64 installer places VST3 in the system Common Files directory. The local commands do not run the external validators.
