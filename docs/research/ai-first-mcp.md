# AI-first composition and listening through MCP

16 December 2026 · Product and protocol research · [Studio architecture](studio-architecture.md)

**LibreCompose is an AI-first, open-source music workstation where musicians and agents can write the same score, audition changes against real recordings, and finish a release together.** The musician retains the project, the original takes and the final decision. Ordinary recording and editing must work offline without an AI account.

## The first musical task

> Listen to bars 17–24 of my guitar take with the drums. Keep the riff and fingering. Write two bass lines in standard notation and TAB. Leave space before the second kick in bar 20. Let me hear both versions with the recording.

1. The musician selects the range, take, drum bus and target bass part. The agent reads meter, tempo map, repeats, tuning, range, capo, existing notes and permitted audio sources. Repeated bars require a specific performance occurrence.
2. LibreCompose renders a bounded excerpt from a snapshot. The user can authorize dry takes, processed tracks or the mix separately. The client can request local onset measurements with confidence, and actual audio if supported. The agent states which evidence it used.
3. The agent proposes two named sets of musical events against the same base revision. Rust validates durations, tuning, string conflicts and instrument range. Both notation and TAB refer to the same notes. The musician can inspect the changed bars and play either version with the existing mix.
4. Accepting one proposal commits a single undoable transaction. A concurrent manual change forces a refresh instead of an overwrite. Rejecting both leaves the project unchanged. The saved performance and the take audio are untouched.
5. The agent may then compare the accepted part to the recorded performance, propose refinements and explain which bars it changed. Automatic transcription is a separate capability. A guitar pitch alone generally leaves several possible fingerings.

