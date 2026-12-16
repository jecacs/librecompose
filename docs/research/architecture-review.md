# LibreCompose architecture review

16 December 2026 · R0 · Source and documentation review

> **Later scope update.** See [recording and production](studio-architecture.md) and [AI-first editing through MCP](ai-first-mcp.md) for the revised owner direction, executed experiments and outstanding checks. This document records the earlier notation-first proposal. See the [current handoff](../../LIBRECOMPOSE_START_EN.md) for implementation status and next steps.

**Recommendation — proceed with two small experiments and one integrated musical example.** Keep Rust in charge of the score and JUCE in a separate process. Evaluate alphaTab for rendering and import independently. Defer committing to the full 0.1 feature list as a single first delivery until a musician can write, hear, change and reopen a short arrangement.

At the start of R0, the [November brief](../archive/brief-2026-11-03.md) was the only project input. Its §1 records the owner's decisions. The proposals below refine §§4–17 and leave the original intact. No application, dependency lockfiles, build definitions, fixtures or runnable tests were present. Git could not identify a working tree. No prototype, package, plugin or device was run.

## What the product needs to prove

The owner chose LibreCompose, Linux and macOS, Rust, AGPLv3, JUCE, multi-instrument notation **and** tablature editing, Guitar Pro support, virtual instruments, effects and a mixer. Tauri, React, alphaTab, MusicXML, the archive format, the precise license identifier and the release sequence remain proposals.

