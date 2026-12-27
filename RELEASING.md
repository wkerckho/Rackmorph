# Releasing

A release is made by pushing a `v*` tag. [The Build workflow](.github/workflows/build.yml) then builds for Windows and macOS, tests the result, and creates a **draft** GitHub release with the archives. Nothing is public until you publish that draft.

Versions follow `MAJOR.MINOR.PATCH`. Raise MAJOR when saved projects may no longer load or sound the same, MINOR for new features and PATCH for fixes.

## 1. Check compatibility

Users' projects depend on these, so check them for every change since the last release:

* **Do not change** the plug-in code, the manufacturer code or the bundle id in `CMakeLists.txt`.
* **Do not rename or remove** host parameter ids (`Source/PluginProcessor.cpp`) or reorder existing choices.
* **Do not rename** slot parameter ids (`Source/Common.h`): they are the keys of the saved slots. A new slot parameter needs a default that leaves old projects sounding the same.

## 2. Prepare

1. Set the version in `CMakeLists.txt` (`project(RackMorph VERSION x.y.z ...)`). The workflow does not check that it matches the tag.
2. Update the manual and README for what changed, including [the screenshots](docs/manual/images/README.md).
3. If a dependency changed, update [THIRD_PARTY.md](THIRD_PARTY.md) and the licence files copied in the workflow's *Collect the plug-ins* step.
4. Run the tests:

   ```sh
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release --target RackMorph_VST3 RackMorph_Standalone RackMorphSelfTest RackMorphSnapshot
   ctest --test-dir build -C Release --output-on-failure
   ```

## 3. Commit and check the build

Commit, push to `main` and wait for the Build workflow to pass on **both** platforms. To try the archives before tagging, download them from the workflow run.

## 4. Tag

Replace `x.y.z` with the version from `CMakeLists.txt`:

```sh
git tag -a vx.y.z -m "RackMorph x.y.z"
git push origin vx.y.z
```

Push the tag by name; do not use `git push --tags` or `--all`.

## 5. Test the draft

Download both archives from the draft release and, on each platform you can:

* install as described in [the manual](docs/manual/02-installation-and-quick-start.md) (on macOS this includes clearing the quarantine flag);
* load the plug-in in a DAW, resize the window and play audio through it;
* draw a few nodes and check that the timeline follows the transport, also across a loop;
* save the project, reopen it and check that slots, nodes and markers are back;
* open a project saved with the previous release and check that it sounds the same;
* check that the archive holds `LICENSE`, `THIRD_PARTY.md` and the `licenses` folder.

## 6. Publish

1. Edit the generated release notes. Mention anything users must do, and any change in sound.
2. Attach the manual PDF: download it from a *User manual* workflow run, or build it with `./docs/build-manual.ps1`.
3. Publish the release.

## If something is wrong

**Before publishing**, delete the draft and the tag, fix the problem and tag again:

```sh
gh release delete vx.y.z --yes
git push origin :refs/tags/vx.y.z
git tag -d vx.y.z
```

**After publishing**, leave the tag in place (it is the source that belongs to the distributed binaries, which the AGPLv3 requires you to offer) and release a new PATCH version.
