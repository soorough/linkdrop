# LinkDrop

Paste a link, grab the audio as WAV, and drag it straight onto a track in your DAW.

LinkDrop is a free, open-source audio plug-in (AU and VST3) and a small app for macOS
and Windows. It runs [yt-dlp](https://github.com/yt-dlp/yt-dlp) and
[ffmpeg](https://ffmpeg.org) for you in the background. As an effect it is a pure
passthrough: audio goes through untouched with zero added latency, so you can drop it
on any track and leave it there.

<p align="center"><img src="docs/screenshot.png" width="440" alt="LinkDrop"></p>

<p align="center"><a href="https://kalmai.co/linkdrop"><img src="https://img.shields.io/badge/Download_LinkDrop-kalmai.co%2Flinkdrop-ff2e88?style=for-the-badge&logo=apple&logoColor=white" alt="Download LinkDrop for Mac and Windows at kalmai.co/linkdrop" height="44"></a></p>

<p align="center"><b><a href="https://kalmai.co/linkdrop">Download for Mac &amp; Windows</a></b> · <a href="https://kalmai.co/linkdrop#install">Install guide</a> · <a href="docs/linkdrop-demo.mp4">Watch the demo</a></p>

> **Only grab audio you have the rights to use.** That means your own uploads, content
> under a licence that allows it (e.g. Creative Commons or public domain), or material
> you have permission for. Downloading copyrighted content without permission may break
> the law and the site's terms of service. You are responsible for what you download.

> **yt-dlp and ffmpeg are not included.** LinkDrop does not bundle, download or install
> them. You install them yourself (see below), and LinkDrop finds and runs them.

## Features

- Paste a link (the paste button works even in hosts that swallow Cmd/Ctrl+V), or drag
  one in from your browser, or drop a `.webloc` / `.url` file
- **GRAB** saves best-quality WAV to a folder you choose (default `~/Music/LinkDrop`);
  the button turns into **STOP** while a job runs, with live progress
- **Recent** list: drag any row out onto a track to import it. Each row shows the site,
  file size and age; click the arrow to reveal it, or right-click for more
- **Settings**: auto-detects yt-dlp and ffmpeg, or set their paths by hand;
  **Update yt-dlp** runs `yt-dlp -U`
- Compact, resizable window (440 x 320 by default)
- The destination folder and the recent list are saved with your project

## Plug-in or app?

| | Plug-in (AU / VST3) | LinkDrop app |
| --- | --- | --- |
| Lives in | An effect slot on any track | Its own window, next to your DAW |
| Works with | Hosts that load AU or VST3 | **Any** DAW that accepts dragged files |
| State saved in | Your project | `Application Support/LinkDrop` (`%APPDATA%\LinkDrop` on Windows) |
| Extras | | Pin button keeps it on top of the DAW |

The app has no audio engine and asks for no audio permissions. It's the easiest way to
use LinkDrop with FL Studio, Ableton Live, Bitwig, Pro Tools or anything else: grab, then
drag the row onto your arrangement.

## Install

### 1. Install yt-dlp and ffmpeg

**macOS** (with [Homebrew](https://brew.sh)):

```sh
brew install yt-dlp ffmpeg
```

Homebrew's yt-dlp also installs `deno`, which yt-dlp needs for some sites (YouTube in
particular).

**Windows** (with winget, built into Windows 10 and 11):

```powershell
winget install yt-dlp.yt-dlp Gyan.FFmpeg
```

Scoop (`scoop install yt-dlp ffmpeg`) and Chocolatey (`choco install yt-dlp ffmpeg`) work
too. LinkDrop looks on `PATH` and in the winget, Scoop and Chocolatey folders, so it
finds them even when the DAW was started before you installed them. For other ways to
install, see yt-dlp's [installation notes](https://github.com/yt-dlp/yt-dlp#installation).

### 2. Install LinkDrop

**[Download LinkDrop from kalmai.co/linkdrop](https://kalmai.co/linkdrop)**. The page picks the right files for your computer. The same zips are also attached to each [GitHub release](../../releases).

**macOS**

```sh
# Plug-ins
unzip LinkDrop-AU-macOS-universal.zip -d ~/Library/Audio/Plug-Ins/Components/
mkdir -p ~/Library/Audio/Plug-Ins/VST3
unzip LinkDrop-VST3-macOS-universal.zip -d ~/Library/Audio/Plug-Ins/VST3/

# App
unzip LinkDrop-App-macOS-universal.zip -d /Applications/
```

The builds are ad-hoc signed, not notarised, so macOS quarantines them when downloaded
from the internet. Clear the flag once:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/LinkDrop.component \
  ~/Library/Audio/Plug-Ins/VST3/LinkDrop.vst3 /Applications/LinkDrop.app
```

**Windows**

Unzip `LinkDrop-VST3-Windows-x64.zip` into `C:\Program Files\Common Files\VST3\`.
Unzip `LinkDrop-App-Windows-x64.zip` anywhere and run `LinkDrop.exe`. The builds are
unsigned, so SmartScreen may ask you to confirm the first time.

Then restart your DAW (or rescan plug-ins).

## Use

| Host | Where to find it |
| --- | --- |
| Logic Pro | Any track's **Audio FX** slot > **Audio Units** > **LinkDrop**. If it's missing: **Logic Pro > Settings > Plug-in Manager**, select it and **Reset & Rescan Selection**. |
| Ableton Live | **Browser > Plug-ins > Audio Units** or **VST3 > LinkDrop**, drop it on any track. If it's missing, turn on **Use Audio Units v2/v3** or **Use VST3 Plug-in System Folders** in **Settings > Plug-ins** and rescan. |
| FL Studio | Mixer insert > empty slot > **Select > More plugins** > **Find installed plugins** (once) > **LinkDrop**. Drag rows onto the **Playlist** to make an audio clip, or onto the Channel rack. |
| Reaper | **FX** on any track > search "LinkDrop" (AU or VST3). Use **Options > Preferences > Plug-ins > VST > Re-scan** if it's missing. |
| Anything else | Use the LinkDrop app. |

1. Paste a link (or drag one from your browser) into the box.
2. Click **GRAB** (or press Return). Progress shows below; **STOP** cancels.
3. When it finishes, the file appears at the top of **Recent**.
4. Drag the row onto your arrangement. In Logic and Ableton, dropping it below the last
   track creates a new track. The original stays in your LinkDrop folder; the host
   imports or copies it as usual.

If yt-dlp or ffmpeg can't be found, the status line says so and tells you how to install
it. Open **Settings** to see what was detected and to set paths manually. If grabs from a
site start failing, the site has probably changed: click **Settings > Update yt-dlp**.
yt-dlp installed by Homebrew, winget, Scoop or Chocolatey can't update itself, so
LinkDrop tells you the right upgrade command instead.

Tool paths are stored per computer in `LinkDrop.settings`
(`~/Library/Application Support/LinkDrop/` on macOS, `%APPDATA%\LinkDrop\` on Windows).
The destination folder, recent grabs and the current URL are stored in each project.

## Build from source

```sh
git clone --recursive https://github.com/soorough/linkdrop.git
cd linkdrop
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

macOS needs Xcode or the Command Line Tools, CMake 3.22+ and Ninja
(`brew install cmake ninja`; or drop `-G Ninja` to use Make, or use `-G Xcode`).
Windows needs Visual Studio 2022 with the C++ workload:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DLINKDROP_COPY_PLUGINS=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

JUCE is a git submodule pinned to 9.0.6; if you cloned without `--recursive`, run
`git submodule update --init --recursive`.

On macOS the build copies the AU and VST3 into `~/Library/Audio/Plug-Ins`; turn that off
with `-DLINKDROP_COPY_PLUGINS=OFF`. For a universal binary add
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Release builds are optimised for size
(about 3 MB per format on Apple Silicon); `-DLINKDROP_SMALL_BINARIES=OFF` uses `-O3`
instead. The `Standalone` target is the LinkDrop app.

## Testing

```sh
ctest --test-dir build --output-on-failure        # unit tests (no network)
auval -strict -v aufx Ldrp Lnkd                   # Apple's AU validator (macOS)
```

The unit tests cover URL validation, yt-dlp command construction, tool lookup, output
parsing, process spawning (arguments are passed verbatim, nothing goes through a
shell), plug-in state, dropped-link parsing and the background grabber (run against a
fake yt-dlp script, including cancel and teardown while busy). They run on macOS and
Windows in CI.

To also run one real grab with your installed tools, set `LINKDROP_INTEGRATION_URL` to a
link you have the rights to, e.g. a public-domain file:

```sh
LINKDROP_INTEGRATION_URL="https://upload.wikimedia.org/wikipedia/commons/c/c8/Example.ogg" \
  ./build/LinkDropTests_artefacts/Release/LinkDropTests
```

To re-render the README screenshots, configure with `-DLINKDROP_BUILD_TOOLS=ON` and run
`./build/LinkDropSnapshot_artefacts/Release/LinkDropSnapshot docs`. The demo video comes
from `./build/LinkDropDemoVideo_artefacts/Release/LinkDropDemoVideo docs/linkdrop-demo.mp4`:
it captures the real editor during a real grab of a CC0 loop, composites it over an
illustrated DAW and scores it with an original soundtrack synthesised in
`Tools/DemoSoundtrack.h`, so every cut lands on the beat.

Manual host checklist (Logic, Ableton, FL Studio, Reaper): the plug-in loads on mono and
stereo tracks; audio passes unchanged; the reported latency is 0; typing and the paste
button work in the URL box; a grab completes and shows progress; STOP cancels it; a
recent row drags onto the arrangement and imports; reveal works; destination and
recents survive save and reopen; closing the plug-in window during a grab doesn't stop
or crash it; removing the plug-in during a grab doesn't hang the host.

GitHub Actions (`.github/workflows/build.yml`) builds universal macOS binaries and
Windows x64 binaries, runs the unit tests on both, checks both macOS architectures, runs
`auval -strict` and uploads zips. Pushing a `v*` tag attaches them to a GitHub release.

## How it works

- **Audio:** `processBlock` leaves the buffer alone: the host's input is already in the
  output buffer. Any channel layout is accepted as long as input matches output. No
  allocations, locks or latency on the audio thread.
- **Grabbing:** one job at a time on a background thread. The URL must be `https://`
  with a real host name (no IP addresses, credentials or whitespace) before anything
  runs. yt-dlp is started with an argument array, never a shell (`posix_spawn` on macOS,
  `CreateProcess` on Windows), and the URL always comes last after `--` so it can't be
  read as an option:

  ```
  yt-dlp -x --audio-format wav --audio-quality 0 -o '<dest>/%(title)s.%(ext)s'
         --ffmpeg-location <ffmpeg> --no-playlist --newline --progress
         --progress-template '…' --print 'after_move:…' -- <url>
  ```

  Hosts launched from the Dock have a minimal `PATH`, so on macOS the child process gets
  the tool directories and Homebrew's `bin` added to its `PATH` (yt-dlp looks there for
  `deno`). yt-dlp runs in its own process group, so STOP also stops the `ffmpeg` it
  started.
- **App:** the Standalone target replaces JUCE's default wrapper with a single window and
  no audio device (`Source/App/LinkDropApp.cpp`).

## Roadmap

- BPM and key detection, written into the filename (e.g. `Title [92 BPM, A min].wav`)
- Output format choice (WAV, AIFF, FLAC, MP3)
- Signed and notarised macOS builds

## Licence

LinkDrop is free software under the **GNU Affero General Public License v3.0**
(AGPL-3.0). See [LICENSE](LICENSE).

It is built with [JUCE](https://juce.com). JUCE 8 and later are dual-licensed under the
JUCE licence and AGPLv3; LinkDrop uses JUCE under AGPLv3, so the whole project is AGPLv3.
If you distribute LinkDrop or a modified version, you must make the complete source
available under the same licence. A closed-source build would need a commercial JUCE
licence.

yt-dlp (Unlicense) and ffmpeg (LGPL/GPL) are separate programs that you install
yourself. LinkDrop runs them as external processes and does not include them.