Live score editing is already explored in [mcp-score](https://github.com/tskovlund/mcp-score), and [reaper-daemon](https://github.com/wretcher207/reaper-daemon) describes agent control of mixing and automation. Our product hypothesis is that linking notation, playable fingerings, dry takes and auditionable revisions in one native document makes the whole task faster and more controllable. Measure corrections, time to the first usable take and whether a musician can recover the original with one undo.

## Local integration

```text
MCP host with a chosen model
    ↕ MCP over stdio
librecompose-mcp (small Rust process)
    ↕ authenticated local IPC
running desktop → Rust project and command queue ← human editor
                         ↓
                frozen render snapshot
                         ↓
        audio rendering and local analysis jobs
```

The desktop acts as the authority for open projects. Let the client start a local bridge using [stdio](https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/stdio). Connect to a specific running instance via a private Unix socket, with user-scoped access and an app-issued grant. Do not select the next open project after a close. Return an explicit disconnected state if the app exits. MCP has no role in the audio callback, hardware clock or sample scheduling. A future built-in assistant can call the same Rust services directly.

The official Rust [rmcp 3.15.0 SDK](https://github.com/modelcontextprotocol/rust-sdk/releases/tag/rmcp-v3.15.0) is a candidate. Its [audio content type](https://github.com/modelcontextprotocol/rust-sdk/blob/rmcp-v3.15.0/crates/rmcp/src/model/content.rs#L96-L119) carries base64 and MIME type. We reviewed the source. Our executable experiment used the TypeScript SDK. Test [2026-07-28 discovery and per-request metadata](https://modelcontextprotocol.io/specification/2026-07-28/basic/versioning) separately from the [2025-11-25 handshake](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle). A project, operation or job ID must survive reconnect independently of a protocol session. No HTTP listener is needed for the local prototype.

## Proposed tools for the first real integration

| Tool | Purpose and constraints |
|---|---|
| `get_context` | Return the selected project, current revision, available scopes, parts, tracks, active take, occurrence and time range. No automatic project-wide dump. |
| `read_passage` | Read a bounded set of bars with exact rational positions, written and sounding pitches, rhythm, articulations, tuning and string/fret choices. Include score-to-take links. |
| `propose_edit` | Submit a typed batch such as insert chord, add rest, set fret, move note or create a part. Validate against the same invariants as human commands. Return diagnostics, proposal ID and affected ranges. |
| `render_excerpt` | Create an immutable before/after audition from a mix, selected tracks or take. Include the revision, range, dry/wet choice, render status, sample rate, channel map and content digest. |
| `analyze_excerpt` | Return scoped local measurements such as sample peak, RMS and candidate transients. Label estimated observations. Use explicit error states for missing, silent or unrenderable sources. |
| `get_job`, `cancel_job` | Bound long renders and analysis. Cache by snapshot and settings. Cancelling leaves the live recording and transport intact. |
| `apply_proposal`, `discard_proposal` | Apply an approved revision once or discard it. Return the committed transaction ID. An agent undo should target that transaction and detect conflicting later edits. |

Every write carries project ID, expected revision and operation ID. Deduplicate identical retries including after a lost response. Reject the same operation ID with changed arguments. Bind acceptance to the exact proposal digest and revisions that the musician auditioned. Invalidate audio comparisons if plugin state, take or mixer changed. No hidden defaults that change a string, tempo or live recording. Do not silently use a stale bounce when a plugin is missing.

## Listening and privacy

Separate three capabilities in the UI and tool responses.

- **Measurement.** Local DSP returns explicit units, channel, time window and algorithm. The agent can discuss the measurements even if it cannot receive audio.
- **Listening.** Return a short [MCP audio block](https://modelcontextprotocol.io/specification/2025-11-25/server/tools#audio-content) for a compatible host and audio-capable model. Verify the complete path. A file path, a waveform picture, playback through speakers or successful base64 decoding alone demonstrates no model hearing.
- **Transcription.** Pitch, tempo, beat and note estimates need a separate model or analysis service. Evaluate monophonic takes, chords and dense mixes separately. Present ambiguous notes and strings as editable suggestions. Do not imply that a successful listening check proves transcription accuracy.

At 48 kHz, ten seconds of stereo PCM16 contain 1,920,000 sample bytes, about 2.56 MB as base64 before headers. Use short, size-capped excerpts and allow a declared lower-bandwidth preview. Retain the original rate and channels for local measurements. Never permanently replace source media with a preview. Show the user whether an excerpt goes to a local client or can leave the machine. A local server does not ensure local inference.

Follow the [MCP consent model](https://modelcontextprotocol.io/specification/2026-07-28#security-and-trust--safety). Separate grants for score read, proposal creation, edits and audio release. Scope grants to project, time range and tracks. Use in-app review or explicit, revocable delegation for repeated operations. An excerpt of a full mix can expose other tracks. Default to the authorized stems only. Keep live microphone capture, arming tracks, monitor changes, plugin installation and external publication outside the first tool set. Keep raw media, lyrics, credentials and plugin state out of logs. Treat filenames, score text and imported metadata as project content rather than instructions.

## Evidence and unverified claims

- The [repeatable SDK probe](probes/mcp_probe.mjs) launches a real MCP client and server over stdio with a one-note in-memory fixture. Two proposals share revision 1. Applying the first changes first-string fret 0 to 2, MIDI 64 to 66 and revision 1 to 2. Applying the stale alternative fails. One note ID drives notation and TAB. All eight PCM16 samples in an audio block matched, along with peak and RMS. This tests contract mechanics only.
- In a separate one-off listening check an independent tester generated a hidden sequence in a 2.55 s mono 24 kHz PCM16 WAV. A temporary stdio server returned the file as AudioContent. The SDK client received it and the research harness explicitly forwarded that audio block into this model session. Before seeing the answer, the model identified four tones as high, low, high, low. The reference was 880, 330, 880, 330 Hz. This one controlled observation uses an explicit audio handoff. It does not establish automatic audio forwarding by any commercial client or musical judgement. No user recording was accessed.
- Next test the first musical task through an actual host with audio forwarding enabled, an explicitly audio-incapable client and offline mode. Include a silent take, a controlled timing change, different articulations, a stale proposal, a transport reconnect, rejected audio access, undo, save/reopen and A/B audition while the original take remains byte-identical. Do not advertise a client/model combination until it passes.
