# Plugin Starter

The starting point for a new Peculiar Instruments plugin: a JUCE plugin (AU, VST3, CLAP,
Standalone) that passes audio through with one parameter, Output Gain. It has a WebView UI
with one knob, MIDI learn, and a default MIDI CC map that is checked at build time. It was
cut from Time Looper 1.0.0 and is built on the [Pamplejuce](https://github.com/sudara/pamplejuce)
template.

The plugin-specific code (parameters, DSP, controls, default MIDI map) lives in one capsule,
`source/capsules/example/`; everything else is the framework. What the code does:
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). How we work:
[CONTRIBUTING.md](CONTRIBUTING.md). Instructions for coding agents: [CLAUDE.md](CLAUDE.md).

## Start a new plugin from this branch

1. Make the new repo from this branch:

   ```bash
   git clone --branch starter/vanilla --single-branch https://github.com/peculiar-instruments/time-looper.git my-plugin
   cd my-plugin
   git checkout -b main
   git remote set-url origin git@github.com:peculiar-instruments/my-plugin.git
   git submodule update --init --recursive
   ```

2. Rename it (the table below). Everything else reads these values: the scripts read
   `CMakeLists.txt` through `scripts/identity.sh`, CI reads them from the CMake build, and
   auval reads the codes from the built AU.
3. Set `VERSION`, start `CHANGELOG.md`, and write `docs/SPEC.md`.
4. Make the plugin's capsule: copy `source/capsules/example/` to `source/capsules/<name>/`,
   point the alias in `source/capsules/Capsule.h` and `CAPSULE_DIR` in `CMakeLists.txt` at it,
   and replace `outputGain` with your own parameters in its `Parameters.h`. Give every
   parameter an entry in the capsule's `midi-map.json`: the build stops if one is missing or extra.
5. Build, test and validate (below).

### What to rename

| Identifier | Starter value | File | Line or key |
|---|---|---|---|
| Product name (shown in DAWs, bundle and package names, UI heading) | `Plugin Starter` | `CMakeLists.txt` | line 24, `set(PRODUCT_NAME ...)` |
| Bundle ID (also the CLAP id) | `com.peculiarinstruments.pluginstarter` | `CMakeLists.txt` | line 27, `set(BUNDLE_ID ...)` |
| Plugin code (4 characters, unique within Pcul) | `Pstr` | `CMakeLists.txt` | line 31, `set(PLUGIN_CODE ...)` |
| Manufacturer code | `Pcul` (keep) | `CMakeLists.txt` | line 30, `set(PLUGIN_MANUFACTURER_CODE ...)` |
| Company | `Peculiar Instruments` (keep) | `CMakeLists.txt` | line 25, `set(COMPANY_NAME ...)` |
| AU type | `aumf` (keep while the plugin uses MIDI learn: an `aufx` effect gets no MIDI) | `CMakeLists.txt` | line 89, `AU_MAIN_TYPE` |
| Capsule folder | `source/capsules/example` | `CMakeLists.txt` | line 35, `set(CAPSULE_DIR ...)` |
| Capsule namespace (same capsule as `CAPSULE_DIR`) | `example` | `source/capsules/Capsule.h` | line 17, `namespace capsule = ...` |
| Release repo (for `install-mac.sh`) | `OWNER/REPO` placeholder | `scripts/install-mac.sh` | line 16, `RELEASE_REPO` |
| CI repo (for `install-ci-build.sh`) | `OWNER/REPO` placeholder | `scripts/install-ci-build.sh` | line 22, `REPO` |
| Agent App repo | `OWNER/REPO` placeholder | `scripts/agent-token.sh` | line 7, `REPO` |
| MIDI map's plugin name (a label; the build does not read it) | `Plugin Starter` | `<capsule>/midi-map.json` | key `plugin` |

Not renamed:

- `PROJECT_NAME` stays `Pamplejuce` (`CMakeLists.txt` line 22). It is the internal CMake target
  name, seen only in build output (`Builds/Pamplejuce_artefacts`, target `Pamplejuce_VST3`), never
  in a host. The scripts and CI use those paths.
- The state's root tag, `PluginState` (`source/PluginProcessor.cpp`). Each host keeps every
  plugin's state apart, so it can stay as it is. Never change it once a plugin is released.
- The Linux build container, `peculiar-juce-build`, and its compiler cache are shared by every
  plugin.

## Build, test, validate

macOS:

```bash
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds --config Release
ctest --test-dir Builds --output-on-failure
pluginval --strictness-level 10 --validate "Builds/Pamplejuce_artefacts/Release/VST3/Plugin Starter.vst3"
scripts/build-local.sh
auval -strict -v aumf Pstr Pcul
```

`scripts/build-local.sh` builds the AU and VST3, installs them in `~/Library/Audio/Plug-Ins` and
runs `auval -strict` with the codes from the built AU. The last line runs auval by hand.
pluginval comes from [Tracktion's releases](https://github.com/Tracktion/pluginval/releases).

Linux (the build container, [docs/LINUX.md](docs/LINUX.md)):

```bash
scripts/quick-vst3.sh "[midi]"
scripts/run-in-container.sh ./build-linux/Tests
scripts/release.sh
```

CI (`.github/workflows/build_and_test.yml`) builds on macOS, runs the tests, pluginval and auval
for pull requests and pushes to `main`, and attaches the zips to a GitHub release for a `v*` tag.
