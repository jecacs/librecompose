# Development plan

The [current handoff](../LIBRECOMPOSE_START_EN.md) summarizes the scope and [prototype decisions](adr/0001-project-and-engine.md). The common Rust build is ready. M0 and M1 are pending. The [existing experiments](research/probes/README.md) are evidence about specific libraries.

## M0 — One passage, two proposals, one undo

### Implementation order

**Next step — M0.1.** Work in `crates/project-core` with in-memory tests. Each row extends the same example. The proposal tests exercise domain commands directly, so the first five steps can run without an MCP server, UI, device or plugin.

| Step | Scope | Acceptance check |
|---|---|---|
| M0.1 | Minimal project and score | Build one 4/4 guitar measure with stable identities down to the note. Place `g1` at onset zero using `BeatPosition`. Check its written pitch, sounding pitch and fingering together. |
| M0.2 | Linked notation and TAB | Derive both views from `g1`. An unambiguous fret change updates pitch once. Cover tuning, capo and transposition. Reject inconsistent fingering. |
| M0.3 | Commands and history | Insert a note into a blank measure, change its fret, undo and redo. Revisions increase monotonically. An invalid batch changes neither document nor history. |
| M0.4 | Agent proposals | Exercise the same edit manually and through proposals A and B on equivalent projects. Compare musical results. Test approval, duplicate delivery, conflicting retries, stale edits and one-step undo. |
| M0.5 | Tempo and media anchors | Integrate both tempo segments exactly. Moving a beat-anchored clip leaves the time-anchored take and original sample data intact. |

### Shared musical example

Use the following original example for LibreCompose under the project license. It defines test expectations, without fixing a serialization format. Bar numbers start at one. Onsets within a bar count quarter notes from zero.

| Input | Expected result |
|---|---|
| Eight bars of 4/4 at 48 kHz. Start at 120 QPM and switch to 96 at bar 5. | Bar 5 starts at frame 384,000. Bar 6 starts at 504,000. The exclusive end is 864,000. Integrate both segments before rounding. |
| Standard guitar, strings 1–6 tuned to sounding MIDI 64, 59, 55, 50, 45, 40. Capo 0. Bar 1 onset 0, duration 1, string 1 fret 0, note ID `g1`. | Written E5, sounding E4, MIDI 64. One note appears in both notation and TAB and produces one attack. |
| From the same base revision, propose A changing `g1` to fret 2 and B changing it to fret 3. | A gives written F♯5, sounding MIDI 66. B gives G5, MIDI 67. Neither preview mutates the base. Both preserve the string and ID. |
| Accept A, retry A after a lost reply, attempt B, then undo A. | Exactly one commit for A. The identical retry returns its transaction ID. B is stale. Undo restores E5 and fret 0 with a newer revision. A reused operation ID with changed arguments fails. |
| Insert a rest at onset 1 and a chord at onset 2 on different strings. Try a batch with a valid edit followed by a duplicate string or measure overflow. | Independent notes have distinct IDs. The failing batch leaves the score, revision and history unchanged. Gaps remain unoccupied. |
| Bar 2, piano answers with C4 and E4 together above C3 on the lower staff. Bar 5, place a synthetic dry take at 8 seconds and a beat-anchored clip at the downbeat. | Two piano staves share one instrument. Change the initial tempo to 96. The take stays at frame 384,000 and the clip moves to 480,000. Neither source changes speed or bytes. |

First complete the single-note case, validation and history, then extend to the other rows. Add a separate spelling test for C♯ and D♭, a B♭ clarinet written C4 sounding at MIDI 58, a percussion sound independent of MIDI mapping, a pickup, triplets, a tied note and a repeat with distinct performance occurrences. The current [time primitive](../crates/project-core/src/lib.rs) handles nonnegative positions at one constant integer tempo. It does not compute this two-tempo arrangement yet.

## Independent experiments

Use small fixtures before connecting the adapters. Keep each experiment in its own area when introduced. Lock actual dependencies after a successful build, including the frontend lockfile, native source revision and build settings. Check the same project revision at every integration boundary.

| Work area | Prerequisite | Evidence needed before integration |
|---|---|---|
| Notation and import in `packages/notation-adapter` and `apps/desktop` | M0 IDs and projections for interactive tests. Import checks can start independently. | Enter music from blank, edit from either view, resize, zoom, hit-test and undo. Reject stale layout results. Measure p50/p95 input to paint on 8 and 256 bars. Check GP5, GP7, GP8, MusicXML and MXL separately for read, display, edit, playback and export. Report losses before accepting import. |
| Native host in `native/audio-host` | Synthetic plan first, then Rust event spans | Play eight notes through a user-installed Surge XT VST3 and one effect. Check offsets, overlap, overflow, stop, native editor reopen, preset and fresh-instance state restore. Compare JUCE and a derived Tracktion session against the same tempo, media and restart tests. Record a decision before implementing two sets of DAW features. |
| Recorder in the native experiment | Synthetic inputs and an expendable directory first | Verify two dry channels, then six distinct channels, absolute frame placement, bounded backlog, disk errors, worker loss, recovery and files crossing 4 GiB. Never conceal a gap. A destructive fault test uses generated material only. |
| MCP bridge in `apps/librecompose-mcp` | M0 commands and project grants. Audio tests require a renderer. | Read a scoped passage, propose A/B, reject a stale or unapproved edit, reconnect and retry. Test revocation, project close, denied mix access and busy rendering during capture. Check 2025-11-25 initialization separately from 2026-07-28 discovery and metadata. Verify actual audio forwarding and a measurement-only fallback with different clients. |
| Project storage in `crates/project-io` | M0 snapshot and media identities | Save and reopen the same semantics, take digest and acknowledged plugin state. Test interrupted replace, incompatible major version, missing plugins and stale state replies. Restore the last acknowledged sound after a worker crash. |