[Guitar Pro 8 lacks official Linux support](https://support.guitar-pro.com/hc/en-us/articles/360000415029-GP8-Guitar-Pro-and-Linux-is-Guitar-Pro-compatible-with-Linux). However, MuseScore Studio documents [Linux VST3 since 4.6.0 and sound settings saved with the score](https://handbook.musescore.org/sound-and-playback/working-with-vst-and-vsti), [paired linked staves](https://handbook.musescore.org/idiomatic-notation/guitar/creating-a-tablature-staff) and [reader registration for GP5, GPX and GP](https://github.com/musescore/MuseScore/blob/v4.6.0/src/importexport/guitarpro/guitarpromodule.cpp#L50-L53). Registration says nothing about fidelity on a specific file.

**Product hypothesis.** A musician arranging a guitar part with piano and drums can move quickly between frets, written notes and the sound of their own plugins. Benchmark this against MuseScore with the same original eight bars, installed plugins and machine. Start once from blank and once from GP. Change a voicing, preserve a chosen string, add a piano answer, loop, change a preset, save and reopen. Record time to first correct playback, manual corrections, lost details and steps to recover the sound. No comparative usability result exists yet.

For the first integrated demo, use piano and guitar, two instances of one installed instrument, one effect and a native save. Include a second run from a small GP file. Keep percussion and transposition in the early component checks. The larger mixer, MIDI/WAV exports, recovery and both installed platforms remain release work. Whether a fresh install must sound without any plugins is an open product decision. Until then, show missing instruments explicitly and keep editing available.

## Score and editor

Use one command queue, one Rust document and independent projections for layout and playback. During playback a score edit initially stops transport, commits or fails atomically, then prepares a new plan. Keep selection and the insertion cursor in musical coordinates. Avoid converting the rendered score back into the document after an edit.

- Give every voice event a rational onset within its measure, a written duration and an effective rational length in quarter notes. Model rests explicitly. Leave gaps unoccupied. Shortening a note opens a gap. Reject an overlap or overflow without changing history. Add a chord tone explicitly at the same onset and duration. Independent rhythms use different voices.
- Keep written spelling plus the interval to sounding pitch. Preserve diatonic information where available. For fretted notes store the string, fret, tuning and capo. Require consistency with sounding pitch and ask for a choice if an edit invalidates fingering. A piano has two source staves sharing one instrument. Guitar notation and TAB share one source event.
- Commands carry an expected revision. Serialize rapid commands against acknowledged revisions. Index geometry by document revision **and** layout generation, since resize and zoom can change geometry without changing notes. Serialize renders or isolate generations, discard obsolete results and keep undo revisions monotonic.

### alphaTab 1.9.0 findings

| Source evidence | Consequence for LibreCompose |
|---|---|
| [Bounds lookup](https://www.alphatab.net/docs/features/interact/bounds-lookup) needs `core.includeNoteBounds` for individual notes. [BoundsLookup.ts](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/src/rendering/utils/BoundsLookup.ts#L316-L400) exposes both a first match and multiple rectangles for a beat. | Map a note to all relevant views. Hit-test both guitar views. For empty space, anchor an insertion grid to staff and bar geometry, with projection-only placeholders if necessary. Prove that the correct staff, voice, position and pitch/string can be chosen from blank. |
| [Mutation and render hints](https://www.alphatab.net/docs/features/extend/traversing-and-mutating-the-model) describe structural finalization and relayout from the affected system onward. | Establish a full-render reference first. Reuse earlier systems only with consistent object mappings. Compare early and late edits against a fresh render, including hit tests. |
| [MusicXML transpose](https://www.w3.org/2021/06/musicxml40/musicxml-reference/elements/transpose/) describes a written-to-sounding interval. The importer [reads chromatic and octave components](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/src/importer/MusicXmlImporter.ts#L1923-L1949) and [already applies them to pitched notes](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/src/importer/MusicXmlImporter.ts#L3137-L3147). [Pitch parsing](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/src/importer/MusicXmlImporter.ts#L4334-L4365) reduces alterations to integers. | Never treat the returned tone as unconditionally written. Verify C4 → B♭3 (MIDI 58) exactly once. Preserve source spelling and transposition from XML where reconstruction is ambiguous. Flag unsupported fractional alterations before normalization. |
| [MusicXML string 1](https://www.w3.org/2021/06/musicxml40/musicxml-reference/elements/string/) denotes the highest full-length string. The importer [reverses numbering and can ignore a fret without tuning](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/src/importer/MusicXmlImporter.ts#L3951-L3964). [Note.ts](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/src/model/Note.ts#L653-L711) includes capo in string pitch. | Choose one Rust convention, e.g. MusicXML numbering. Test strings 1 and 6, open strings, alternate fingering and capo. Report absent tuning before a fingering disappears. |

[Supported input formats](https://www.alphatab.net/docs/introduction) justify trying GP5, GP7/8 and MusicXML/MXL. The [MusicXML matrix](https://www.alphatab.net/docs/formats/musicxml) documents limitations. Keep [part-group merging](https://www.alphatab.net/docs/features/import-load/musicxml) off by default. Validate part identity and two-staff piano separately. Parse bounded inputs off the UI thread, cap decompressed bytes, entries and events, disable external XML retrieval and allow cancellation. Send a versioned import result with diagnostics to Rust. A worker alone does not bound memory.

Track each fixture through read, display, edit, play and export separately. Start every cell as untested. If XML information disappears before conversion, preflight the supported elements or change only that importer. If staff geometry or layout fails, compare [Verovio's SVG and element APIs](https://book.verovio.org/toolkit-reference/toolkit-methods.html) on the same fixtures, including TAB. [OpenVoicing's adapter](https://github.com/pjdoland/openvoicing/blob/main/packages/player/src/alphatab-adapter.ts#L72-L120) is a useful reference for padding voices across bars. Keep synthetic rests out of the saved score.

## Playback and JUCE 9.0.7

Retain a deterministic Rust compiler, a small Rust executor linked into the helper, and one JUCE device clock. A second device layer adds no capability to this experiment. [Browser MIDI notifications](https://www.alphatab.net/docs/features/play-sync/midi-event-stream) arrive after playback. Use the plan for timing. [vst3-host](https://docs.rs/vst3-host/latest/vst3_host/) describes current realtime limitations. A direct [VST3 SDK](https://github.com/steinbergmedia/vst3sdk) bridge would add lifecycle and GUI work. Revisit only if a required behavior fails through JUCE.

**Two constraints in the actual bridge.** [JUCE's MIDI conversion](https://github.com/juce-framework/JUCE/blob/9.0.7/modules/juce_audio_processors_headless/format_types/juce_VST3Common.h#L1256-L1325) forwards sample offsets, stops after 2,048 input messages per conversion and sets note-on/off IDs to −1. These are properties of this code path. Preserve occurrence IDs in Rust, but do not assume they reach a plugin. Test two piano voices holding C4 with staggered releases. For a single-channel profile, merge strictly overlapping equal keys into one held key with a diagnostic about lost attacks. Keep adjacent reattacks distinct, with off before on. Test separate channels only on a compatible profile. Preflight dense blocks including controller restoration and stop events. Reject or safely split before truncation can lose a note-off.

**Three clocks.** Map written position to repeat occurrence to sample position. Split processing at tempo, loop and seek boundaries. Send local offsets in half-open blocks and supply the matching playhead context. At 48 kHz and 120 quarter notes/min, the next quarter starts at frame 24,000, offset 192 in the 256-frame block starting at 23,808. Verify identical absolute frames with different block sizes. Track monotonic device frames separately. Derive the audible cursor from the recent occurrence history after graph and output delay, including across jumps. Reset sustained notes and restore controllers on seek. Define and test retriggering for held notes.

**Ownership and lifecycle.** The [JUCE VST3 implementation](https://github.com/juce-framework/JUCE/blob/9.0.7/modules/juce_audio_processors_headless/format_types/juce_VST3PluginFormatImpl.h#L2211-L2438) asserts message-thread initialization and preparation. Its [state calls](https://github.com/juce-framework/JUCE/blob/9.0.7/modules/juce_audio_processors_headless/format_types/juce_VST3PluginFormatImpl.h#L2827-L2865) also assert the message thread. Follow this wrapper even where [Steinberg allows more flexibility](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html).

1. An IPC reader validates sizes and revisions and posts lifecycle work to the JUCE message thread. That thread owns plugins, windows and state. No synchronous wait for WebView or pipe replies there.
2. Start with stopped transport for graph changes. Quiesce processing and acknowledge that the callback no longer touches the old graph. Publish only a compatible graph/plan pair. Retire resources on the owning thread. JUCE uses an internal spin lock in processing, so avoid concurrent preparation and never claim the whole plugin path is lock-free.
3. Pass immutable buffers and bounded event spans across a narrow C ABI. No exceptions or panics cross it. Preallocate application callback storage. Drop stale meters under pressure. On critical overflow, enter a defined safe stop. Never allocate, wait for IPC or serialize in application callback code.
4. Use one delay compensation stage for linear chains. Delay each chain by maximum reported latency minus its own delay. Check with simultaneous impulses and a known 512-frame delay. Recalculate while stopped on latency changes.
5. For initial WAV export use exclusive access to the worker. Capture state, stop live processing, release resources, switch mode and prepare again. JUCE can skip preparation for an already active instance at the same rate and block size. Trim common delay, bound tails, write a temporary file and restore live mode and state on success or cancellation. Test failure and cancellation before promising reliable export.

## Process, recovery and delivery

- Have Rust supervise one helper per project plus a short-lived scan mode per candidate. JUCE's [AudioPluginHost](https://github.com/juce-framework/JUCE/blob/9.0.7/extras/AudioPluginHost/Source/HostStartup.cpp#L140-L156) demonstrates scan subprocess startup. Set explicit deadlines, handle EOF and invalidate old session IDs on restart. A helper contains crashes but runs with user permissions.
- [Tauri sidecars](https://v2.tauri.app/develop/sidecar/) require target-specific binaries. If using the shell plugin with length-prefixed frames, enable [raw output](https://github.com/tauri-apps/plugins-workspace/blob/shell-v2.6.0/plugins/shell/src/process/mod.rs#L597-L607), reassemble partial reads, cap lengths and keep logs off the protocol stream. Test third-party stdout noise. Prefer a dedicated local channel if plugin output can corrupt frames. Keep arbitrary process execution out of WebView permissions.
- Save an immutable document/mixer snapshot with acknowledged plugin blobs keyed by instance, graph and audio revision. Capture fresh state on explicit save. Reject stale replies. Keep missing plugin blobs intact. On timeout, autosave the document with the last acknowledged sound revision clearly labeled. Test interrupted atomic replacement and reopening after a worker crash. Never overwrite an unknown major format.
- Linux x86_64 — test a packaged helper early. The [Linux editor path](https://github.com/juce-framework/JUCE/blob/9.0.7/modules/juce_audio_processors/format_types/juce_VST3PluginFormat.cpp#L573-L581) uses XEmbed. Check focus, scaling, reopen and shutdown on X11 and under XWayland. Log actual audio backend and driver. Build both binaries on a compatible [AppImage baseline](https://v2.tauri.app/distribute/appimage/).
- Apple Silicon — build the arm64 helper and Tauri app, bundle the target-suffixed helper, sign nested executables, verify [library validation requirements](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.security.cs.disable-library-validation) separately for scanner and host, [sign and notarize](https://v2.tauri.app/distribute/sign/macos/), install on a clean Mac and repeat the same tests. Runtime **not run** on either platform.
- [JUCE modules](https://github.com/juce-framework/JUCE/blob/9.0.7/LICENSE.md) offer AGPLv3, [alphaTab](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/package.json) lists MPL-2.0 and the linked SDK lists MIT. Inventory fonts, fixtures and notices separately. Use user-installed plugins. This inventory does not establish redistribution rights for plugins or samples.

## First checks and decisions

All rows are proposed and unrun. Use original or appropriately licensed fixtures and record source, version and expected semantics.

| Order | Experiment | Pass condition or response to failure |
|---|---|---|
| 1A | Empty piano and linked guitar staff in a Tauri WebView | Insert note, rest and chord, edit fret and pitch from opposite views, undo, redo, resize and click again. One attack per guitar note. If insertion or mapping remains unreliable, evaluate another renderer before building the full editor. |
| 1B | JUCE helper with [Surge XT](https://surge-synth-team.org/surge-xt/downloads/) and one effect, in parallel with 1A | Hear eight notes, repeat stop/start, open and close editor, change preset and restore it in a fresh instance. Check offsets, overlap and overflow with a deterministic processor and the actual bridge. If failure is plugin-specific, narrow the tested profile. |
| 1C | GP5, GP7, GP8, MusicXML and MXL miniature imports | Compare against explicit expected events. Cover spelling, two piano voices, linked guitar, snare, B♭ clarinet, pickup, triplet, tie and repeat across the corpus. Every loss of a required property fails that import case. |
| 2 | Integrated eight-bar scenario above | Reopened score and plugin state match. A note edit changes the next playback. Missing plugin and forced helper exit preserve the score. Compare the same workflow in MuseScore. |
| 3 | Performance and release gates | Measure input-to-paint p50/p95 on short and 256-bar scores, separating projection, layout and paint. Investigate ordinary edits above the brief's 100 ms p95 target. Test 44.1/48 kHz, multiple buffer sizes, 30 minutes under UI load, no xruns or stuck notes. Repeat installed tests on both OSes. |

## Local evidence and limits

CachyOS x86_64, Wayland session with DISPLAY set. Rust/Cargo 1.100.1, Node 26.15.0, npm 12.2.3, Clang 23.1.7 and GCC 16.2.1 were visible. GTK 3, ALSA, JACK and X11 were discoverable by pkg-config. CMake and pnpm were absent from PATH. [JUCE specifies CMake 3.22 minimum](https://github.com/juce-framework/JUCE/blob/9.0.7/CMakeLists.txt#L33-L37). [Tauri's WebKitGTK 4.1 prerequisite](https://v2.tauri.app/start/prerequisites/) was missing. The checked VST3 directories showed TONE3000 only. No plugin was loaded. The npm registry lookup failed at DNS resolution. Upstream code was read via GitHub. Versions above identify reviewed source snapshots, pending successful builds and lockfiles.

Representative inspection commands run from the project directory

```sh
ls -la
git status --short --branch
git rev-parse --show-toplevel
uname -sm
cat /etc/os-release | head -5
pacman -Q cmake pnpm webkit2gtk-4.1 surge-xt
for dep in webkit2gtk-4.1 gtk+-3.0 alsa jack x11; do pkg-config --modversion "$dep"; done
find ~/.vst3 /usr/lib/vst3 /usr/local/lib/vst3 /opt/vst3 -mindepth 1 -iname '*.vst3' -prune
npm view @coderline/alphatab version --fetch-retries=0 --fetch-timeout=5000
```
