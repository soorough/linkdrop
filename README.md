# LinkDrop

Paste a link, grab the audio as WAV, and drag it straight onto a track in your DAW.

LinkDrop is a free, open-source audio plug-in (AU and VST3, macOS) that runs
[yt-dlp](https://github.com/yt-dlp/yt-dlp) and [ffmpeg](https://ffmpeg.org) for you in
the background. As an effect it is a pure passthrough: audio goes through untouched with
zero added latency, so you can drop it on any track and leave it there.

![LinkDrop](docs/screenshot.png)

> **Only grab audio you have the rights to use.** That means your own uploads, content
> under a licence that allows it (e.g. Creative Commons or public domain), or material
> you have permission for. Downloading copyrighted content without permission may break
> the law and the site's terms of service. You are responsible for what you download.

> **yt-dlp and ffmpeg are not included.** LinkDrop does not bundle, download or install
> them. You install them yourself (see below), and LinkDrop finds and runs them.

## Features

- URL box that also accepts a link dragged from a browser (or a `.webloc` / `.url` file)
- **Grab audio** button with a progress bar, a status/error line and Cancel
- Saves best-quality WAV to a folder you choose (default `~/Music/LinkDrop`)
- **Recent grabs** list: drag any row out of the plug-in onto a track to import it;
  **Reveal in Finder**, double-click, or right-click for more options
- **Settings**: auto-detects yt-dlp and ffmpeg on `PATH`, `/opt/homebrew/bin` and
  `/usr/local/bin`, or set their paths by hand; **Update yt-dlp** runs `yt-dlp -U`
- The destination folder and the recent list are saved with your project

## Requirements

- macOS 11 or later (Apple Silicon or Intel; builds are universal)
- [Homebrew](https://brew.sh), or another way to install yt-dlp and ffmpeg
- A host that loads AU or VST3 effects (tested targets: Logic Pro, Ableton Live, Reaper)

## Install

### 1. Install yt-dlp and ffmpeg

```sh
brew install yt-dlp ffmpeg
```

Homebrew's yt-dlp also installs `deno`, which yt-dlp needs for some sites (YouTube in
particular). If you installed yt-dlp another way, see its
[installation notes](https://github.com/yt-dlp/yt-dlp#installation) for its own
dependencies.

### 2. Install the plug-in

Download the zips from the latest [release](../../releases) (or the **Actions** tab), then:

```sh
# Audio Unit (Logic, GarageBand, Ableton, Reaper)
unzip LinkDrop-AU-macOS-universal.zip -d ~/Library/Audio/Plug-Ins/Components/

# VST3 (Ableton, Reaper, most other hosts)
mkdir -p ~/Library/Audio/Plug-Ins/VST3
unzip LinkDrop-VST3-macOS-universal.zip -d ~/Library/Audio/Plug-Ins/VST3/
```

The builds are ad-hoc signed, not notarised, so macOS quarantines them when downloaded
from the internet. Clear the flag once:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/LinkDrop.component
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/LinkDrop.vst3
```

Then restart your DAW (or rescan plug-ins).

## Use

| Host | Where to find it |
| --- | --- |
| Logic Pro | Any track's **Audio FX** slot > **Audio Units** > **LinkDrop** > **LinkDrop**. If it doesn't appear, open **Logic Pro > Settings > Plug-in Manager** and click **Reset & Rescan Selection**. |
| Ableton Live | **Browser > Plug-ins > Audio Units / VST3 > LinkDrop**, drop it on any track. Turn on **Use Audio Units v2** / **Use VST3 Plug-in System Folders** in **Settings > Plug-ins** if needed. |
| Reaper | **FX** on any track > search "LinkDrop" (AU or VST3). Use **Options > Preferences > Plug-ins > VST > Re-scan** if it's missing. |

1. Paste a link (or drag one from your browser) into the box.
2. Click **Grab audio** (or press Return). Progress shows below; **Cancel** stops it.
3. When it finishes, the file appears at the top of **Recent grabs**.
4. Drag the row onto your arrangement / tracks area. The original stays in your
   LinkDrop folder; the host imports or copies it as usual.

If yt-dlp or ffmpeg can't be found, the status line says so. Open **Settings** to see
what was detected and to set paths manually. If grabs from a site start failing, the
site has probably changed: click **Settings > Update yt-dlp**. A Homebrew install can't
update itself, so run `brew upgrade yt-dlp` instead (LinkDrop tells you when this is
the case).

Tool paths are stored per computer in
`~/Library/Application Support/LinkDrop/LinkDrop.settings`. The destination folder,
recent grabs and the current URL are stored in each project.

## Build from source

```sh
git clone --recursive https://github.com/<you>/linkdrop.git
cd linkdrop
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Requirements: Xcode or the Command Line Tools, CMake 3.22+, and Ninja (`brew install cmake ninja`;
or drop `-G Ninja` to use Make, or use `-G Xcode`). JUCE is a git submodule pinned to 9.0.6;
if you cloned without `--recursive`, run `git submodule update --init --recursive`.

The build copies the AU and VST3 into `~/Library/Audio/Plug-Ins` automatically. Turn
that off with `-DLINKDROP_COPY_PLUGINS=OFF`. For a universal binary add
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. A standalone app is also built, which is
handy for UI work.

## Testing

```sh
ctest --test-dir build --output-on-failure        # unit tests (no network)
auval -strict -v aufx Ldrp Lnkd                   # Apple's AU validator
```

The unit tests cover URL validation, yt-dlp command construction, tool lookup, output
parsing, process spawning (arguments are passed verbatim, nothing goes through a
shell), plug-in state, dropped-link parsing and the background grabber (run against a
fake yt-dlp script, including cancel and teardown while busy).

To also run one real grab with your installed tools, set `LINKDROP_INTEGRATION_URL` to a
link you have the rights to, e.g. a public-domain file:

```sh
LINKDROP_INTEGRATION_URL="https://upload.wikimedia.org/wikipedia/commons/c/c8/Example.ogg" \
  ./build/LinkDropTests_artefacts/Release/LinkDropTests
```

Manual host checklist (Logic, Ableton, Reaper): the plug-in loads on mono and stereo
tracks; audio passes unchanged with the plug-in active; the reported latency is 0;
typing in the URL box works; a grab completes and shows progress; Cancel stops it; a
recent row drags onto the track area and imports; Reveal in Finder works; destination
and recents survive save and reopen; closing the plug-in window during a grab doesn't
stop or crash it; removing the plug-in during a grab doesn't hang the host.

GitHub Actions (`.github/workflows/build.yml`) builds universal binaries on macOS, runs
the unit tests, checks both architectures, runs `auval -strict`, and uploads zips.
Pushing a `v*` tag attaches them to a GitHub release.

## How it works

- **Audio:** `processBlock` leaves the buffer alone: the host's input is already in the
  output buffer. Any channel layout is accepted as long as input matches output. No
  allocations, locks or latency on the audio thread.
- **Grabbing:** one job at a time on a background thread. The URL must be `https://`
  with a real host name (no IP addresses, credentials or whitespace) before anything
  runs. yt-dlp is started with `posix_spawn` and an argument array, never a shell, and
  the URL always comes last after `--` so it can't be read as an option:

  ```
  yt-dlp -x --audio-format wav --audio-quality 0 -o '<dest>/%(title)s.%(ext)s'
         --ffmpeg-location <ffmpeg> --no-playlist --newline --progress
         --progress-template '…' --print 'after_move:…' -- <url>
  ```

  Hosts launched from the Dock have a minimal `PATH`, so the child process gets the
  tool directories and Homebrew's `bin` added to its `PATH` (yt-dlp looks there for
  `deno`). yt-dlp runs in its own process group, so Cancel also stops the `ffmpeg` it
  started.

## Roadmap (phase 2)

- BPM and key detection, written into the filename (e.g. `Title [92 BPM, A min].wav`)
- Output format choice (WAV, AIFF, FLAC, MP3)
- Windows build

## Licence

LinkDrop is free software under the **GNU Affero General Public License v3.0**
(AGPL-3.0). See [LICENSE](LICENSE).

It is built with [JUCE](https://juce.com). JUCE 8 is dual-licensed under the JUCE licence
and AGPLv3; LinkDrop uses it under AGPLv3, so the whole plug-in is AGPLv3. If you
distribute LinkDrop or a modified version, you must make the complete source available
under the same licence. A closed-source build would need a commercial JUCE licence.

yt-dlp (Unlicense) and ffmpeg (LGPL/GPL) are separate programs that you install
yourself. LinkDrop runs them as external processes and does not include them.