## M1 — Integrated studio test

1. Create the passage manually, then repeat from a licensed GP fixture. Assign guitar and piano instruments and an insert effect. Record a dry take during playback. Use a generated recording for automated tests.
2. Select part of the take, audition both proposals with the existing mix, accept one, undo, save and reopen. Compare the musical events and source digest. Verify editing still works with AI disconnected.
3. Mix with gain, pan, mute, solo and a stereo master. Export aligned stems and a stereo WAV with a finite tail policy. Null-test deterministic unity paths, check channel counts, initial compensation, clipping, true peak and loudness against the [production test plan](research/studio-architecture.md#first-integrated-milestone). Validate the mastering chain on reference material before making quality claims.
4. Force a scanner timeout, then a worker failure on expendable data. Preserve the document and recoverable media. Distinguish recovering a partial take from continuing capture through a plugin crash.

## Setup and evidence

Run `./scripts/doctor.sh` to inspect available tools and compare optional research HEADs. It checks versions and presence, without certifying a build or a clean checkout. Run `./scripts/check.sh` for the common development check. With a fresh rustup installation, provision the pinned tools first using `rustup toolchain install 1.100.1 --profile minimal --component rustfmt --component clippy`. For an optimized test run use `cargo test --workspace --locked --offline --release`.

| Area | Setup and next check |
|---|---|
| Linux x86_64 | For the [Tauri candidate](https://v2.tauri.app/start/prerequisites/) provide WebKitGTK 4.1 and GTK 3 development files. For the JUCE CMake build provide CMake 3.22+ and a generator such as Ninja. Choose a package baseline separately. Test the installed helper on X11 and in a Wayland session with XWayland. Record the actual backend. |
| macOS Apple Silicon | Install Apple developer tools and the pinned Rust components. Run both scripts on arm64. When native targets exist, build the matching helper and desktop, bundle and sign nested binaries, verify plugin loading and editor focus after installation, and repeat capture and export on CoreAudio. The graph probe shell script uses Linux linker flags. |
| Real audio | Use an explicitly selected interface and test material. Start at 48 kHz / 256 frames. Check 44.1 kHz and multiple block sizes. Measure loopback error and variance at 48/96 kHz. Verify each M6 input separately before a one-hour six-channel test. Record channel maps, monitor path, xruns, queue peaks and discontinuities. |
| Further decisions | Before the first distribution, confirm minimum OS versions, default sound availability, supported plugins, track and latency budgets, required behavior on DSP crash, and final package and license metadata. |

Record OS, architecture, tool versions, exact revisions, build flags, display and device backend, workload and observed failures with each relevant run. Keep private media out of reports. See the [preparation results](#preparation-results) below.

## Preparation results

16 December 2026, CachyOS x86_64. Rust and Cargo 1.100.1, rustfmt 1.11.0, Clippy 0.1.100. All six research HEADs matched the [source inventory](research/probes/README.md). CMake 4.4.2 and Ninja 1.13.2 were available inside CLion, outside the default PATH. WebKitGTK 4.1 was missing from pkg-config. Surge XT was absent from the checked VST3 directories.

- Formatting and Clippy passed, as did all nine Rust tests in debug and release. The common checks also passed in a separate copy with an empty Cargo cache and no research checkouts. The workspace has no external Cargo dependencies.
- The [JUCE graph](research/probes/README.md#juce-graph) passed 20 synthetic runs. The [recording file probe](research/probes/README.md#offline-recording-file-probe) reproduced six cases, including 48,000 physical frames with only 16,384 returned after an interrupted checkpoint.
- The [notation probe](research/probes/README.md#notation) passed all six checks with the verified alphaTab 1.9.0 module. The [mock MCP probe](research/probes/README.md#mcp) passed with SDK 1.30.0 and Zod 4.4.3, including stale rejection and eight exact synthetic samples. npm installation hit a DNS error and the offline metadata cache was incomplete. A temporary extraction of integrity-checked cached packages enabled the run. A clean npm install remains unverified.
- Tracktion was reviewed from source. The [earlier patched upstream run](research/probes/README.md#tracktion-engine) was not repeated. No WebView, VST3 plugin, live device, packaged application, model listening or macOS build/runtime was tested during preparation.
